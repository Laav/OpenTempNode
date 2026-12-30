#if defined(OTN_TARGET_ESP32)

#include "hal/atomic_file.h"
#include "hal/esp32/hal_esp32.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <algorithm>
#include <cstring>
#include <time.h>
#if defined(OTN_TARGET_ESP32S3)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wvolatile"
#include <hal/usb_serial_jtag_ll.h>
#pragma GCC diagnostic pop
#endif

#include "app_version.h"
#include "default_config.h"
#include "hal/bounded_string_stream.h"
#include "ota/fw_image_check.h"
#include "security/hmac_helper.h"
#include "trust_anchors.h"
#include "telemetry/api_response.h"

// Override Arduino-ESP32 weak hook so newly flashed OTA images remain in
// ESP_OTA_IMG_PENDING_VERIFY until our own health checks explicitly call
// esp_ota_mark_app_valid_cancel_rollback().
extern "C" bool verifyRollbackLater(void) {
  return true;
}

namespace otn {
namespace hal {

namespace {

bool g_storageMounted = false;
TaskHandle_t g_wdtTask = nullptr;  // The Arduino loop task, while subscribed to the watchdog
constexpr uint32_t kWdtTimeoutSec = 15;

// Temporarily unsubscribes the current task from the ESP32 task watchdog during
// blocking network/TLS operations (which may legitimately wait up to 60s). Does nothing on other
// tasks, such as the telemetry worker, so the main loop stays guarded while that task is waiting.
class ScopedWdtPause {
 public:
  ScopedWdtPause() : active_(g_wdtTask && g_wdtTask == xTaskGetCurrentTaskHandle()) {
    if (active_) {
      esp_task_wdt_delete(nullptr);
      g_wdtTask = nullptr;
    }
  }
  ~ScopedWdtPause() {
    if (active_) {
      esp_task_wdt_add(nullptr);
      g_wdtTask = xTaskGetCurrentTaskHandle();
      esp_task_wdt_reset();
    }
  }

 private:
  bool active_;
};

bool ensureTlsTimeSynced() {
  return static_cast<uint32_t>(time(nullptr)) >= defaults::kMinValidEpoch;
}

bool prepareMbedTlsTrust(WiFiClientSecure& client, std::string& outError) {
  if (!ensureTlsTimeSynced()) {
    outError = "NTP tijd nog niet gesynchroniseerd (vereist voor TLS-validatie)";
    return false;
  }
#if OTN_CERTS_POPULATED
  client.setCACert(certs::kRootCaBundlePem);
  return true;
#else
  outError = "Geen Root CA trust anchors geladen (draai certs/update_certs.py)";
  return false;
#endif
}

std::string buildUrl(bool useHttps, const std::string& host, uint16_t port, const std::string& path) {
  std::string url = useHttps ? "https://" : "http://";
  url += host;
  const uint16_t defaultPort = useHttps ? 443 : 80;
  if (port != defaultPort && port != 0) {
    url += ":";
    url += std::to_string(port);
  }
  if (path.empty() || path[0] != '/') {
    url += '/';
  }
  url += path;
  return url;
}

void readRetryAfter(HTTPClient& http, HttpResponse& res) {
  if (res.statusCode == 429 || res.statusCode == 503) {
    res.retryAfterSec = parseRetryAfterSec(http.header("Retry-After").c_str());
  }
}

void applyCommonHeaders(HTTPClient& http, const HttpRequest& req) {
  static const char* kResponseHeaders[] = {"Retry-After"};
  http.collectHeaders(kResponseHeaders, 1);
  http.addHeader("Content-Type", req.contentType.c_str());
  if (!req.bearerToken.empty()) {
    String auth = "Bearer ";
    auth += req.bearerToken.c_str();
    http.addHeader("Authorization", auth);
  }
  if (!req.apiKeyHeader.empty()) {
    http.addHeader("X-API-Key", req.apiKeyHeader.c_str());
  }
  if (!req.sensorHeader.empty()) http.addHeader("X-Sensor", req.sensorHeader.c_str());
  if (!req.macHeader.empty()) http.addHeader("X-MAC-ID", req.macHeader.c_str());
  if (!req.pinHeader.empty()) http.addHeader("X-PIN", req.pinHeader.c_str());
  if (!req.fwVersionHeader.empty()) http.addHeader("X-FW-Version", req.fwVersionHeader.c_str());
  if (!req.hwTypeHeader.empty()) http.addHeader("X-HW-Type", req.hwTypeHeader.c_str());
  if (!req.timestampHeader.empty()) http.addHeader("X-Timestamp", req.timestampHeader.c_str());
  if (!req.signatureHeader.empty()) http.addHeader("X-Signature", req.signatureHeader.c_str());
  if (!req.updateAvailableHeader.empty()) {
    http.addHeader("X-Update-Available", req.updateAvailableHeader.c_str());
  }
}

// Reads the response body. With `requireComplete`, an oversized or incomplete body is an error;
// otherwise the first maxBytes are kept as a preview for diagnostics.
bool readBoundedHttpBody(HTTPClient& http, size_t maxBytes, bool requireComplete,
                         std::string& outBody, std::string& outError) {
  outBody.clear();
  const int contentLen = http.getSize();
  if (contentLen == 0) return true;
  const std::string tooLarge = "Antwoord te groot (max " + std::to_string(maxBytes) + " B)";
  if (requireComplete && contentLen > static_cast<int>(maxBytes)) {
    outError = tooLarge;
    return false;
  }
  if (contentLen > 0) {
    outBody.reserve(std::min(static_cast<size_t>(contentLen), maxBytes));
  }
  BoundedStringStream sink(outBody, maxBytes, requireComplete);
  const int written = http.writeToStream(&sink);
  feedWatchdog();
  if (!requireComplete) return true;
  if (sink.failed()) {
    outError = tooLarge;
  } else if (written < 0 || (contentLen > 0 && outBody.size() != static_cast<size_t>(contentLen))) {
    outError = "Antwoord onvolledig ontvangen (" + std::to_string(outBody.size()) + " B, code " +
               std::to_string(written) + ")";
  } else {
    return true;
  }
  outBody.clear();
  return false;
}

}  // namespace

#if defined(OTN_TARGET_ESP32S3)
// arduino-esp32 4.0.0: HWCDC::begin() clears the "data received" flag. Anything the computer sent
// during boot then stays in the USB buffer, and the chip refuses all later data. Emptying the
// buffer once makes it receive again; the computer repeats its question.
void resumeUsbSerialReceive() {
  uint8_t dropped[64];
  usb_serial_jtag_ll_read_rxfifo(dropped, sizeof(dropped));
}
#endif

void initWatchdog() {
  esp_task_wdt_config_t cfg = {
      .timeout_ms = kWdtTimeoutSec * 1000,
      .idle_core_mask = 0,
      .trigger_panic = true,
  };
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK) {
    esp_task_wdt_init(&cfg);
  }
  esp_task_wdt_add(nullptr);
  g_wdtTask = xTaskGetCurrentTaskHandle();
}

void feedWatchdog() {
  if (g_wdtTask && g_wdtTask == xTaskGetCurrentTaskHandle()) {
    esp_task_wdt_reset();
  }
  yield();
}

std::string getChipIdString() {
  uint64_t mac = ESP.getEfuseMac();
  // ESP.getEfuseMac() stores MAC bytes little-endian (bytes 0-2 are OUI, bytes 3-5 are unique NIC).
  // Shift right by 16 bits to include byte 2 (OUI LSB) + all three unique device bytes (3-5).
  uint32_t uniqueId = static_cast<uint32_t>((mac >> 16) & 0xFFFFFFFFULL);
  char buf[20];
  snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(uniqueId));
  return std::string(buf);
}

std::string getMacString() {
  String m = WiFi.macAddress();
  if (m.length() == 0 || m == "00:00:00:00:00:00") {
    uint8_t raw[6] = {};
    if (esp_read_mac(raw, ESP_MAC_WIFI_STA) == ESP_OK) {
      char buf[18];
      snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
               raw[0], raw[1], raw[2], raw[3], raw[4], raw[5]);
      return std::string(buf);
    }
  }
  return std::string(m.c_str());
}

std::string getHardwareType() {
  return std::string(kHardwareName);
}

uint32_t getFreeHeap() {
  return ESP.getFreeHeap();
}

uint32_t getMaxAllocBlock() {
  return ESP.getMaxAllocHeap();
}

uint8_t getHeapFragmentation() {
  const uint32_t freeHeap = ESP.getFreeHeap();
  if (freeHeap == 0) return 0;
  const uint32_t maxBlock = ESP.getMaxAllocHeap();
  if (maxBlock >= freeHeap) return 0;
  return static_cast<uint8_t>(((freeHeap - maxBlock) * 100U) / freeHeap);
}

void resetFreeContStack() {}

uint32_t getFreeContStack() { return 0; }

std::string getResetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_SW: return "SOFTWARE";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "OTHER_WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    default: return "UNKNOWN";
  }
}

std::string getResetInfo() {
  return getResetReason();
}

constexpr uint32_t kBreadcrumbMagic = 0x4F544E31UL;

struct RtcBreadcrumbData {
  uint32_t magic;
  uint32_t bootCount;
  uint32_t freeHeap;
  uint32_t maxBlock;
  char stage[24];
};

RTC_DATA_ATTR RtcBreadcrumbData g_rtcData = {};
CrashBreadcrumb g_prevBreadcrumb = {};
bool g_prevBreadcrumbLoaded = false;

void loadPrevBreadcrumbOnce() {
  if (g_prevBreadcrumbLoaded) return;
  g_prevBreadcrumbLoaded = true;
  if (g_rtcData.magic == kBreadcrumbMagic) {
    g_prevBreadcrumb.valid = true;
    g_prevBreadcrumb.bootCount = g_rtcData.bootCount;
    g_prevBreadcrumb.freeHeap = g_rtcData.freeHeap;
    g_prevBreadcrumb.maxBlock = g_rtcData.maxBlock;
    strncpy(g_prevBreadcrumb.stage, g_rtcData.stage, sizeof(g_prevBreadcrumb.stage) - 1);
    g_prevBreadcrumb.stage[sizeof(g_prevBreadcrumb.stage) - 1] = '\0';
    g_rtcData.bootCount += 1;
  } else {
    g_rtcData.magic = kBreadcrumbMagic;
    g_rtcData.bootCount = 1;
  }
}

void setCrashBreadcrumb(const char* stage) {
  loadPrevBreadcrumbOnce();
  g_rtcData.freeHeap = ESP.getFreeHeap();
  g_rtcData.maxBlock = ESP.getMaxAllocHeap();
  if (stage) {
    strncpy(g_rtcData.stage, stage, sizeof(g_rtcData.stage) - 1);
    g_rtcData.stage[sizeof(g_rtcData.stage) - 1] = '\0';
  } else {
    g_rtcData.stage[0] = '\0';
  }
}

CrashBreadcrumb getPreviousCrashBreadcrumb() {
  loadPrevBreadcrumbOnce();
  return g_prevBreadcrumb;
}

void ledWrite(uint8_t pin, bool on) {
#if defined(OTN_TARGET_ESP32S3)
  if (pin == 48 || pin == 38) {  // RGB LED of the DevKitC-1 (v1.0 and v1.1)
    neopixelWrite(pin, on ? 10 : 0, on ? 10 : 0, on ? 10 : 0);
    return;
  }
#endif
  pinMode(pin, OUTPUT);
  digitalWrite(pin, on ? HIGH : LOW);
}

void ledRelease(uint8_t pin) { pinMode(pin, INPUT); }

void restartDevice() {
  setCrashBreadcrumb("REBOOT:CLEAN");
  delay(150);
  ESP.restart();
}

void enableEntropySource() {
  // RF subsystem provides full hardware TRNG entropy on ESP32 / ESP32-S3.
  if (WiFi.getMode() == WIFI_MODE_NULL) {
    WiFi.mode(WIFI_STA);
    delay(20);
  }
}

void fillRandomBytes(uint8_t* out, size_t len) {
  if (!out || len == 0) return;
  esp_fill_random(out, len);
}

bool storageBegin() {
  if (!g_storageMounted) {
    g_storageMounted = LittleFS.begin(true);
  }
  return g_storageMounted;
}

bool storageExists(const char* path) {
  return g_storageMounted && LittleFS.exists(path);
}

bool storageReadFile(const char* path, std::string& out, size_t maxBytes) {
  if (!g_storageMounted || !path) return false;
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  const size_t fsize = static_cast<size_t>(f.size());
  if (fsize > maxBytes) {
    f.close();
    out.clear();
    return false;
  }
  out.clear();
  out.reserve(fsize);
  while (f.available() && out.size() < maxBytes) {
    const int ch = f.read();
    if (ch < 0) break;
    out.push_back(static_cast<char>(ch));
  }
  const bool truncated = f.available() > 0;
  f.close();
  if (truncated) {
    out.clear();
    return false;
  }
  return true;
}

bool storageWriteFileAtomic(const char* path, const char* backupPath, const std::string& content) {
  if (!g_storageMounted || !path || content.size() > 8192) return false;
  ArduinoFs<decltype(LittleFS)> files{LittleFS};
  return replaceFileAtomic(files, path, backupPath, content);
}

bool storageRemove(const char* path) {
  return g_storageMounted && LittleFS.remove(path);
}

HttpResponse httpPost(const HttpRequest& req) {
  ScopedWdtPause wdtPause;
  HttpResponse res;
  res.tlsUsed = req.useHttps;
  const std::string url = buildUrl(req.useHttps, req.host, req.port, req.path);
  const uint32_t timeoutMs = static_cast<uint32_t>(req.timeoutSec) * 1000UL;

  if (req.useHttps) {
    // Declare client BEFORE HTTPClient so HTTPClient is destroyed first (LIFO).
    WiFiClientSecure client;
    if (!prepareMbedTlsTrust(client, res.error)) {
      res.statusCode = -100;
      return res;
    }
    client.setTimeout(req.timeoutSec);
    HTTPClient http;
    http.setTimeout(timeoutMs);
    http.setConnectTimeout(timeoutMs);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if (!http.begin(client, url.c_str())) {
      res.statusCode = -1;
      res.error = "HTTPS begin() mislukt";
      return res;
    }
    applyCommonHeaders(http, req);
    res.statusCode = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(req.payload.data())),
                               req.payload.size());
    if (res.statusCode > 0) {
      readRetryAfter(http, res);
      readBoundedHttpBody(http, 512, false, res.body, res.error);
      res.ok = (res.statusCode >= 200 && res.statusCode < 300);
    } else {
      res.error = std::string(http.errorToString(res.statusCode).c_str());
    }
    http.end();
    return res;
  }

  WiFiClient client;
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setConnectTimeout(timeoutMs);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(client, url.c_str())) {
    res.statusCode = -1;
    res.error = "HTTP begin() mislukt";
    return res;
  }
  applyCommonHeaders(http, req);
  res.statusCode = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(req.payload.data())),
                             req.payload.size());
  if (res.statusCode > 0) {
    readRetryAfter(http, res);
    readBoundedHttpBody(http, 512, false, res.body, res.error);
    res.ok = (res.statusCode >= 200 && res.statusCode < 300);
  } else {
    res.error = std::string(http.errorToString(res.statusCode).c_str());
  }
  http.end();
  return res;
}

HttpResponse httpGet(bool useHttps, const std::string& url, uint16_t timeoutSec) {
  ScopedWdtPause wdtPause;
  HttpResponse res;
  res.tlsUsed = useHttps;
  const uint32_t timeoutMs = static_cast<uint32_t>(timeoutSec) * 1000UL;

  if (useHttps) {
    // Declare client BEFORE HTTPClient so HTTPClient is destroyed first (LIFO).
    WiFiClientSecure client;
    if (!prepareMbedTlsTrust(client, res.error)) {
      res.statusCode = -100;
      return res;
    }
    client.setTimeout(timeoutSec);
    HTTPClient http;
    http.setTimeout(timeoutMs);
    http.setConnectTimeout(timeoutMs);
    http.setReuse(false);
    if (!http.begin(client, url.c_str())) {
      res.statusCode = -1;
      res.error = "HTTPS begin() mislukt";
      return res;
    }
    res.statusCode = http.GET();
    if (res.statusCode > 0) {
      constexpr size_t kMaxHttpGetBodyBytes = 4096;
      if (!readBoundedHttpBody(http, kMaxHttpGetBodyBytes, true, res.body, res.error)) {
        res.statusCode = -102;
      } else {
        res.ok = (res.statusCode >= 200 && res.statusCode < 300);
      }
    } else {
      res.error = std::string(http.errorToString(res.statusCode).c_str());
    }
    http.end();
    return res;
  }

  WiFiClient client;
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setConnectTimeout(timeoutMs);
  http.setReuse(false);
  if (!http.begin(client, url.c_str())) {
    res.statusCode = -1;
    res.error = "HTTP begin() mislukt";
    return res;
  }
  res.statusCode = http.GET();
  if (res.statusCode > 0) {
    constexpr size_t kMaxHttpGetBodyBytes = 4096;
    if (!readBoundedHttpBody(http, kMaxHttpGetBodyBytes, true, res.body, res.error)) {
      res.statusCode = -102;
    } else {
      res.ok = (res.statusCode >= 200 && res.statusCode < 300);
    }
  } else {
    res.error = std::string(http.errorToString(res.statusCode).c_str());
  }
  http.end();
  return res;
}

bool hasPendingOtaVerify() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  if (running && esp_ota_get_state_partition(running, &state) == ESP_OK) {
    return state == ESP_OTA_IMG_PENDING_VERIFY;
  }
  return false;
}

bool confirmOtaValid() {
  return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK;
}

void rejectOtaAndRollback() {
  if (!esp_ota_check_rollback_is_possible()) return;
  setCrashBreadcrumb("OTA:ROLLBACK");
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

bool wasOtaRolledBack() {
  const esp_partition_t* invalid = esp_ota_get_last_invalid_partition();
  return invalid && invalid != esp_ota_get_running_partition();
}

bool supportsOta() {
  return true;
}

bool supportsHardwareRollback() {
  return true;
}

std::string getActivePartitionName() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  return running ? std::string(running->label) : std::string("unknown");
}

bool performPullOta(const std::string& url, const std::string& expectedSha256Hex,
                    uint32_t expectedSizeBytes, uint16_t timeoutSec, std::string& outError) {
  if (url.rfind("https://", 0) != 0) {
    outError = "Pull-OTA vereist HTTPS URL";
    return false;
  }
  if (!ota::isValidSha256Hex(expectedSha256Hex)) {
    outError = "Pull-OTA vereist een geldige SHA-256 checksum (64 hex tekens)";
    return false;
  }

  ScopedWdtPause wdtPause;
  WiFiClientSecure client;
  if (!prepareMbedTlsTrust(client, outError)) return false;
  client.setTimeout(timeoutSec);

  const uint32_t timeoutMs = static_cast<uint32_t>(timeoutSec) * 1000UL;
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setConnectTimeout(timeoutMs);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(client, url.c_str())) {
    outError = "OTA HTTP begin() mislukt";
    return false;
  }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    outError = "OTA download HTTP fout " + std::to_string(code);
    http.end();
    return false;
  }

  int contentLen = http.getSize();
  if (contentLen < static_cast<int>(defaults::kMinFirmwareSizeBytes) ||
      static_cast<uint32_t>(contentLen) > defaults::kEsp32MaxOtaSlotBytes) {
    outError = "OTA firmwaregrootte ongeldig of te groot voor OTA-partitie";
    http.end();
    return false;
  }
  if (static_cast<uint32_t>(contentLen) != expectedSizeBytes) {
    outError = "OTA firmwaregrootte wijkt af van het ondertekende manifest";
    http.end();
    return false;
  }

  WiFiClient* stream = http.getStreamPtr();
  if (!stream) {
    outError = "OTA download onvolledig";
    http.end();
    return false;
  }
  security::Sha256 hasher;
  uint8_t buf[1024];
  size_t remaining = static_cast<size_t>(contentLen);
  uint32_t lastProgress = millis();
  uint8_t hdrBuf[ota::kFwHeaderCheckBytes] = {};
  size_t hdrLen = 0;
  bool updateStarted = false;

  while ((http.connected() || stream->available() > 0) && remaining > 0) {
    feedWatchdog();
    size_t avail = stream->available();
    if (avail == 0) {
      if (millis() - lastProgress > timeoutMs) {
        if (updateStarted) Update.abort();
        http.end();
        outError = "OTA download time-out";
        return false;
      }
      delay(5);
      continue;
    }
    size_t toRead = avail < sizeof(buf) ? avail : sizeof(buf);
    if (toRead > remaining) toRead = remaining;
    int readBytes = stream->readBytes(buf, toRead);
    if (readBytes <= 0) continue;

    lastProgress = millis();
    const size_t n = static_cast<size_t>(readBytes);
    hasher.update(buf, n);
    remaining -= n;

    size_t offset = 0;
    if (!updateStarted) {
      const size_t need = ota::kFwHeaderCheckBytes - hdrLen;
      const size_t take = n < need ? n : need;
      memcpy(hdrBuf + hdrLen, buf, take);
      hdrLen += take;
      offset = take;
      if (hdrLen < ota::kFwHeaderCheckBytes) {
        continue;
      }
      if (!ota::validateFirmwareImageHeader(hdrBuf, hdrLen, getHardwareType(), outError)) {
        http.end();
        return false;
      }
      if (!Update.begin(static_cast<size_t>(contentLen), U_FLASH)) {
        outError = std::string("Update.begin mislukt: ") + Update.errorString();
        http.end();
        return false;
      }
      updateStarted = true;
      if (Update.write(hdrBuf, hdrLen) != hdrLen) {
        Update.abort();
        http.end();
        outError = std::string("Update.write mislukt: ") + Update.errorString();
        return false;
      }
    }

    if (offset < n) {
      const size_t writeLen = n - offset;
      if (Update.write(buf + offset, writeLen) != writeLen) {
        Update.abort();
        http.end();
        outError = std::string("Update.write mislukt: ") + Update.errorString();
        return false;
      }
    }
  }

  http.end();
  if (!updateStarted || remaining != 0) {
    if (updateStarted) Update.abort();
    outError = "OTA download onvolledig";
    return false;
  }

  const std::string actualSha = hasher.finalHex();
  if (!security::constantTimeEquals(actualSha, security::toLowerAscii(expectedSha256Hex))) {
    Update.abort();
    outError = "SHA-256 verificatie mislukt; update afgebroken";
    return false;
  }

  if (!Update.end(true)) {
    outError = std::string("Update.end mislukt: ") + Update.errorString();
    return false;
  }
  return true;
}

}  // namespace hal
}  // namespace otn

#endif  // OTN_TARGET_ESP32
