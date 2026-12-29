#include "web/web_server_app.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <cmath>
#include <cstring>
#include <memory>

#if defined(OTN_TARGET_ESP8266)
#include <Updater.h>
#else
#include <Update.h>
#endif

#include "app/uptime_clock.h"
#include "app_version.h"
#include "generated/web_assets_gz.h"
#include "hal/hal_interfaces.h"
#include "ota/fw_image_check.h"
#include "network/wifi_util.h"
#include "ota_trusted_keys.h"
#include "security/hmac_helper.h"
#include "sensors/temp_filter.h"
#include "flash_string.h"

namespace otn {

namespace {

std::string sanitizeForLog(const char* raw, size_t maxLen = 64) {
  if (!raw) return "";
  std::string out;
  out.reserve(maxLen);
  for (size_t i = 0; raw[i] != '\0' && out.size() < maxLen; ++i) {
    const unsigned char c = static_cast<unsigned char>(raw[i]);
    if (c >= 0x20 && c <= 0x7E) {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('?');
    }
  }
  return out;
}

String extractAuthority(const String& urlOrOrigin) {
  String s = urlOrOrigin;
  if (s.startsWith("http://")) s = s.substring(7);
  else if (s.startsWith("https://")) s = s.substring(8);
  const int slash = s.indexOf('/');
  if (slash >= 0) s = s.substring(0, slash);
  const int query = s.indexOf('?');
  if (query >= 0) s = s.substring(0, query);
  const int hash = s.indexOf('#');
  if (hash >= 0) s = s.substring(0, hash);
  return s;
}

String extractHostWithoutPort(const String& rawHost) {
  String h = rawHost;
  h.trim();
  if (h.startsWith("[")) {
    const int closeBracket = h.indexOf(']');
    if (closeBracket >= 0) return h.substring(1, closeBracket);
    return h;
  }
  const int colon = h.indexOf(':');
  if (colon >= 0) return h.substring(0, colon);
  return h;
}

const char* methodName(HTTPMethod method) {
  switch (method) {
    case HTTP_GET: return "GET";
    case HTTP_POST: return "POST";
    default: return "OTHER";  // No other methods are registered
  }
}

std::string updateErrorString() {
#if defined(OTN_TARGET_ESP8266)
  return Update.getErrorString().c_str();
#else
  return Update.errorString();
#endif
}

}  // namespace

WebServerApp::WebServerApp(ConfigStore& configStore, NetworkManager& network,
                           TempService& tempService, TelemetryClient& telemetry, DiagLog& diag)
    : configStore_(configStore),
      network_(network),
      tempService_(tempService),
      telemetry_(telemetry),
      diag_(diag),
      authenticator_("OpenTempNode Admin", hal::fillRandomBytes) {}

void WebServerApp::begin() {
#if defined(OTN_TARGET_ESP8266)
  server_.collectHeaders("Origin", "Referer", "Host", "Authorization");
#else
  static const char* kCollectedHeaders[] = {"Origin", "Referer", "Host", "Authorization"};
  server_.collectHeaders(kCollectedHeaders, 4);
#endif
  registerRoutes();
  server_.begin();
}

void WebServerApp::loop() {
  server_.handleClient();
  if (pendingConfigApply_ && static_cast<int32_t>(millis() - applyConfigAtMs_) >= 0) {
    pendingConfigApply_ = false;
    applyStoredConfig();
  }
  if (pendingReboot_ && static_cast<int32_t>(millis() - rebootAtMs_) >= 0) {
    if (onBeforeRestart_) onBeforeRestart_();
    hal::restartDevice();
  }
}

void WebServerApp::scheduleRestart() {
  pendingReboot_ = true;
  rebootAtMs_ = millis() + 800;
}

bool WebServerApp::needsInitialSetup() const {
  return configStore_.config().adminPassword.empty();
}

bool WebServerApp::requireConfiguredAndAuth() {
  if (needsInitialSetup()) {
    sendMessage(428, false, OTN_STR("Stel eerst een beheerwachtwoord in op de startpagina"));
    return false;
  }
  return checkAuth();
}

bool WebServerApp::checkAuth() {
  if (authenticateRequest()) return true;
  sendAuthFailure();
  return false;
}

uint32_t WebServerApp::clientIp() { return static_cast<uint32_t>(server_.client().remoteIP()); }

bool WebServerApp::isViaHotspot() {
  return network_.isApActive() &&
         network_.apIp() == server_.client().localIP().toString().c_str();
}

bool WebServerApp::authenticateRequest() {
  using security::HttpAuthResult;
  // The status page and home automation poll by themselves; only a request that a person caused
  // keeps the hotspot free of connection attempts. The page adds active=1 while it is being used.
  const String uri = server_.uri();
  const bool polled = uri == "/api/status" || uri == "/api/reading" || uri == "/api/history";
  const bool byUser = !polled || server_.arg("active") == "1";
  const auto& cfg = configStore_.config();
  if (!cfg.adminPassword.empty()) {
    authResult_ = HttpAuthResult::Missing;
    const uint32_t ip = clientIp();
    if (loginGuard_.retryAfterSec(ip, millis()) > 0) return false;
    authResult_ = authenticator_.check(server_.header("Authorization").c_str(),
                                       methodName(server_.method()), server_.uri().c_str(),
                                       cfg.adminUser, cfg.adminPassword);
    if (authResult_ == HttpAuthResult::BadCredentials) {
      const uint32_t lockSec = loginGuard_.fail(ip, millis());
      if (lockSec > 0) {
        diag_.add(LogLevel::Warn, OTN_STR("Herhaalde mislukte loginpoging; tijdelijke blokkade (") +
                                      std::to_string(lockSec) + "s)");
      }
    }
    if (authResult_ != HttpAuthResult::Ok) return false;
    adminSeen_ = true;
    loginGuard_.success(ip, millis());
  }
  if (byUser && isViaHotspot()) network_.noteApActivity();
  return true;
}

void WebServerApp::sendAuthFailure() {
  const uint32_t retrySec = loginGuard_.retryAfterSec(clientIp(), millis());
  if (retrySec > 0) {
    server_.sendHeader("Retry-After", std::to_string(retrySec).c_str());
    sendMessage(429, false, OTN_STR("Te veel mislukte inlogpogingen; probeer opnieuw over ") +
                                std::to_string(retrySec) + " s");
    return;
  }
  const bool stale = authResult_ == security::HttpAuthResult::Stale;
  server_.sendHeader("WWW-Authenticate", authenticator_.challenge(stale).c_str());
  sendMessage(401, false, "Inloggen vereist");
}

bool WebServerApp::requireOwnHostDuringSetup() {
  if (!needsInitialSetup()) return true;
  const String host = extractHostWithoutPort(server_.header("Host"));
  // A router may add its own domain: OpenTempNode-1234.fritz.box
  const int dot = host.indexOf('.');
  const String name = dot > 0 ? host.substring(0, dot) : host;
  if (host.length() == 0 || parseIpv4(host.c_str()) != 0 ||
      name.equalsIgnoreCase(network_.hostname().c_str()) ||
      name.equalsIgnoreCase(network_.apSsid().c_str())) {
    return true;
  }
  sendMessage(403, false, OTN_STR("Open deze pagina via het IP-adres van het apparaat"));
  return false;
}

bool WebServerApp::requireIdleNetwork() {
  const bool sending = runtimeInfoProvider_ && runtimeInfoProvider_().sending;
  if (!sending && !network_.wifi().scanBusy()) return true;
  server_.sendHeader("Retry-After", "3");
  sendMessage(409, false, OTN_STR("Het apparaat verstuurt net een meting of zoekt netwerken; probeer het over enkele seconden opnieuw"));
  return false;
}

bool WebServerApp::storeConfig(DeviceConfig& candidate, bool forceWifi, std::string& outError) {
  const DeviceConfig& active = configStore_.config();
  WifiChange change = WifiChange::None;
  std::string ssid;
  std::string password;
  if (candidate.wifiSsid != active.wifiSsid || candidate.wifiPassword != active.wifiPassword) {
    ssid = candidate.wifiSsid;
    password = candidate.wifiPassword;
    change = ssid.empty() || forceWifi ? WifiChange::Replace : WifiChange::Test;
    // With a network to return to, the new settings are stored after they have proven to work.
    if (change == WifiChange::Test && !active.wifiSsid.empty()) {
      candidate.wifiSsid = active.wifiSsid;
      candidate.wifiPassword = active.wifiPassword;
    }
  }
  if (!configStore_.commit(candidate, outError)) return false;
  wifiStoreFailed_ = false;
  if (change != WifiChange::None) {
    wifiChange_ = change;
    newWifiSsid_ = ssid;
    newWifiPassword_ = password;
  }
  // Applied a moment later, so that the response arrives before the network changes.
  pendingConfigApply_ = true;
  applyConfigAtMs_ = millis() + 250;
  return true;
}

void WebServerApp::applyStoredConfig() {
  if (wifiChange_ == WifiChange::Test) network_.testWifi(newWifiSsid_, newWifiPassword_);
  if (wifiChange_ == WifiChange::Replace) network_.replaceWifi(newWifiSsid_, newWifiPassword_);
  wifiChange_ = WifiChange::None;
  newWifiSsid_.clear();
  security::wipeString(newWifiPassword_);
  if (onConfigChanged_) onConfigChanged_();
}

void WebServerApp::sendStored(const std::string& message) {
  const bool test = wifiChange_ == WifiChange::Test;
  JsonDocument doc;
  doc["message"] = test ? message + OTN_STR(" De WiFi-instellingen worden nu geprobeerd.") : message;
  doc["wifi_test"] = test;
  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

bool WebServerApp::checkSameOrigin() {
  const String host = server_.header("Host");
  if (server_.hasHeader("Origin")) {
    if (host.length() == 0) return false;
    const String origin = extractAuthority(server_.header("Origin"));
    return origin.length() > 0 && origin.equalsIgnoreCase(host);
  }
  if (server_.hasHeader("Referer")) {
    if (host.length() == 0) return false;
    const String ref = extractAuthority(server_.header("Referer"));
    return ref.length() > 0 && ref.equalsIgnoreCase(host);
  }
  return true;
}

void WebServerApp::abortActiveOta() {
  if (!otaStarted_) return;
#if defined(OTN_TARGET_ESP8266)
  Update.end(false);
#else
  Update.abort();
#endif
  otaStarted_ = false;
}

bool WebServerApp::writeOtaImage(const uint8_t* data, size_t len) {
  // Never fill the reserved space completely: on ESP8266 Update.end(false) would then still
  // activate an image whose signature was refused.
  if (otaSplitter_->imageBytes() + len >= otaMaxImageBytes_) {
    otaError_ = OTN_STR("Firmware is te groot voor de beschikbare OTA-ruimte");
    return false;
  }
  if (Update.write(const_cast<uint8_t*>(data), len) != len) {
    otaError_ = updateErrorString();
    return false;
  }
  return true;
}

void WebServerApp::finishOtaUpload() {
  ota::FirmwareTrailerInfo info;
  hal::feedWatchdog();
  const ota::OtaSigStatus sig = otaSplitter_->finish(hal::getHardwareType(), ota::kTrustedOtaKeys,
                                                     ota::kTrustedOtaKeyCount, info);
  hal::feedWatchdog();
  if (sig != ota::OtaSigStatus::Valid) {
    otaError_ = std::string("Firmware geweigerd: ") + ota::otaSigStatusMessage(sig);
    abortActiveOta();
    return;
  }
  otaStarted_ = false;
  if (!Update.end(true)) {
    otaError_ = updateErrorString();
    return;
  }
  otaOk_ = true;
  diag_.add(LogLevel::Info, OTN_STR("Handtekening geldig (") + info.version + ", sleutel " + info.keyId +
                                OTN_STR("); OTA upload voltooid, herstart volgt"));
}

void WebServerApp::sendJson(int code, const std::string& json) {
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("X-Frame-Options", "DENY");
  server_.sendHeader("Referrer-Policy", "no-referrer");
  server_.send(code, "application/json; charset=utf-8", json.c_str());
}

void WebServerApp::sendMessage(int code, bool ok, const std::string& msg) {
  JsonDocument doc;
  doc[ok ? "message" : "error"] = msg;
  std::string out;
  serializeJson(doc, out);
  sendJson(code, out);
}

void WebServerApp::registerRoutes() {
  server_.on("/", HTTP_GET, [this]() { handleIndex(); });
  server_.on("/index.html", HTTP_GET, [this]() { handleIndex(); });
  server_.on("/portal", HTTP_GET, [this]() { handlePortal(); });
  server_.on("/api/setup/status", HTTP_GET, [this]() { handleGetSetupStatus(); });
  server_.on("/api/setup", HTTP_POST, [this]() { handlePostSetup(); });
  server_.on("/api/status", HTTP_GET, [this]() { handleGetStatus(); });
  server_.on("/api/reading", HTTP_GET, [this]() { handleGetReading(); });
  server_.on("/api/history", HTTP_GET, [this]() { handleGetHistory(); });
  server_.on("/api/config", HTTP_GET, [this]() { handleGetConfig(); });
  server_.on("/api/config", HTTP_POST, [this]() { handlePostConfig(); });
  server_.on("/api/config/export", HTTP_GET, [this]() { handleExportConfig(); });
  server_.on("/api/config/import", HTTP_POST, [this]() { handleImportConfig(); });
  server_.on("/api/wifi/scan", HTTP_GET, [this]() { handleWifiScan(); });
  server_.on("/api/sensor/read", HTTP_POST, [this]() { handleManualRead(); });
  server_.on("/api/test-send", HTTP_POST, [this]() { handleTestSend(); });
  server_.on("/api/test-send/status", HTTP_GET, [this]() { handleGetTestSendStatus(); });
  server_.on("/api/find", HTTP_POST, [this]() { handleFindBoard(); });
  server_.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });
  server_.on("/api/factory-reset", HTTP_POST, [this]() { handleFactoryReset(); });
  server_.on("/api/ota/check", HTTP_GET, [this]() { handleOtaCheck(); });
  server_.on("/api/ota/install", HTTP_POST, [this]() { handleOtaInstall(); });
  server_.on(
      "/api/ota/upload", HTTP_POST,
      [this]() { handleOtaUploadResult(); },
      [this]() { handleOtaUploadChunk(); });

  server_.onNotFound([this]() { handleNotFound(); });
}

void WebServerApp::handleNotFound() {
  const String uri = server_.uri();
  if (uri == "/favicon.ico") {
    server_.sendHeader("Cache-Control", "max-age=86400");
    server_.send(204, "text/plain", "");
    return;
  }
  // Only devices on the hotspot get the captive portal: a redirect to the hotspot address leads
  // nowhere on the home network. A proxy script (wpad.dat) must not be answered with a page.
  if (uri.startsWith("/api/") || uri.endsWith("/wpad.dat") || !isViaHotspot()) {
    sendMessage(404, false, "Niet gevonden");
    return;
  }
  sendToPortal();
}

void WebServerApp::sendToPortal() {
  // Windows, Android and iOS open this in a small window that often cannot show a login prompt, so a
  // device with a password first explains where to go. During setup the page works right there.
  const std::string url = "http://" + network_.apIp() + (needsInitialSetup() ? "/" : "/portal");
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("Location", url.c_str(), true);
  server_.send(302, "text/plain", "");
}

void WebServerApp::handlePortal() {
  if (!isViaHotspot()) {
    server_.sendHeader("Location", "/", true);
    server_.send(302, "text/plain", "");
    return;
  }
  const std::string url = "http://" + network_.apIp() + "/";
  const std::string page =
      OTN_STR("<!DOCTYPE html><html lang=\"nl\"><meta charset=\"utf-8\"><meta name=\"viewport\" "
              "content=\"width=device-width,initial-scale=1\"><meta name=\"color-scheme\" "
              "content=\"light dark\"><title>OpenTempNode</title><body style=\"font-family:"
              "sans-serif;max-width:28rem;margin:2rem auto;padding:0 1rem\"><h1>OpenTempNode</h1>"
              "<p>Je bent verbonden met de hotspot van je sensor. Dit netwerk heeft geen internet; "
              "blijf toch verbonden.</p><p>Open je gewone browser en ga naar:</p><p><a href=\"") +
      url + "\" style=\"font-size:1.4rem\">" + url + OTN_STR("</a></p></body></html>");
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.send(200, "text/html; charset=utf-8", page.c_str());
}

void WebServerApp::handleIndex() {
  // First to the address of the hotspot and then the login, so that nobody types a password on a
  // page that seems to belong to another website.
  const String host = extractHostWithoutPort(server_.header("Host"));
  if (host.length() > 0 && isViaHotspot() && !host.equalsIgnoreCase(network_.apIp().c_str())) {
    sendToPortal();
    return;
  }
  if (!checkAuth()) return;
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("X-Frame-Options", "DENY");
  server_.sendHeader("Referrer-Policy", "no-referrer");
  server_.sendHeader("Content-Encoding", "gzip");
  server_.sendHeader("Vary", "Accept-Encoding");
  server_.send_P(200, "text/html; charset=utf-8",
                 reinterpret_cast<const char*>(web::kIndexHtmlGz), web::kIndexHtmlGzLen);
}

void WebServerApp::handleGetSetupStatus() {
  if (!requireOwnHostDuringSetup()) return;
  const auto& cfg = configStore_.config();
  JsonDocument doc;
  doc["needs_admin_password"] = needsInitialSetup();
  doc["needs_wifi"] = cfg.wifiSsid.empty();
  doc["device_name"] = cfg.deviceName;
  doc["device_id"] = cfg.deviceId;
  doc["hardware_type"] = hal::getHardwareType();
  doc["firmware_version"] = kFirmwareVersion;
  // Return SSID only when still in initial setup wizard so existing users see it.
  if (needsInitialSetup()) {
    doc["wifi_ssid"] = cfg.wifiSsid;
    const TempStats& ts = tempService_.stats();
    doc["sensor_type"] = cfg.sensorType;
    doc["sensor_ok"] = ts.status == TempSensorStatus::Ok;
    doc["temp_c"] = ts.currentC;
  }
  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

void WebServerApp::handlePostSetup() {
  if (!needsInitialSetup()) {
    sendMessage(403, false, OTN_STR("Beheerwachtwoord is al ingesteld"));
    return;
  }
  if (pendingReboot_) {
    sendMessage(503, false, OTN_STR("Het apparaat herstart; probeer het zo opnieuw"));
    return;
  }
  if (!requireOwnHostDuringSetup()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  const String rawBody = server_.arg("plain");
  if (rawBody.length() == 0 || static_cast<size_t>(rawBody.length()) > defaults::kMaxSetupBodyBytes) {
    sendMessage(400, false, OTN_STR("Ongeldige gegevensgrootte"));
    return;
  }
  hal::resetFreeContStack();

  std::unique_ptr<JsonDocument> docPtr(new JsonDocument());
  JsonDocument& doc = *docPtr;
  if (deserializeJson(doc, rawBody.c_str())) {
    sendMessage(400, false, "Ongeldige gegevens");
    return;
  }

  const std::string pwd = doc["admin_password"].is<const char*>()
                              ? std::string(doc["admin_password"].as<const char*>())
                              : std::string();
  if (pwd.size() < 8) {
    sendMessage(400, false, OTN_STR("Kies een beheerwachtwoord van minimaal 8 tekens"));
    return;
  }
  if (pwd.size() > 64) {
    sendMessage(400, false, OTN_STR("Beheerwachtwoord mag maximaal 64 tekens zijn"));
    return;
  }

  std::unique_ptr<DeviceConfig> candPtr(new DeviceConfig(configStore_.config()));
  DeviceConfig& candidate = *candPtr;
  candidate.adminUser = "admin";
  candidate.adminPassword = pwd;

  if (doc["device_name"].is<const char*>()) {
    const std::string name = doc["device_name"].as<const char*>();
    if (name.size() > 64) {
      sendMessage(400, false, OTN_STR("Apparaatnaam mag maximaal 64 tekens zijn"));
      return;
    }
    if (!name.empty()) candidate.deviceName = name;
  }
  if (doc["wifi_ssid"].is<const char*>()) {
    const std::string newSsid = doc["wifi_ssid"].as<const char*>();
    if (!newSsid.empty()) {
      const std::string newWifiPwd = doc["wifi_password"].is<const char*>()
                                         ? std::string(doc["wifi_password"].as<const char*>())
                                         : std::string();
      if (!newWifiPwd.empty() || newSsid != candidate.wifiSsid) candidate.wifiPassword = newWifiPwd;
      candidate.wifiSsid = newSsid;
      if (newSsid.size() > kMaxSsidBytes || !isValidWifiPassword(candidate.wifiPassword)) {
        sendMessage(400, false, OTN_STR("WiFi-naam mag maximaal 32 bytes zijn; het wachtwoord 8 tot 63 tekens, of leeg bij een open netwerk"));
        return;
      }
    }
  }

  std::string err;
  if (!storeConfig(candidate, false, err)) {
    sendMessage(500, false, err);
    return;
  }

  diag_.add(LogLevel::Info, OTN_STR("Eerste installatie voltooid: beheerwachtwoord ingesteld"));
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  if (hal::getFreeContStack() > 0) {
    Serial.print("OTN:CS setup=");
    Serial.println(hal::getFreeContStack());
  }
#endif
  sendStored(OTN_STR("Beheerwachtwoord opgeslagen. Log in met gebruikersnaam admin."));
}

void WebServerApp::addWifiDetails(JsonDocument& doc) {
  const WifiMachine& wifi = network_.wifi();
  const uint32_t now = millis();
  doc[F("wifi_phase")] = wifiPhaseName(wifi.phase(now));
  doc[F("wifi_spare")] = wifi.up() && wifi.onSpare();
  doc[F("wifi_mode")] = network_.modeName();
  doc[F("wifi_channel")] = network_.channel();
  doc[F("wifi_dhcp")] = network_.isConnected() ? "ok" : wifi.associatedWithoutIp() ? "waiting" : "none";
  doc[F("wifi_attempts")] = wifi.attempts();
  doc[F("wifi_last_fail")] = wifiFailName(wifi.lastFail());
  doc[F("wifi_disconnect_reason")] = network_.lastDisconnectReason();
  doc[F("wifi_outage_sec")] = configStore_.config().wifiSsid.empty() ? 0 : network_.outageSec();
  doc[F("wifi_next_retry_sec")] = wifi.msUntilAttempt(now) / 1000UL;
  doc[F("ap_reason")] = !wifi.apActive() ? "none" : wifi.ssid().empty() ? "setup" : "fallback";
  doc[F("ap_clients")] = wifi.apClientCount();
  doc[F("ap_uptime_sec")] = network_.apUptimeSec();
  doc[F("ap_start_failures")] = wifi.apStartFailures();
  doc[F("ap_closing_sec")] = (wifi.msUntilApStop(now) + 999UL) / 1000UL;
  doc[F("dns_external")] = configStore_.config().dnsExternal;
#if defined(OTN_TARGET_ESP32)
  doc[F("mdns_supported")] = true;
  doc[F("mdns_name")] = network_.mdnsName();
#endif
  doc[F("reached_via")] = isViaHotspot() ? "hotspot" : "network";
  doc[F("wifi_test")] = wifiTestName(wifi.test());
  if (wifi.test() != WifiTest::None) {
    doc[F("wifi_test_id")] = wifi.testId();
    doc[F("wifi_test_fail")] = wifiFailName(wifi.testFail());
    doc[F("wifi_test_restored")] = wifi.testRestored();
    doc[F("wifi_test_stored")] = wifi.test() == WifiTest::Ok && !wifiStoreFailed_;
  }
}

void WebServerApp::handleGetStatus() {
  if (!requireConfiguredAndAuth()) return;
  hal::resetFreeContStack();
  const auto& cfg = configStore_.config();
  const auto& ts = tempService_.stats();
  const auto& tx = telemetry_.status();
  const OtaUpdateInfo ota = otaInfoProvider_ ? otaInfoProvider_() : OtaUpdateInfo{};

  std::unique_ptr<JsonDocument> docPtr(new JsonDocument());
  JsonDocument& doc = *docPtr;
  doc[F("device_name")] = cfg.deviceName;
  doc[F("device_id")] = cfg.deviceId;
  doc[F("chip_id")] = hal::getChipIdString();
  doc[F("mac")] = hal::getMacString();
  doc[F("hardware_type")] = hal::getHardwareType();
  doc[F("firmware_version")] = kFirmwareVersion;
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  doc[F("debug_mode")] = true;
#else
  doc[F("debug_mode")] = false;
#endif
  doc[F("partition")] = hal::getActivePartitionName();
  doc[F("ota_supported")] = hal::supportsOta();
  doc[F("hw_rollback")] = hal::supportsHardwareRollback();
  const uint64_t upSec64 = uptime::nowSeconds64();
  const uint32_t upSec32 = static_cast<uint32_t>(upSec64);
  doc[F("uptime_sec")] = upSec64;
  const uint32_t curFreeHeap = hal::getFreeHeap();
  const uint32_t curMaxAlloc = hal::getMaxAllocBlock();
  uint32_t minFreeHeap = curFreeHeap;
  uint32_t minMaxAlloc = curMaxAlloc;
  if (heapWatermarkProvider_) {
    heapWatermarkProvider_(minFreeHeap, minMaxAlloc);
  }
  doc[F("free_heap")] = curFreeHeap;
  doc[F("max_alloc")] = curMaxAlloc;
  doc[F("min_free_heap")] = minFreeHeap;
  doc[F("min_max_alloc")] = minMaxAlloc;
  doc[F("heap_frag")] = hal::getHeapFragmentation();
  doc[F("warn_plaintext_api_creds")] =
      (cfg.apiEnabled && !cfg.apiUseHttps && (!cfg.apiKey.empty() || !cfg.hmacSecret.empty()));
  doc[F("reset_reason")] = hal::getResetReason();
  doc[F("config_warning")] = configStore_.lastLoadWarning();
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  doc[F("reset_info")] = hal::getResetInfo();
  const hal::CrashBreadcrumb prevBc = hal::getPreviousCrashBreadcrumb();
  if (prevBc.valid) {
    doc[F("prev_stop")] = "#" + std::to_string(prevBc.bootCount) + " " + prevBc.stage +
                       " (heap=" + std::to_string(prevBc.freeHeap) +
                       " max=" + std::to_string(prevBc.maxBlock) + ")";
  } else {
    doc[F("prev_stop")] = "-";
  }
  std::string prevLog;
  if (hal::storageExists(defaults::kPrevDiagLogPath)) {
    hal::storageReadFile(defaults::kPrevDiagLogPath, prevLog);
    if (prevLog.size() > 1536) prevLog = prevLog.substr(prevLog.size() - 1536);
  }
  doc[F("prev_log")] = prevLog;
#endif
  doc[F("ntp_synced")] = network_.isTimeSynced();
  doc[F("ntp_status")] = network_.ntpStatusString();
  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
  doc[F("server_epoch")] = (nowEpoch >= defaults::kMinValidEpoch) ? nowEpoch : 0;
#if defined(OTN_TARGET_ESP32)
  doc[F("wifi_tx_power_supported")] = true;
#else
  doc[F("wifi_tx_power_supported")] = false;
#endif

  doc[F("wifi_connected")] = network_.isConnected();
  doc[F("ip_ok")] = network_.isConnected();
  doc[F("wifi_status")] = network_.statusText();
  doc[F("wifi_disconnects")] = network_.wifi().disconnects();
  doc[F("last_wifi_connect_epoch")] = network_.lastConnectEpoch();
  doc[F("last_wifi_connect_uptime")] = network_.lastConnectUptimeSec();
  doc[F("last_wifi_disconnect_epoch")] = network_.lastDisconnectEpoch();
  doc[F("last_wifi_disconnect_uptime")] = network_.lastDisconnectUptimeSec();
  doc[F("ip")] = network_.localIp();
  doc[F("rssi")] = network_.rssi();
  doc[F("ap_active")] = network_.isApActive();
  doc[F("ap_ssid")] = network_.apSsid();
  doc[F("ap_ip")] = network_.apIp();
  addWifiDetails(doc);

  doc[F("has_reading")] = ts.hasValidReading;
  doc[F("raw_temp_c")] = ts.rawCurrentC;
  doc[F("temp_c")] = ts.currentC;
  doc[F("temp_min")] = ts.minC;
  doc[F("temp_max")] = ts.maxC;
  doc[F("temp_offset_c")] = cfg.tempOffsetC;
  doc[F("sensor_type")] = sensorTypeToString(tempService_.sensorType());
  doc[F("has_humidity")] = ts.hasHumidity;
  doc[F("raw_humidity_pct")] = ts.rawHumidityPct;
  doc[F("humidity_pct")] = ts.humidityPct;
  doc[F("humidity_min")] = ts.humidityMinPct;
  doc[F("humidity_max")] = ts.humidityMaxPct;
  doc[F("hum_offset_pct")] = cfg.humOffsetPct;
  doc[F("has_pressure")] = ts.hasPressure;
  doc[F("raw_pressure_hpa")] = ts.rawPressurePa / 100.0f;
  doc[F("pressure_hpa")] = ts.pressurePa / 100.0f;
  doc[F("pressure_min_hpa")] = ts.pressureMinPa / 100.0f;
  doc[F("pressure_max_hpa")] = ts.pressureMaxPa / 100.0f;
  doc[F("pres_offset_hpa")] = cfg.presOffsetHpa;
  doc[F("valid_reads")] = ts.validReadCount;
  doc[F("temp_errors")] = ts.errorCount;
  doc[F("sensor_ok")] = (ts.status == TempSensorStatus::Ok);
  doc[F("sensor_status")] = tempStatusToString(ts.status);
  doc[F("sensor_addr")] = tempService_.sensorAddressHex();
  if (!cfg.sensor2Id.empty()) {
    doc[F("sensor2_status")] = tempStatusToString(ts.secondStatus);
    if (ts.hasSecond) doc[F("temp2_c")] = ts.secondC;
  }
  doc[F("sensors_found")] = tempService_.foundAddresses();
  doc[F("onewire_pin")] = tempService_.pin();
  doc[F("i2c_sda_pin")] = tempService_.sdaPin();
  doc[F("i2c_scl_pin")] = tempService_.sclPin();
  doc[F("last_read_epoch")] = ts.lastValidEpoch;
  doc[F("last_read_uptime")] = ts.lastValidUptimeSec;
  doc[F("reading_stale")] = isReadingStale(ts, upSec32, cfg.intervalSec);
  doc[F("reading_age_sec")] = (ts.hasValidReading && upSec32 >= ts.lastValidUptimeSec)
                               ? (upSec32 - ts.lastValidUptimeSec)
                               : 0UL;

  doc[F("last_send_epoch")] = tx.lastSuccessEpoch;
  doc[F("last_send_uptime")] = tx.lastSuccessUptimeSec;
  doc[F("last_fail_epoch")] = tx.lastFailureEpoch;
  doc[F("last_fail_uptime")] = tx.lastFailureUptimeSec;
  doc[F("last_http_status")] = tx.lastHttpStatus;
  doc[F("last_tls")] = tx.lastTlsUsed;
  doc[F("last_mfln")] = tx.lastMflnNegotiated;
  doc[F("api_reachability")] = apiReachabilityToString(tx.apiReachability);
  doc[F("last_error_kind")] = apiErrorKindToString(tx.lastErrorKind);
  doc[F("last_error_permanent")] = tx.lastErrorPermanent;
  doc[F("tls_status")] = !cfg.apiUseHttps ? "not_used"
                      : (!tx.tlsEverChecked ? "unknown"
                         : (tx.lastTlsOk ? "ok" : "error"));
  doc[F("last_tls_error")] = tx.lastTlsError;
  doc[F("tx_ok")] = tx.successCount;
  doc[F("tx_fail")] = tx.failureCount;
  doc[F("last_tx_error")] = tx.lastError;
  doc[F("retry_delay_sec")] = telemetry_.nextRetryDelayMs(cfg.intervalSec, 0) / 1000UL;

  if (runtimeInfoProvider_) {
    const RuntimeInfo rt = runtimeInfoProvider_();
    doc[F("next_measurement_sec")] = rt.nextMeasurementSec;
    doc[F("missed_measurements")] = rt.missedMeasurements;
    doc[F("tx_busy")] = rt.sending;
    doc[F("buffer_enabled")] = cfg.bufferEnabled;
    if (cfg.limitsEnabled) doc[F("limit_state")] = limitStateName(rt.limitState);
    doc[F("buffer_count")] = rt.bufferCount;
    doc[F("buffer_capacity")] = rt.bufferCapacity;
    doc[F("buffer_dropped")] = rt.bufferDropped;
    doc[F("buffer_without_time")] = rt.bufferWithoutTime;
    doc[F("tx_background")] = rt.sendsInBackground;
    doc[F("ota_pending_verify")] = rt.otaPendingVerify;
    doc[F("ota_rolled_back")] = rt.otaRolledBack;
  }

  doc[F("ota_update_available")] = ota.updateAvailable;
  doc[F("ota_latest_version")] = ota.latestVersion;
  doc[F("ota_channel")] = ota.channel.empty() ? cfg.otaChannel : ota.channel;
  doc[F("ota_can_install")] = (hal::supportsOta() && ota.updateAvailable &&
                            ota.installable());
  doc[F("ota_message")] = ota.message;
  doc[F("ota_last_check_epoch")] = ota.lastCheckEpoch;

  const LogEntry* le = diag_.lastError();
  doc[F("last_log_error")] = le ? le->message : "";

  JsonArray logs = doc[F("logs")].to<JsonArray>();
  const size_t cnt = diag_.count();
  std::unique_ptr<LogEntry> entryPtr(new LogEntry());
  for (size_t i = 0; i < cnt; ++i) {
    if (diag_.get(i, *entryPtr)) {
      JsonObject o = logs.add<JsonObject>();
      o["up"] = entryPtr->uptimeSec;
      o["ep"] = entryPtr->epochSec;
      o["lvl"] = (entryPtr->level == LogLevel::Error) ? "ERR"
                 : (entryPtr->level == LogLevel::Warn ? "WRN" : "INF");
      o["msg"] = entryPtr->repeats == 0
                     ? std::string(entryPtr->message)
                     : std::string(entryPtr->message) + " (" + std::to_string(entryPtr->repeats + 1) + "x)";
    }
  }

  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  if (hal::getFreeContStack() > 0) {
    Serial.print("OTN:CS status=");
    Serial.println(hal::getFreeContStack());
  }
#endif
}

// The current measurement only: small and stable, for Home Assistant and scripts.
void WebServerApp::handleGetReading() {
  if (!requireConfiguredAndAuth()) return;
  const auto& cfg = configStore_.config();
  if (!cfg.readingApiEnabled) {
    sendMessage(403, false, OTN_STR("Uitlezen staat uit; zet het aan onder Instellingen, Toegang"));
    return;
  }
  const TempStats& ts = tempService_.stats();
  const uint32_t now = uptime::nowSeconds32();
  const bool stale = isReadingStale(ts, now, cfg.intervalSec);
  JsonDocument doc;
  doc[F("device_id")] = cfg.deviceId.empty() ? hal::getChipIdString() : cfg.deviceId;
  doc[F("device_name")] = cfg.deviceName;
  doc[F("sensor_type")] = sensorTypeToString(tempService_.sensorType());
  // False when the last measurement is missing or too old to act on
  doc[F("valid")] = ts.hasValidReading && !stale;
  if (ts.hasValidReading) {
    const auto rounded = [](float v) { return std::lround(v * 100.0f) / 100.0; };
    doc[F("temperature_c")] = rounded(ts.currentC);
    if (ts.hasSecond) doc[F("temperature_2_c")] = rounded(ts.secondC);
    if (ts.hasHumidity) doc[F("humidity_pct")] = rounded(ts.humidityPct);
    if (ts.hasPressure) doc[F("pressure_hpa")] = rounded(ts.pressurePa / 100.0f);
    doc[F("age_sec")] = now - ts.lastValidUptimeSec;
    if (ts.lastValidEpoch > 0) doc[F("measured_at")] = ts.lastValidEpoch;
  }
  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

void WebServerApp::handleGetHistory() {
  if (!requireConfiguredAndAuth()) return;
  sendJson(200, historyProvider_ ? historyProvider_() : std::string("{}"));
}

void WebServerApp::handleGetConfig() {
  if (!requireConfiguredAndAuth()) return;
  std::string out;
  serializeConfigJson(configStore_.config(), out, false);
  sendJson(200, out);
}

void WebServerApp::handlePostConfig() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  hal::resetFreeContStack();

  const String rawBody = server_.arg("plain");
  if (rawBody.length() == 0 || static_cast<size_t>(rawBody.length()) > defaults::kMaxImportBodyBytes) {
    sendMessage(400, false, OTN_STR("Ongeldige configuratiegrootte (max 3072 bytes)"));
    return;
  }
  const std::string body = rawBody.c_str();
  const std::string prevManifestUrl = configStore_.config().otaManifestUrl;
  std::unique_ptr<DeviceConfig> candPtr(new DeviceConfig(configStore_.config()));
  DeviceConfig& candidate = *candPtr;
  std::string err;
  if (!deserializeConfigJson(body, candidate, true, err)) {
    sendMessage(400, false, err);
    return;
  }

  // Keep admin password mandatory once configured (cannot clear via API).
  if (candidate.adminPassword.empty()) {
    sendMessage(400, false, OTN_STR("Beheerwachtwoord is verplicht en kan niet worden gewist"));
    return;
  }

  // Require an existing admin password before changing the OTA manifest URL (prevents hijacking pull-OTA).
  if (candidate.otaManifestUrl != prevManifestUrl && configStore_.config().adminPassword.empty()) {
    sendMessage(403, false, OTN_STR("Stel eerst een admin-wachtwoord in onder Instellingen, Toegang voordat je de OTA manifest-URL wijzigt"));
    return;
  }

  if (!storeConfig(candidate, server_.arg("wifi_force") == "1", err)) {
    diag_.add(LogLevel::Error, std::string("Config opslaan mislukt: ") + err);
    sendMessage(500, false, err);
    return;
  }

#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  if (hal::getFreeContStack() > 0) {
    diag_.add(LogLevel::Info, "Config cs=" + std::to_string(hal::getFreeContStack()));
  }
#endif
  diag_.add(LogLevel::Info, OTN_STR("Configuratie bijgewerkt en opgeslagen"));
  sendStored(OTN_STR("Configuratie opgeslagen."));
}

void WebServerApp::handleExportConfig() {
  if (!requireConfiguredAndAuth()) return;
  std::string out;
  if (!serializeConfigExportJson(configStore_.config(), out)) {
    sendMessage(500, false, OTN_STR("Configuratie exporteren mislukt"));
    return;
  }
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("X-Frame-Options", "DENY");
  server_.sendHeader("Referrer-Policy", "no-referrer");
  server_.sendHeader("Content-Disposition", "attachment; filename=\"opentempnode-config.json\"");
  server_.send(200, "application/json; charset=utf-8", out.c_str());
}

void WebServerApp::handleImportConfig() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  const String rawBody = server_.arg("plain");
  if (rawBody.length() == 0 || static_cast<size_t>(rawBody.length()) > defaults::kMaxImportBodyBytes) {
    sendMessage(400, false, OTN_STR("Ongeldige bestandsgrootte (max 3072 bytes)"));
    return;
  }
  const std::string body = rawBody.c_str();

  std::unique_ptr<DeviceConfig> candPtr(new DeviceConfig(configStore_.config()));
  DeviceConfig& candidate = *candPtr;
  std::string err;
  std::string warn;
  if (!deserializeConfigImportJson(body, candidate, err, &warn)) {
    diag_.add(LogLevel::Warn, std::string("Config import geweigerd: ") + err);
    sendMessage(400, false, err);
    return;
  }

  if (!storeConfig(candidate, false, err)) {
    diag_.add(LogLevel::Error, std::string("Config import opslaan mislukt: ") + err);
    sendMessage(500, false, err);
    return;
  }

  diag_.add(LogLevel::Info, warn.empty()
                                ? "Configuratie geïmporteerd (geheimen behouden)"
                                : ("Configuratie geïmporteerd: " + warn));
  sendStored(OTN_STR("Configuratie geïmporteerd") + (warn.empty() ? "." : " (" + warn + ").") +
             OTN_STR(" Wachtwoorden en sleutels zijn behouden."));
}

// Without parameters: the list of networks as in earlier versions, but 202 with an empty list while
// the scan is running. With v=2: an object with the status; refresh=1 starts a new scan.
void WebServerApp::handleWifiScan() {
  if (!requireOwnHostDuringSetup() || !checkAuth()) return;
  const bool v2 = server_.arg("v") == "2";
  WifiScan state = network_.wifi().scan();
  bool busy = network_.wifi().scanBusy();
  const bool failed = state == WifiScan::Failed && !busy;
  if (!v2 && failed && scanStartedByList_) {
    scanStartedByList_ = false;
    sendMessage(503, false, OTN_STR("Zoeken naar netwerken is mislukt; probeer het opnieuw"));
    return;
  }
  const bool wanted = v2 ? server_.arg("refresh") == "1" : !network_.hasScanResults();
  if (wanted && !busy) {
    if (!network_.requestScan()) {
      sendMessage(409, false, OTN_STR("WiFi-instellingen worden getest; zoek daarna opnieuw"));
      return;
    }
    busy = true;
    scanStartedByList_ = !v2;
  }

  JsonDocument doc;
  JsonArray list;
  if (v2) {
    doc["status"] = busy ? "running" : failed ? "failed" : network_.hasScanResults() ? "done" : "idle";
    doc["age_sec"] = network_.scanAgeSec();
    list = doc["networks"].to<JsonArray>();
  } else {
    list = doc.to<JsonArray>();
  }
  if (!busy) {
    for (const WifiNetwork& n : network_.scanResults()) {
      JsonObject o = list.add<JsonObject>();
      o["ssid"] = n.ssid;
      o["rssi"] = n.rssi;
      o["encrypted"] = n.security != WifiSecurity::Open;
      o["channel"] = n.channel;
      o["security"] = wifiSecurityName(n.security);
    }
  }
  std::string out;
  serializeJson(doc, out);
  sendJson(busy && !v2 ? 202 : 200, out);
}

void WebServerApp::handleManualRead() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  if (onManualRead_) onManualRead_();
  const std::string d = tempService_.lastDiag();
  sendMessage(200, true, d.empty() ? "Meting uitgevoerd" : ("Meting: " + d));
}

void WebServerApp::handleTestSend() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  if (!onRequestTestSend_) {
    sendMessage(500, false, OTN_STR("Test handler niet beschikbaar"));
    return;
  }
  if (!onRequestTestSend_()) {
    sendMessage(409, false, OTN_STR("Testverzending loopt al"));
    return;
  }
  sendJson(202, "{\"pending\":true,\"message\":\"Testverzending gestart...\"}");
}

void WebServerApp::handleFindBoard() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  if (!onFindBoard_ || !onFindBoard_()) {
    sendMessage(409, false, OTN_STR("Het lampje zit op dezelfde pin als de sensor en kan niet knipperen"));
    return;
  }
  sendMessage(200, true, OTN_STR("Het lampje op het bordje knippert nu een minuut lang snel"));
}

void WebServerApp::handleGetTestSendStatus() {
  if (!requireConfiguredAndAuth()) return;
  const TestSendStatus st = testSendStatusProvider_ ? testSendStatusProvider_() : TestSendStatus{};
  JsonDocument doc;
  doc["pending"] = st.pending;
  doc["done"] = (!st.pending && st.hasResult);
  doc["ok"] = st.result.ok;
  doc["http_status"] = st.result.httpStatus;
  doc["message"] = st.result.message;
  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

void WebServerApp::handleReboot() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  diag_.add(LogLevel::Info, OTN_STR("Handmatige herstart aangevraagd"));
  scheduleRestart();
  sendMessage(200, true, OTN_STR("Apparaat wordt herstart..."));
}

void WebServerApp::handleFactoryReset() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  std::string err;
  if (!configStore_.factoryReset(hal::getChipIdString(), err)) {
    diag_.add(LogLevel::Error, std::string("Fabrieksreset mislukt: ") + err);
    sendMessage(500, false, err.empty() ? "Fabrieksreset mislukt" : err);
    return;
  }
  hal::storageRemove(defaults::kTelemetryBufferPath);
  hal::storageRemove(defaults::kHistoryPath);
  hal::storageRemove(defaults::kPortalUpdatePath);
  hal::storageRemove(defaults::kPortalConfigPath);
  pendingConfigApply_ = false;
  onBeforeRestart_ = nullptr;  // Measurements do not survive a factory reset
  diag_.add(LogLevel::Warn, OTN_STR("Fabrieksinstellingen hersteld"));
  scheduleRestart();
  sendMessage(200, true, OTN_STR("Fabrieksinstellingen hersteld; herstart..."));
}

void WebServerApp::handleOtaCheck() {
  if (!requireConfiguredAndAuth() || !requireIdleNetwork()) return;
  const OtaUpdateInfo info = onOtaCheck_ ? onOtaCheck_() : OtaUpdateInfo{};

  JsonDocument doc;
  doc["current_version"] = kFirmwareVersion;
  doc["latest_version"] = info.latestVersion;
  doc["channel"] = info.channel;
  doc["update_available"] = info.updateAvailable;
  doc["can_install"] = (hal::supportsOta() && info.updateAvailable &&
                        info.installable());
  doc["message"] = info.message;

  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

void WebServerApp::handleOtaInstall() {
  if (!requireConfiguredAndAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, OTN_STR("Origin niet toegestaan"));
    return;
  }
  if (!hal::supportsOta()) {
    sendMessage(400, false, OTN_STR("OTA is niet beschikbaar op 1 MB flash; update via USB"));
    return;
  }
  if (configStore_.config().adminPassword.empty()) {
    sendMessage(403, false, OTN_STR("Stel eerst een admin-wachtwoord in onder Instellingen, Toegang voordat je firmware installeert"));
    return;
  }
  if (!requireIdleNetwork()) return;
  if (!onOtaCheck_ || !onOtaInstall_) {
    sendMessage(500, false, OTN_STR("OTA handler niet beschikbaar"));
    return;
  }

  // Always refresh manifest directly before installing to guarantee fresh URL + SHA-256.
  const OtaUpdateInfo info = onOtaCheck_();
  if (!info.checkSucceeded) {
    sendMessage(502, false, info.message);
    return;
  }
  if (!info.updateAvailable) {
    sendMessage(400, false, OTN_STR("Geen nieuwere versie beschikbaar"));
    return;
  }
  if (!info.installable()) {
    sendMessage(400, false, OTN_STR("Manifest bevat geen geldige HTTPS download-URL of SHA-256 voor dit hardwaretype"));
    return;
  }

  std::string err;
  if (!onOtaInstall_(info, err)) {
    sendMessage(502, false, err);
    return;
  }
  scheduleRestart();
  sendMessage(200, true, "Update naar " + info.latestVersion + OTN_STR(" geïnstalleerd; apparaat herstart..."));
}

void WebServerApp::handleOtaUploadChunk() {
  HTTPUpload& upload = server_.upload();

  if (upload.status == UPLOAD_FILE_START) {
    abortActiveOta();
    otaOk_ = false;
    otaHeaderChecked_ = false;
    otaHeaderLen_ = 0;
    otaError_.clear();
    // Never send a 401 response inside the chunk callback; handleOtaUploadResult() does that.
    otaAuthorized_ = authenticateRequest();
    if (!otaAuthorized_) {
      otaError_ = "Niet geautoriseerd";
      return;
    }
    if (!checkSameOrigin()) {
      otaError_ = OTN_STR("Origin niet toegestaan");
      return;
    }
    if (!hal::supportsOta()) {
      otaError_ = OTN_STR("OTA is niet beschikbaar op 1 MB flash; update via USB");
      return;
    }
    // Require admin password unconditionally (even during AP+STA fallback reachable on LAN).
    if (configStore_.config().adminPassword.empty()) {
      otaError_ = OTN_STR("Stel eerst een admin-wachtwoord in onder Instellingen, Toegang voordat je firmware uploadt");
      return;
    }
    otaSplitter_.reset(new ota::FirmwareTrailerSplitter());
    otaSplitter_->reset();
    diag_.add(LogLevel::Info, "OTA upload gestart: " + sanitizeForLog(upload.filename.c_str()));
  } else if (upload.status == UPLOAD_FILE_WRITE && otaError_.empty() && otaSplitter_) {
    hal::feedWatchdog();
    const uint8_t* ptr = upload.buf;
    size_t remaining = upload.currentSize;
    const auto sink = [this](const uint8_t* data, size_t len) { return writeOtaImage(data, len); };

    // Validate the firmware image header before calling Update.begin() so wrong-board
    // or -merged.bin uploads never erase or touch flash.
    if (!otaHeaderChecked_) {
      const size_t need = ota::kFwHeaderCheckBytes - otaHeaderLen_;
      const size_t take = (remaining < need) ? remaining : need;
      if (take > 0) {
        std::memcpy(otaHeaderBuf_ + otaHeaderLen_, ptr, take);
        otaHeaderLen_ += take;
        ptr += take;
        remaining -= take;
      }
      if (otaHeaderLen_ < ota::kFwHeaderCheckBytes) {
        return;
      }
      otaHeaderChecked_ = true;
      std::string hdrErr;
      if (!ota::validateFirmwareImageHeader(otaHeaderBuf_, otaHeaderLen_,
                                            hal::getHardwareType(), hdrErr)) {
        otaError_ = hdrErr;
        return;
      }
#if defined(OTN_TARGET_ESP8266)
      const uint32_t freeSketch = ESP.getFreeSketchSpace();
      if (freeSketch <= 0x1000UL) {
        otaError_ = OTN_STR("Onvoldoende OTA-flashruimte beschikbaar");
        return;
      }
      otaMaxImageBytes_ = (freeSketch - 0x1000UL) & 0xFFFFF000UL;
      const bool begun = Update.begin(otaMaxImageBytes_, U_FLASH);
#else
      otaMaxImageBytes_ = defaults::kEsp32MaxOtaSlotBytes;
      const bool begun = Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH);
#endif
      if (!begun) {
        otaError_ = updateErrorString();
        return;
      }
      otaStarted_ = true;
      if (!otaSplitter_->feed(otaHeaderBuf_, otaHeaderLen_, sink)) {
        abortActiveOta();
        return;
      }
    }

    if (otaStarted_ && remaining > 0 && !otaSplitter_->feed(ptr, remaining, sink)) {
      abortActiveOta();
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (otaError_.empty() && !otaHeaderChecked_) {
      ota::validateFirmwareImageHeader(otaHeaderBuf_, otaHeaderLen_, hal::getHardwareType(),
                                       otaError_);
    }
    if (otaError_.empty() && !otaStarted_) otaError_ = OTN_STR("Geen geldige firmwaredata ontvangen");
    if (otaError_.empty()) {
      finishOtaUpload();
    } else {
      abortActiveOta();
    }
    otaSplitter_.reset();
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    abortActiveOta();
    otaSplitter_.reset();
    otaAuthorized_ = false;
    otaError_ = OTN_STR("OTA upload afgebroken");
  }
}

void WebServerApp::handleOtaUploadResult() {
  if (needsInitialSetup()) {
    requireConfiguredAndAuth();
    return;
  }
  // The credentials were checked at the start of the upload and cannot be checked twice.
  const bool authorized = otaAuthorized_;
  const bool ok = otaOk_;
  const std::string err = otaError_;
  otaAuthorized_ = false;
  otaOk_ = false;
  otaError_.clear();
  if (!authorized) {
    sendAuthFailure();
    return;
  }
  if (ok) {
    scheduleRestart();
    sendMessage(200, true, OTN_STR("Firmware bijgewerkt; herstart..."));
  } else {
    diag_.add(LogLevel::Error, std::string("OTA fout: ") + err);
    sendMessage(500, false, err.empty() ? "OTA mislukt" : err);
  }
}

}  // namespace otn
