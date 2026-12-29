#if defined(OTN_TARGET_ESP8266)

#include "hal/atomic_file.h"
#include "hal/esp8266/hal_esp8266.h"

#include <Arduino.h>
#include <CertStoreBearSSL.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <StackThunk.h>
#include <WiFiClientSecureBearSSL.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <time.h>

#include "app/uptime_clock.h"
#include "app_version.h"
#include "default_config.h"
#include "flash_string.h"
#include "hal/bounded_string_stream.h"
#include "hal/http_body_reader.h"
#include "hal/piece_download.h"
#include "ota/fw_image_check.h"
#include "security/hmac_helper.h"
#include "trust_anchors.h"
#include "telemetry/api_response.h"

namespace otn {
namespace hal {

namespace {

bool g_storageMounted = false;
bool g_certStoreLoaded = false;
bool g_certStoreTried = false;
BearSSL::CertStore g_certStore;
BearSSL::X509List g_staticRoots;
bool g_staticRootsLoaded = false;

constexpr const char* kEmbeddedCaArPath = "/otn_ca.ar";
constexpr const char* kEmbeddedCaShaPath = "/otn_ca.sha";

// Bounded RAII watchdog guard for synchronous BearSSL ECDSA P-384 / CertStore ops.
// ESP8266 Core 3.1.2 ignores the timeout argument to ESP.wdtEnable(WDTO_8S), leaving
// SW WDT fixed at ~3.2s and HW WDT at ~6-8s. Software P-384 chain verification runs
// inside BearSSL's StackThunk (where yield() is forbidden) and can exceed both limits.
// Timer1 feeds the HW WDT register every 0.5s (100% IRAM-safe) for at most 25s; if a
// call genuinely hangs longer than 25s, feeding stops and the HW WDT resets the chip.
constexpr uint32_t kHwWdtFeedReg = 0x60000914UL;
constexpr uint32_t kHwWdtFeedVal = 0x73UL;
constexpr int32_t kTlsWdtMaxHalfSecTicks = 50;  // 50 * 0.5s = 25s ceiling

volatile int32_t g_tlsWdtTicks = 0;
uint8_t g_tlsWdtDepth = 0;

void IRAM_ATTR tlsWdtTimerIsr() {
  if (g_tlsWdtTicks > 0) {
    --g_tlsWdtTicks;
    *reinterpret_cast<volatile uint32_t*>(kHwWdtFeedReg) = kHwWdtFeedVal;
  }
}

class TlsWdtGuard {
 public:
  TlsWdtGuard() {
    if (g_tlsWdtDepth == 0) {
      g_tlsWdtTicks = kTlsWdtMaxHalfSecTicks;
      ESP.wdtDisable();
      timer1_isr_init();
      timer1_attachInterrupt(tlsWdtTimerIsr);
      timer1_enable(TIM_DIV256, TIM_EDGE, TIM_LOOP);
      timer1_write(156250);  // 80MHz APB / 256 = 312.5kHz -> 0.5s
    }
    ++g_tlsWdtDepth;
  }
  ~TlsWdtGuard() {
    if (g_tlsWdtDepth > 0 && --g_tlsWdtDepth == 0) {
      timer1_detachInterrupt();
      timer1_disable();
      g_tlsWdtTicks = 0;
      *reinterpret_cast<volatile uint32_t*>(kHwWdtFeedReg) = kHwWdtFeedVal;
      ESP.wdtEnable(WDTO_8S);
      ESP.wdtFeed();
    }
  }
};

bool writeProgmemToFile(const char* path, const uint8_t* data, size_t len) {
  File f = LittleFS.open(path, "w");
  if (!f) return false;
  uint8_t chunk[256];
  size_t off = 0;
  while (off < len) {
    const size_t n = std::min(sizeof(chunk), len - off);
    memcpy_P(chunk, data + off, n);
    if (f.write(chunk, n) != n) {
      f.close();
      LittleFS.remove(path);
      return false;
    }
    off += n;
    ESP.wdtFeed();
    yield();
  }
  f.flush();
  f.close();
  return true;
}

bool ensureEmbeddedCertStoreSynced() {
#if OTN_CERTS_POPULATED
  if (!g_storageMounted || certs::kRootCaArSize == 0) return false;
  std::string savedSha;
  const bool shaExists = LittleFS.exists(kEmbeddedCaShaPath);
  if (shaExists) {
    File f = LittleFS.open(kEmbeddedCaShaPath, "r");
    if (f) {
      while (f.available() && savedSha.size() < 80) {
        savedSha.push_back(static_cast<char>(f.read()));
      }
      f.close();
    }
  }
  if (!LittleFS.exists(kEmbeddedCaArPath) || savedSha != certs::kRootCaArSha256) {
    if (!writeProgmemToFile(kEmbeddedCaArPath, certs::kRootCaAr, certs::kRootCaArSize)) {
      return false;
    }
    File sf = LittleFS.open(kEmbeddedCaShaPath, "w");
    if (sf) {
      sf.write(reinterpret_cast<const uint8_t*>(certs::kRootCaArSha256),
               std::strlen(certs::kRootCaArSha256));
      sf.flush();
      sf.close();
    }
  }
  ESP.wdtFeed();
  yield();
  int count = 0;
  {
    TlsWdtGuard wdtGuard;
    count = g_certStore.initCertStore(LittleFS, PSTR("/otn_ca.idx"), PSTR("/otn_ca.ar"));
  }
  ESP.wdtFeed();
  yield();
  return count > 0;
#else
  return false;
#endif
}

bool ensureTlsTimeSynced() {
  return static_cast<uint32_t>(time(nullptr)) >= defaults::kMinValidEpoch;
}

bool prepareBearSslTrust(BearSSL::WiFiClientSecure& client, std::string& outError) {
  if (!ensureTlsTimeSynced()) {
    outError = OTN_STR("NTP tijd nog niet gesynchroniseerd (vereist voor TLS-validatie)");
    return false;
  }

  // Prefer updatable user LittleFS CertStore (/certs.idx + /certs.ar); otherwise sync the
  // embedded Root CA archive from PROGMEM to LittleFS so only 1 matching CA is ever held in RAM.
  if (g_storageMounted && !g_certStoreLoaded && !g_certStoreTried) {
    g_certStoreTried = true;
    if (LittleFS.exists(defaults::kCertStoreIdxPath) &&
        LittleFS.exists(defaults::kCertStoreArPath)) {
      TlsWdtGuard wdtGuard;
      const int count = g_certStore.initCertStore(LittleFS, PSTR("/certs.idx"), PSTR("/certs.ar"));
      g_certStoreLoaded = (count > 0);
    }
    if (!g_certStoreLoaded) {
      g_certStoreLoaded = ensureEmbeddedCertStoreSynced();
    }
  }

  if (g_certStoreLoaded) {
    client.setCertStore(&g_certStore);
    return true;
  }

#if OTN_CERTS_POPULATED
  if (!g_staticRootsLoaded) {
    g_staticRoots.append(certs::kRootCaBundlePem);
    g_staticRootsLoaded = true;
  }
  client.setTrustAnchors(&g_staticRoots);
  return true;
#else
  outError = OTN_STR("Geen Root CA trust anchors geladen (draai certs/update_certs.py of upload CertStore)");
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

bool extractHostAndPort(const std::string& url, std::string& outHost, uint16_t& outPort) {
  const size_t schemeEnd = url.find("://");
  const size_t hostStart = (schemeEnd == std::string::npos) ? 0 : schemeEnd + 3;
  const size_t pathStart = url.find('/', hostStart);
  const std::string authority = (pathStart == std::string::npos)
                                    ? url.substr(hostStart)
                                    : url.substr(hostStart, pathStart - hostStart);
  if (authority.empty()) return false;
  if (authority[0] == '[') {
    const size_t closeBracket = authority.find(']');
    if (closeBracket == std::string::npos) return false;
    outHost = authority.substr(1, closeBracket - 1);
    if (closeBracket + 1 < authority.size() && authority[closeBracket + 1] == ':') {
      char* endPtr = nullptr;
      const long parsed = std::strtol(authority.c_str() + closeBracket + 2, &endPtr, 10);
      outPort = (endPtr != authority.c_str() + closeBracket + 2 && *endPtr == '\0' &&
                 parsed > 0 && parsed <= 65535)
                    ? static_cast<uint16_t>(parsed)
                    : 443;
    } else {
      outPort = 443;
    }
    return !outHost.empty();
  }
  const size_t colon = authority.rfind(':');
  if (colon != std::string::npos) {
    outHost = authority.substr(0, colon);
    char* endPtr = nullptr;
    const long parsed = std::strtol(authority.c_str() + colon + 1, &endPtr, 10);
    outPort = (endPtr != authority.c_str() + colon + 1 && *endPtr == '\0' &&
               parsed > 0 && parsed <= 65535)
                  ? static_cast<uint16_t>(parsed)
                  : 443;
  } else {
    outHost = authority;
    outPort = 443;
  }
  return !outHost.empty();
}

struct BodyReadEnv {
  uint32_t nowMs() const { return millis(); }
  void idle() const {
    feedWatchdog();
    delay(1);
  }
};

// getStreamPtr() returns nullptr when the last data and the server's close arrive together (see
// http_body_reader.h). The second call sees that data.
WiFiClient* openBodyStream(HTTPClient& http) {
  WiFiClient* stream = http.getStreamPtr();
  return stream ? stream : http.getStreamPtr();
}

// Reads the response body. With `requireComplete`, an oversized or incomplete body is an error;
// otherwise the first maxBytes are kept as a preview for diagnostics.
bool readBoundedHttpBody(HTTPClient& http, size_t maxBytes, bool requireComplete,
                         uint32_t timeoutMs, int httpStatus, std::string& outBody,
                         std::string& outError) {
  outBody.clear();
  const int contentLen = http.getSize();
  if (contentLen == 0) return true;
  const std::string tooLarge = OTN_STR("Antwoord te groot (max ") + std::to_string(maxBytes) + " B)";
  if (requireComplete && contentLen > static_cast<int>(maxBytes)) {
    outError = tooLarge;
    return false;
  }
  if (contentLen > 0) {
    outBody.reserve(std::min(static_cast<size_t>(contentLen), maxBytes));
  }
  bool overflow = false;
  int written = 0;
  if (contentLen > 0) {
    if (WiFiClient* stream = openBodyStream(http)) {
      BodyReadEnv env;
      written = static_cast<int>(readHttpBody(*stream, static_cast<size_t>(contentLen), maxBytes,
                                              timeoutMs, env, outBody));
    }
  } else {
    // Unknown length or chunked: HTTPClient decodes the transfer encoding
    BoundedStringStream sink(outBody, maxBytes, requireComplete);
    written = http.writeToStream(&sink);
    overflow = sink.failed();
  }
  feedWatchdog();
  if (!requireComplete) return true;
  if (overflow) {
    outError = tooLarge;
  } else if (written < 0 || (contentLen > 0 && outBody.size() != static_cast<size_t>(contentLen))) {
    outError = OTN_STR("Antwoord onvolledig ontvangen (") + std::to_string(outBody.size()) + " B, code " +
               std::to_string(written) + ", HTTP " + std::to_string(httpStatus) + ")";
  } else {
    return true;
  }
  outBody.clear();
  return false;
}

struct MflnCacheEntry {
  char host[64] = {};
  uint16_t port = 0;
  bool mfln2048 = false;
  bool valid = false;
  uint32_t cachedAtSec = 0;
};

constexpr size_t kMflnCacheSize = 4;
constexpr uint32_t kMflnCacheTtlSec = 86400UL;  // 24 hours
MflnCacheEntry g_mflnCache[kMflnCacheSize] = {};
size_t g_mflnNextSlot = 0;

bool lookupMflnCache(const std::string& host, uint16_t port, bool& outMfln) {
  const uint32_t nowSec = uptime::nowSeconds32();
  for (const auto& entry : g_mflnCache) {
    if (entry.valid && entry.port == port && host == entry.host &&
        (nowSec - entry.cachedAtSec) < kMflnCacheTtlSec) {
      outMfln = entry.mfln2048;
      return true;
    }
  }
  return false;
}

void storeMflnCache(const std::string& host, uint16_t port, bool mfln) {
  if (host.empty() || host.size() >= sizeof(g_mflnCache[0].host)) return;
  for (auto& entry : g_mflnCache) {
    if (entry.valid && entry.port == port && host == entry.host) {
      entry.mfln2048 = mfln;
      entry.cachedAtSec = uptime::nowSeconds32();
      return;
    }
  }
  MflnCacheEntry& slot = g_mflnCache[g_mflnNextSlot];
  std::strncpy(slot.host, host.c_str(), sizeof(slot.host) - 1);
  slot.host[sizeof(slot.host) - 1] = '\0';
  slot.port = port;
  slot.mfln2048 = mfln;
  slot.valid = true;
  slot.cachedAtSec = uptime::nowSeconds32();
  g_mflnNextSlot = (g_mflnNextSlot + 1) % kMflnCacheSize;
}

// ESP8266 eboot bootloader stores its pending OTA command in RTC user memory
// offsets 0..31 (0x60001200, 128 bytes). Store our 40-byte crash breadcrumb at
// offset 64 (offsets 64..73, bytes 256..295 of 512) so restartDevice() never
// overwrites a pending OTA update command written by Update.end(true).
constexpr uint32_t kBreadcrumbRtcOffset = 64UL;
constexpr uint32_t kBreadcrumbMagic = 0x4F544E31UL;  // "OTN1"

struct RtcBreadcrumbData {
  uint32_t magic;
  uint32_t bootCount;
  uint32_t freeHeap;
  uint32_t maxBlock;
  char stage[24];
};

RtcBreadcrumbData g_rtcCur = {};
CrashBreadcrumb g_prevBreadcrumb = {};
bool g_prevBreadcrumbLoaded = false;

void loadPrevBreadcrumbOnce() {
  if (g_prevBreadcrumbLoaded) return;
  g_prevBreadcrumbLoaded = true;
  RtcBreadcrumbData raw = {};
  if (ESP.rtcUserMemoryRead(kBreadcrumbRtcOffset, reinterpret_cast<uint32_t*>(&raw), sizeof(raw)) &&
      raw.magic == kBreadcrumbMagic) {
    g_prevBreadcrumb.valid = true;
    g_prevBreadcrumb.bootCount = raw.bootCount;
    g_prevBreadcrumb.freeHeap = raw.freeHeap;
    g_prevBreadcrumb.maxBlock = raw.maxBlock;
    std::strncpy(g_prevBreadcrumb.stage, raw.stage, sizeof(g_prevBreadcrumb.stage) - 1);
    g_prevBreadcrumb.stage[sizeof(g_prevBreadcrumb.stage) - 1] = '\0';
    g_rtcCur.bootCount = raw.bootCount + 1;
  } else {
    g_rtcCur.bootCount = 1;
  }
  g_rtcCur.magic = kBreadcrumbMagic;
}

uint16_t configureBearSslBuffers(BearSSL::WiFiClientSecure& client, const std::string& host,
                                 uint16_t port) {
  feedWatchdog();
  const uint16_t targetPort = (port == 0) ? 443 : port;
  const uint32_t maxBlock = ESP.getMaxFreeBlockSize();
  bool mflnSupported = false;
  if (!lookupMflnCache(host, targetPort, mflnSupported)) {
    if (maxBlock >= 20000) {
      setCrashBreadcrumb("TX:PROBE");
      {
        TlsWdtGuard wdtGuard;
        mflnSupported = client.probeMaxFragmentLength(host.c_str(), targetPort, defaults::kBearSslRxBuf);
      }
      feedWatchdog();
      storeMflnCache(host, targetPort, mflnSupported);
    } else {
      // Avoid extra TLS probe handshake when contiguous heap is tight.
      setCrashBreadcrumb("TX:PROBE-SKIP");
      mflnSupported = false;
    }
  }
  uint16_t rxBuf = defaults::kBearSslRxBuf;
  if (!mflnSupported && ESP.getMaxFreeBlockSize() >= 24000) {
    rxBuf = 4096;
  }
  client.setBufferSizes(rxBuf, defaults::kBearSslTxBuf);
  return rxBuf;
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
  if (!req.sensorHeader.empty()) {
    http.addHeader("X-Sensor", req.sensorHeader.c_str());
  }
  if (!req.macHeader.empty()) {
    http.addHeader("X-MAC-ID", req.macHeader.c_str());
  }
  if (!req.pinHeader.empty()) {
    http.addHeader("X-PIN", req.pinHeader.c_str());
  }
  if (!req.fwVersionHeader.empty()) {
    http.addHeader("X-FW-Version", req.fwVersionHeader.c_str());
  }
  if (!req.hwTypeHeader.empty()) {
    http.addHeader("X-HW-Type", req.hwTypeHeader.c_str());
  }
  if (!req.timestampHeader.empty()) {
    http.addHeader("X-Timestamp", req.timestampHeader.c_str());
  }
  if (!req.signatureHeader.empty()) {
    http.addHeader("X-Signature", req.signatureHeader.c_str());
  }
  if (!req.updateAvailableHeader.empty()) {
    http.addHeader("X-Update-Available", req.updateAvailableHeader.c_str());
  }
}

}  // namespace

void initWatchdog() {
  ESP.wdtDisable();
  ESP.wdtEnable(WDTO_8S);
}

void feedWatchdog() {
  ESP.wdtFeed();
  yield();
}

std::string getChipIdString() {
  return std::to_string(static_cast<unsigned long>(ESP.getChipId()));
}

std::string getMacString() {
  return std::string(WiFi.macAddress().c_str());
}

std::string getHardwareType() {
  return std::string(kHardwareName);
}

uint32_t getFreeHeap() {
  return ESP.getFreeHeap();
}

uint32_t getMaxAllocBlock() {
  return ESP.getMaxFreeBlockSize();
}

uint8_t getHeapFragmentation() {
  return ESP.getHeapFragmentation();
}

void resetFreeContStack() {
  ESP.resetFreeContStack();
}

uint32_t getFreeContStack() {
  return ESP.getFreeContStack();
}

std::string getResetReason() {
  return std::string(ESP.getResetReason().c_str());
}

std::string getResetInfo() {
  return std::string(ESP.getResetInfo().c_str());
}

extern "C" int os_get_random(unsigned char* buf, size_t len);

void enableEntropySource() {
  WiFi.mode(WIFI_STA);
  delay(20);
}

void fillRandomBytes(uint8_t* out, size_t len) {
  if (!out || len == 0) return;
  os_get_random(out, len);
}

void setCrashBreadcrumb(const char* stage) {
  loadPrevBreadcrumbOnce();
  g_rtcCur.magic = kBreadcrumbMagic;
  g_rtcCur.freeHeap = ESP.getFreeHeap();
  g_rtcCur.maxBlock = ESP.getMaxFreeBlockSize();
  if (stage) {
    std::strncpy(g_rtcCur.stage, stage, sizeof(g_rtcCur.stage) - 1);
    g_rtcCur.stage[sizeof(g_rtcCur.stage) - 1] = '\0';
  } else {
    g_rtcCur.stage[0] = '\0';
  }
  ESP.rtcUserMemoryWrite(kBreadcrumbRtcOffset, reinterpret_cast<uint32_t*>(&g_rtcCur),
                         sizeof(g_rtcCur));
}

CrashBreadcrumb getPreviousCrashBreadcrumb() {
  loadPrevBreadcrumbOnce();
  return g_prevBreadcrumb;
}

void ledWrite(uint8_t pin, bool on) {
  // The LED of the ESP-12 module (GPIO2) and of the NodeMCU board (GPIO16) light up when low
  const bool activeLow = pin == 2 || pin == 16;
  pinMode(pin, OUTPUT);
  digitalWrite(pin, on != activeLow ? HIGH : LOW);
}

void ledRelease(uint8_t pin) { pinMode(pin, INPUT); }

void restartDevice() {
  setCrashBreadcrumb("REBOOT:CLEAN");
  delay(150);
  ESP.restart();
}

bool storageBegin() {
  if (!g_storageMounted) {
    g_storageMounted = LittleFS.begin();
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
  HttpResponse res;
  res.tlsUsed = req.useHttps;

  const std::string url = buildUrl(req.useHttps, req.host, req.port, req.path);
  const uint32_t timeoutMs = static_cast<uint32_t>(req.timeoutSec) * 1000UL;

  if (req.useHttps) {
    // Declare client BEFORE HTTPClient (both heap-allocated to spare 4KB cont-stack)
    // so HTTPClient is destroyed first (LIFO).
    std::unique_ptr<BearSSL::WiFiClientSecure> clientPtr(new BearSSL::WiFiClientSecure());
    BearSSL::WiFiClientSecure& client = *clientPtr;
    setCrashBreadcrumb("TX:TRUST");
    if (!prepareBearSslTrust(client, res.error)) {
      res.statusCode = -100;
      return res;
    }
    client.setTimeout(timeoutMs);
    const uint16_t rxBuf = configureBearSslBuffers(client, req.host, req.port);
    res.rxBuf = rxBuf;
    client.setSSLVersion(BR_TLS12, BR_TLS12);

    std::unique_ptr<HTTPClient> httpPtr(new HTTPClient());
    HTTPClient& http = *httpPtr;
    http.setTimeout(timeoutMs);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

    setCrashBreadcrumb("TX:BEGIN");
    if (!http.begin(client, url.c_str())) {
      res.statusCode = -1;
      res.error = OTN_STR("HTTPS begin() mislukt");
      return res;
    }
    applyCommonHeaders(http, req);
    res.maxBlockBefore = ESP.getMaxFreeBlockSize();
    setCrashBreadcrumb(g_certStoreLoaded
                           ? (rxBuf >= 4096 ? "TX:POST-cs-4K" : "TX:POST-cs-2K")
                           : (rxBuf >= 4096 ? "TX:POST-ram-4K" : "TX:POST-ram-2K"));
    feedWatchdog();
    {
      TlsWdtGuard wdtGuard;
      res.statusCode = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(req.payload.data())),
                                 req.payload.size());
    }
    res.tlsStackMax = stack_thunk_get_max_usage();
    feedWatchdog();
    setCrashBreadcrumb("TX:BODY");
    res.mflnNegotiated = client.getMFLNStatus();
    if (res.statusCode > 0) {
      storeMflnCache(req.host, (req.port == 0) ? 443 : req.port, res.mflnNegotiated);
      readRetryAfter(http, res);
      readBoundedHttpBody(http, 512, false, timeoutMs, res.statusCode, res.body, res.error);
      res.ok = (res.statusCode >= 200 && res.statusCode < 300);
    } else {
      std::unique_ptr<char[]> sslErr(new char[96]);
      int errCode = client.getLastSSLError(sslErr.get(), 96);
      if (errCode != 0) {
        res.error = std::string("TLS fout ") + std::to_string(errCode) + ": " + sslErr.get();
      } else {
        res.error = std::string(http.errorToString(res.statusCode).c_str());
      }
    }
    http.end();
    setCrashBreadcrumb("TX:END");
    return res;
  }

  WiFiClient client;
  client.setTimeout(timeoutMs);
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  setCrashBreadcrumb("TX:HTTP-BEGIN");
  if (!http.begin(client, url.c_str())) {
    res.statusCode = -1;
    res.error = OTN_STR("HTTP begin() mislukt");
    return res;
  }
  applyCommonHeaders(http, req);
  setCrashBreadcrumb("TX:HTTP-POST");
  res.statusCode = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(req.payload.data())),
                             req.payload.size());
  if (res.statusCode > 0) {
    readRetryAfter(http, res);
    readBoundedHttpBody(http, 512, false, timeoutMs, res.statusCode, res.body, res.error);
    res.ok = (res.statusCode >= 200 && res.statusCode < 300);
  } else {
    res.error = std::string(http.errorToString(res.statusCode).c_str());
  }
  http.end();
  setCrashBreadcrumb("TX:END");
  return res;
}

HttpResponse httpGet(bool useHttps, const std::string& url, uint16_t timeoutSec) {
  HttpResponse res;
  res.tlsUsed = useHttps;
  const uint32_t timeoutMs = static_cast<uint32_t>(timeoutSec) * 1000UL;

  if (useHttps) {
    // Heap-allocate client and HTTPClient (declared in LIFO order) to spare ESP8266 4KB cont-stack.
    std::unique_ptr<BearSSL::WiFiClientSecure> clientPtr(new BearSSL::WiFiClientSecure());
    BearSSL::WiFiClientSecure& client = *clientPtr;
    setCrashBreadcrumb("GET:TRUST");
    if (!prepareBearSslTrust(client, res.error)) {
      res.statusCode = -100;
      return res;
    }
    client.setTimeout(timeoutMs);
    std::string probeHost;
    uint16_t probePort = 443;
    if (extractHostAndPort(url, probeHost, probePort)) {
      configureBearSslBuffers(client, probeHost, probePort);
    } else {
      client.setBufferSizes(defaults::kBearSslRxBuf, defaults::kBearSslTxBuf);
    }
    client.setSSLVersion(BR_TLS12, BR_TLS12);
    std::unique_ptr<HTTPClient> httpPtr(new HTTPClient());
    HTTPClient& http = *httpPtr;
    http.setTimeout(timeoutMs);
    http.setReuse(false);
    setCrashBreadcrumb("GET:BEGIN");
    if (!http.begin(client, url.c_str())) {
      res.statusCode = -1;
      res.error = OTN_STR("HTTPS begin() mislukt");
      return res;
    }
    setCrashBreadcrumb("GET:REQ");
    feedWatchdog();
    {
      TlsWdtGuard wdtGuard;
      res.statusCode = http.GET();
    }
    feedWatchdog();
    res.mflnNegotiated = client.getMFLNStatus();
    if (res.statusCode > 0) {
      if (!probeHost.empty()) {
        storeMflnCache(probeHost, probePort, res.mflnNegotiated);
      }
      constexpr size_t kMaxHttpGetBodyBytes = 4096;
      if (!readBoundedHttpBody(http, kMaxHttpGetBodyBytes, true, timeoutMs, res.statusCode, res.body,
                               res.error)) {
        res.statusCode = -102;
      } else {
        res.ok = (res.statusCode >= 200 && res.statusCode < 300);
      }
    } else {
      std::unique_ptr<char[]> sslErr(new char[96]);
      int errCode = client.getLastSSLError(sslErr.get(), 96);
      res.error = (errCode != 0)
                      ? std::string("TLS fout ") + std::to_string(errCode) + ": " + sslErr.get()
                      : std::string(http.errorToString(res.statusCode).c_str());
    }
    http.end();
    setCrashBreadcrumb("GET:END");
    return res;
  }

  WiFiClient client;
  client.setTimeout(timeoutMs);
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setReuse(false);
  if (!http.begin(client, url.c_str())) {
    res.statusCode = -1;
    res.error = OTN_STR("HTTP begin() mislukt");
    return res;
  }
  res.statusCode = http.GET();
  if (res.statusCode > 0) {
    constexpr size_t kMaxHttpGetBodyBytes = 4096;
    if (!readBoundedHttpBody(http, kMaxHttpGetBodyBytes, true, timeoutMs, res.statusCode, res.body,
                               res.error)) {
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

bool hasPendingOtaVerify() { return false; }
bool confirmOtaValid() { return true; }
void rejectOtaAndRollback() {}
bool wasOtaRolledBack() { return false; }
bool supportsOta() {
#if defined(OTN_DISABLE_OTA)
  return false;
#else
  return true;
#endif
}
bool supportsHardwareRollback() { return false; }
std::string getActivePartitionName() {
#if defined(OTN_DISABLE_OTA)
  return "esp8266-1m-no-ota";
#else
  return "esp8266-single-ota";
#endif
}

#if !defined(OTN_DISABLE_OTA)
namespace {

constexpr size_t kOtaHeaderReserveBytes = 1024;

// Fetches parts of the firmware file; the connection stays open between parts where possible.
class OtaPieceSource {
 public:
  OtaPieceSource(BearSSL::WiFiClientSecure& client, const std::string& url, uint32_t timeoutMs)
      : client_(client), url_(url.c_str()), timeoutMs_(timeoutMs) {
    static const char* kHeaders[] = {"Content-Range"};
    http_.setTimeout(timeoutMs);
    http_.setReuse(true);
    http_.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http_.collectHeaders(kHeaders, 1);
  }

  PieceResponse request(size_t start, size_t length) {
    feedWatchdog();
    PieceResponse res;
    if (!http_.begin(client_, url_)) return res;
    char range[40];
    snprintf(range, sizeof(range), "bytes=%u-%u", static_cast<unsigned>(start),
             static_cast<unsigned>(start + length - 1));
    http_.addHeader("Range", range);
    {
      TlsWdtGuard wdtGuard;
      res.status = http_.GET();
    }
    res.contentLength = http_.getSize();
    contentRange_ = http_.header("Content-Range");
    res.contentRange = contentRange_.c_str();
    return res;
  }

  template <typename OnData>
  size_t read(size_t length, OnData onData) {
    WiFiClient* stream = openBodyStream(http_);
    if (!stream) return 0;
    BodyReadEnv env;
    return readHttpBodyChunks(*stream, length, timeoutMs_, env, [&](const uint8_t* data, size_t n) {
      feedWatchdog();
      return onData(data, n);
    });
  }

  void finish(bool complete) {
    if (complete) {
      http_.end();
    } else {
      close();
    }
  }

  void close() {
    if (const int err = client_.getLastSSLError()) lastTlsError_ = err;
    client_.stop();
    http_.end();
  }

  void waitBeforeRetry(uint8_t failures) {
    const uint32_t start = millis();
    while (millis() - start < 500UL * failures) {
      feedWatchdog();
      delay(10);
    }
  }

  int lastTlsError() const { return lastTlsError_; }

 private:
  BearSSL::WiFiClientSecure& client_;
  HTTPClient http_;
  String url_;
  String contentRange_;
  uint32_t timeoutMs_;
  int lastTlsError_ = 0;  // BearSSL code; 6 = record larger than the receive buffer
};

// Checks the image header, writes to the free flash area and hashes the file. The final byte is held
// back until SHA-256 succeeds so Update.isFinished() remains strictly false on mismatch (otherwise
// ESP8266 Updater::end(false) still commits eboot).
class PullOtaWriter {
 public:
  PullOtaWriter(size_t total, std::string& outError) : remaining_(total), total_(total), error_(outError) {}

  bool write(const uint8_t* data, size_t n) {
    if (n == 0 || n > remaining_) return n == 0;
    hasher_.update(data, n);
    remaining_ -= n;
    if (remaining_ == 0) heldByte_ = data[--n];

    if (!started_) {
      const size_t take = std::min(n, ota::kFwHeaderCheckBytes - headerLen_);
      std::memcpy(header_ + headerLen_, data, take);
      headerLen_ += take;
      data += take;
      n -= take;
      if (headerLen_ < ota::kFwHeaderCheckBytes) return true;
      if (!ota::validateFirmwareImageHeader(header_, headerLen_, getHardwareType(), error_)) return false;
      if (!Update.begin(total_, U_FLASH)) {
        error_ = std::string("Update.begin mislukt: ") + Update.getErrorString().c_str();
        return false;
      }
      started_ = true;
      if (!flash(header_, headerLen_)) return false;
    }
    return n == 0 || flash(data, n);
  }

  bool writeHeldByte() { return Update.write(&heldByte_, 1) == 1; }
  std::string finalHex() { return hasher_.finalHex(); }
  void abort() {
    if (started_) Update.end(false);
  }

 private:
  bool flash(const uint8_t* data, size_t n) {
    if (Update.write(const_cast<uint8_t*>(data), n) == n) return true;
    error_ = std::string("Update.write mislukt: ") + Update.getErrorString().c_str();
    return false;
  }

  security::Sha256 hasher_;
  size_t remaining_;
  size_t total_;
  std::string& error_;
  uint8_t header_[ota::kFwHeaderCheckBytes] = {};
  size_t headerLen_ = 0;
  uint8_t heldByte_ = 0;
  bool started_ = false;
};

}  // namespace
#endif  // !OTN_DISABLE_OTA

bool performPullOta(const std::string& url, const std::string& expectedSha256Hex,
                    uint32_t expectedSizeBytes, uint16_t timeoutSec, std::string& outError) {
#if defined(OTN_DISABLE_OTA)
  (void)url;
  (void)expectedSha256Hex;
  (void)expectedSizeBytes;
  (void)timeoutSec;
  outError = OTN_STR("OTA is niet beschikbaar op 1 MB flash; update via USB");
  return false;
#else
  // Enforce HTTPS for remote pull-OTA updates.
  if (url.rfind("https://", 0) != 0) {
    outError = OTN_STR("Pull-OTA vereist HTTPS URL");
    return false;
  }
  if (!ota::isValidSha256Hex(expectedSha256Hex)) {
    outError = OTN_STR("Pull-OTA vereist een geldige SHA-256 checksum (64 hex tekens)");
    return false;
  }

  // Heap-allocate BearSSL client, HTTPClient, SHA-256 state and buffers
  // to keep performPullOta well within the ESP8266 4KB cont-stack.
  std::unique_ptr<BearSSL::WiFiClientSecure> clientPtr(new BearSSL::WiFiClientSecure());
  BearSSL::WiFiClientSecure& client = *clientPtr;
  if (!prepareBearSslTrust(client, outError)) {
    return false;
  }
  const uint32_t timeoutMs = static_cast<uint32_t>(timeoutSec) * 1000UL;
  client.setTimeout(timeoutMs);
  std::string otaHost;
  uint16_t otaPort = 443;
  // Headers and body can share one TLS record, so leave room for the headers
  size_t pieceBytes = defaults::kBearSslRxBuf - kOtaHeaderReserveBytes;
  if (extractHostAndPort(url, otaHost, otaPort)) {
    pieceBytes = configureBearSslBuffers(client, otaHost, otaPort) - kOtaHeaderReserveBytes;
    bool mflnSupported = false;
    // This server keeps its records within the buffer, so larger pieces are safe and faster
    if (lookupMflnCache(otaHost, otaPort, mflnSupported) && mflnSupported) pieceBytes = 8192;
  } else {
    client.setBufferSizes(defaults::kBearSslRxBuf, defaults::kBearSslTxBuf);
  }
  client.setSSLVersion(BR_TLS12, BR_TLS12);

  const uint32_t freeSketch = ESP.getFreeSketchSpace();
  if (freeSketch <= 0x1000UL) {
    outError = OTN_STR("Onvoldoende OTA-flashruimte beschikbaar");
    return false;
  }
  const uint32_t maxSketchSpace = (freeSketch - 0x1000UL) & 0xFFFFF000UL;
  if (expectedSizeBytes < defaults::kMinFirmwareSizeBytes || expectedSizeBytes > maxSketchSpace) {
    outError = OTN_STR("OTA firmwaregrootte ongeldig of te groot voor beschikbare flashruimte");
    return false;
  }

  std::unique_ptr<OtaPieceSource> source(new OtaPieceSource(client, url, timeoutMs));
  std::unique_ptr<PullOtaWriter> writer(new PullOtaWriter(expectedSizeBytes, outError));
  size_t received = 0;
  int status = 0;
  const DownloadResult result = downloadInPieces(
      *source, expectedSizeBytes, pieceBytes,
      [&](const uint8_t* data, size_t n) { return writer->write(data, n); }, received, status);
  source->close();

  if (result != DownloadResult::kOk) {
    writer->abort();
    if (result == DownloadResult::kHttpError) {
      outError = OTN_STR("OTA download HTTP fout ") + std::to_string(status);
    } else if (result == DownloadResult::kWrongSize) {
      outError = OTN_STR("OTA firmwaregrootte wijkt af van het ondertekende manifest");
    } else if (result == DownloadResult::kIncomplete) {
      outError = OTN_STR("OTA download onvolledig (") + std::to_string(received) + OTN_STR(" van ") +
                 std::to_string(expectedSizeBytes) + " B, HTTP " + std::to_string(status) + ", TLS " +
                 std::to_string(source->lastTlsError()) + ")";
    }
    return false;  // kStopped: the writer has set outError
  }

  const std::string actualSha = writer->finalHex();
  if (!security::constantTimeEquals(actualSha, security::toLowerAscii(expectedSha256Hex))) {
    // Because the last byte was NOT written, isFinished() is false and end(false) calls _reset().
    Update.end(false);
    outError = OTN_STR("SHA-256 verificatie mislukt; update afgebroken");
    return false;
  }

  if (!writer->writeHeldByte()) {
    Update.end(false);
    outError = std::string("Laatste byte schrijven mislukt: ") + Update.getErrorString().c_str();
    return false;
  }

  if (!Update.end(true)) {
    outError = std::string("Update.end mislukt: ") + Update.getErrorString().c_str();
    return false;
  }
  return true;
#endif  // OTN_DISABLE_OTA
}

}  // namespace hal
}  // namespace otn

#endif  // OTN_TARGET_ESP8266
