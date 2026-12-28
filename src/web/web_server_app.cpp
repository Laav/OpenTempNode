#include "web/web_server_app.h"

#include <Arduino.h>
#include <ArduinoJson.h>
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
#include "ota_trusted_keys.h"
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

bool isValidOtaManifestEntry(const std::string& url, const std::string& sha256Hex) {
  return url.rfind("https://", 0) == 0 && ota::isValidSha256Hex(sha256Hex);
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
    if (onConfigChanged_) onConfigChanged_();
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

bool WebServerApp::isAuthLockedOut(uint32_t& outRetryAfterSec) const {
  outRetryAfterSec = 0;
  if (!authLocked_) return false;
  const int32_t remMs = static_cast<int32_t>(authLockUntilMs_ - millis());
  if (remMs <= 0) return false;
  outRetryAfterSec = static_cast<uint32_t>((remMs + 999) / 1000);
  return true;
}

void WebServerApp::recordAuthFailure() {
  if (authFailCount_ < 255) ++authFailCount_;
  if (authFailCount_ < 5) return;
  uint32_t lockSec = 15UL;
  if (authFailCount_ >= 8) lockSec = 300UL;
  else if (authFailCount_ == 7) lockSec = 60UL;
  else if (authFailCount_ == 6) lockSec = 30UL;
  authLocked_ = true;
  authLockUntilMs_ = millis() + (lockSec * 1000UL);
  diag_.add(LogLevel::Warn, OTN_STR("Herhaalde mislukte loginpoging; tijdelijke blokkade (") +
                                std::to_string(lockSec) + "s)");
}

void WebServerApp::resetAuthFailures() {
  authFailCount_ = 0;
  authLocked_ = false;
  authLockUntilMs_ = 0;
}

bool WebServerApp::checkAuth() {
  if (authenticateRequest()) return true;
  sendAuthFailure();
  return false;
}

bool WebServerApp::authenticateRequest() {
  using security::HttpAuthResult;
  const auto& cfg = configStore_.config();
  if (cfg.adminPassword.empty()) return true;
  authResult_ = HttpAuthResult::Missing;
  uint32_t retrySec = 0;
  if (isAuthLockedOut(retrySec)) return false;

  authResult_ = authenticator_.check(server_.header("Authorization").c_str(),
                                     methodName(server_.method()), server_.uri().c_str(),
                                     cfg.adminUser, cfg.adminPassword);
  if (authResult_ == HttpAuthResult::BadCredentials) recordAuthFailure();
  if (authResult_ != HttpAuthResult::Ok) return false;
  adminSeen_ = true;
  resetAuthFailures();
  return true;
}

void WebServerApp::sendAuthFailure() {
  uint32_t retrySec = 0;
  if (isAuthLockedOut(retrySec)) {
    server_.sendHeader("Retry-After", std::to_string(retrySec).c_str());
    sendMessage(429, false, OTN_STR("Te veel mislukte inlogpogingen; probeer opnieuw over ") +
                                std::to_string(retrySec) + " s");
    return;
  }
  const bool stale = authResult_ == security::HttpAuthResult::Stale;
  server_.sendHeader("WWW-Authenticate", authenticator_.challenge(stale).c_str());
  sendMessage(401, false, "Inloggen vereist");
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
  server_.on("/api/setup/status", HTTP_GET, [this]() { handleGetSetupStatus(); });
  server_.on("/api/setup", HTTP_POST, [this]() { handlePostSetup(); });
  server_.on("/api/status", HTTP_GET, [this]() { handleGetStatus(); });
  server_.on("/api/config", HTTP_GET, [this]() { handleGetConfig(); });
  server_.on("/api/config", HTTP_POST, [this]() { handlePostConfig(); });
  server_.on("/api/config/export", HTTP_GET, [this]() { handleExportConfig(); });
  server_.on("/api/config/import", HTTP_POST, [this]() { handleImportConfig(); });
  server_.on("/api/wifi/scan", HTTP_GET, [this]() { handleWifiScan(); });
  server_.on("/api/sensor/read", HTTP_POST, [this]() { handleManualRead(); });
  server_.on("/api/test-send", HTTP_POST, [this]() { handleTestSend(); });
  server_.on("/api/test-send/status", HTTP_GET, [this]() { handleGetTestSendStatus(); });
  server_.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });
  server_.on("/api/factory-reset", HTTP_POST, [this]() { handleFactoryReset(); });
  server_.on("/api/ota/check", HTTP_GET, [this]() { handleOtaCheck(); });
  server_.on("/api/ota/install", HTTP_POST, [this]() { handleOtaInstall(); });
  server_.on(
      "/api/ota/upload", HTTP_POST,
      [this]() { handleOtaUploadResult(); },
      [this]() { handleOtaUploadChunk(); });

  server_.onNotFound([this]() {
    const String uri = server_.uri();
    if (uri == "/favicon.ico") {
      server_.sendHeader("Cache-Control", "max-age=86400");
      server_.send(204, "text/plain", "");
      return;
    }
    if (uri.startsWith("/api/")) {
      sendMessage(404, false, "Niet gevonden");
      return;
    }
    if (network_.isApActive()) {
      server_.sendHeader("Cache-Control", "no-store");
      server_.sendHeader("Location", std::string("http://" + network_.apIp() + "/").c_str(), true);
      server_.send(302, "text/plain", "");
    } else {
      sendMessage(404, false, "Niet gevonden");
    }
  });
}

void WebServerApp::handleIndex() {
  if (network_.isApActive()) {
    // Redirect DNS-hijacked captive-portal requests to the canonical AP IP BEFORE
    // prompting for a login so credentials are always cached for http://192.168.4.1/.
    const String host = extractHostWithoutPort(server_.header("Host"));
    const std::string apIpStr = network_.apIp();
    if (host.length() > 0 && !apIpStr.empty() && apIpStr != "-") {
      const String apIp = apIpStr.c_str();
      const String hostLocal = String(network_.hostname().c_str()) + ".local";
      const String apLocal = String(network_.apSsid().c_str()) + ".local";
      if (!host.equalsIgnoreCase(apIp) &&
          !host.equalsIgnoreCase(hostLocal) &&
          !host.equalsIgnoreCase(apLocal)) {
        server_.sendHeader("Cache-Control", "no-store");
        server_.sendHeader("Location", std::string("http://" + apIpStr + "/").c_str(), true);
        server_.send(302, "text/plain", "");
        return;
      }
    }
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

  bool wifiProvided = false;
  if (doc["wifi_ssid"].is<const char*>()) {
    const std::string newSsid = doc["wifi_ssid"].as<const char*>();
    if (!newSsid.empty()) {
      const bool ssidChanged = (newSsid != candidate.wifiSsid);
      candidate.wifiSsid = newSsid;
      wifiProvided = true;
      const std::string newWifiPwd = doc["wifi_password"].is<const char*>()
                                         ? std::string(doc["wifi_password"].as<const char*>())
                                         : std::string();
      if (!newWifiPwd.empty() || ssidChanged) {
        candidate.wifiPassword = newWifiPwd;
      }
    }
  }

  std::string err;
  configStore_.mutableConfig() = candidate;
  if (!configStore_.save(err)) {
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
  sendMessage(200, true,
              wifiProvided
                  ? "Opgeslagen! De sensor verbindt nu met je WiFi-netwerk. Log daarna in als admin."
                  : "Beheerwachtwoord opgeslagen! Log nu in met gebruikersnaam admin.");
  pendingConfigApply_ = true;
  applyConfigAtMs_ = millis() + 250;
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
  doc["device_name"] = cfg.deviceName;
  doc["device_id"] = cfg.deviceId;
  doc["chip_id"] = hal::getChipIdString();
  doc["mac"] = hal::getMacString();
  doc["hardware_type"] = hal::getHardwareType();
  doc["firmware_version"] = kFirmwareVersion;
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  doc["debug_mode"] = true;
#else
  doc["debug_mode"] = false;
#endif
  doc["partition"] = hal::getActivePartitionName();
  doc["ota_supported"] = hal::supportsOta();
  doc["hw_rollback"] = hal::supportsHardwareRollback();
  const uint64_t upSec64 = uptime::nowSeconds64();
  const uint32_t upSec32 = static_cast<uint32_t>(upSec64);
  doc["uptime_sec"] = upSec64;
  const uint32_t curFreeHeap = hal::getFreeHeap();
  const uint32_t curMaxAlloc = hal::getMaxAllocBlock();
  uint32_t minFreeHeap = curFreeHeap;
  uint32_t minMaxAlloc = curMaxAlloc;
  if (heapWatermarkProvider_) {
    heapWatermarkProvider_(minFreeHeap, minMaxAlloc);
  }
  doc["free_heap"] = curFreeHeap;
  doc["max_alloc"] = curMaxAlloc;
  doc["min_free_heap"] = minFreeHeap;
  doc["min_max_alloc"] = minMaxAlloc;
  doc["heap_frag"] = hal::getHeapFragmentation();
  doc["warn_plaintext_api_creds"] =
      (cfg.apiEnabled && !cfg.apiUseHttps && (!cfg.apiKey.empty() || !cfg.hmacSecret.empty()));
  doc["reset_reason"] = hal::getResetReason();
  doc["config_warning"] = configStore_.lastLoadWarning();
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  doc["reset_info"] = hal::getResetInfo();
  const hal::CrashBreadcrumb prevBc = hal::getPreviousCrashBreadcrumb();
  if (prevBc.valid) {
    doc["prev_stop"] = "#" + std::to_string(prevBc.bootCount) + " " + prevBc.stage +
                       " (heap=" + std::to_string(prevBc.freeHeap) +
                       " max=" + std::to_string(prevBc.maxBlock) + ")";
  } else {
    doc["prev_stop"] = "-";
  }
  std::string prevLog;
  if (hal::storageExists(defaults::kPrevDiagLogPath)) {
    hal::storageReadFile(defaults::kPrevDiagLogPath, prevLog);
    if (prevLog.size() > 1536) prevLog = prevLog.substr(prevLog.size() - 1536);
  }
  doc["prev_log"] = prevLog;
#endif
  doc["ntp_synced"] = network_.isTimeSynced();
  doc["ntp_status"] = network_.ntpStatusString();
  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
  doc["server_epoch"] = (nowEpoch >= defaults::kMinValidEpoch) ? nowEpoch : 0;
#if defined(OTN_TARGET_ESP32)
  doc["wifi_tx_power_supported"] = true;
#else
  doc["wifi_tx_power_supported"] = false;
#endif

  doc["wifi_connected"] = network_.isConnected();
  doc["ip_ok"] = network_.hasValidIp();
  doc["wifi_status"] = network_.statusText();
  doc["wifi_disconnects"] = network_.disconnectCount();
  doc["last_wifi_connect_epoch"] = network_.lastConnectEpoch();
  doc["last_wifi_connect_uptime"] = network_.lastConnectUptimeSec();
  doc["last_wifi_disconnect_epoch"] = network_.lastDisconnectEpoch();
  doc["last_wifi_disconnect_uptime"] = network_.lastDisconnectUptimeSec();
  doc["ip"] = network_.localIp();
  doc["rssi"] = network_.rssi();
  doc["ap_active"] = network_.isApActive();
  doc["ap_ssid"] = network_.apSsid();
  doc["ap_ip"] = network_.apIp();

  doc["has_reading"] = ts.hasValidReading;
  doc["raw_temp_c"] = ts.rawCurrentC;
  doc["temp_c"] = ts.currentC;
  doc["temp_min"] = ts.minC;
  doc["temp_max"] = ts.maxC;
  doc["temp_offset_c"] = cfg.tempOffsetC;
  doc["sensor_type"] = sensorTypeToString(tempService_.sensorType());
  doc["has_humidity"] = ts.hasHumidity;
  doc["raw_humidity_pct"] = ts.rawHumidityPct;
  doc["humidity_pct"] = ts.humidityPct;
  doc["humidity_min"] = ts.humidityMinPct;
  doc["humidity_max"] = ts.humidityMaxPct;
  doc["hum_offset_pct"] = cfg.humOffsetPct;
  doc["has_pressure"] = ts.hasPressure;
  doc["raw_pressure_hpa"] = ts.rawPressurePa / 100.0f;
  doc["pressure_hpa"] = ts.pressurePa / 100.0f;
  doc["pressure_min_hpa"] = ts.pressureMinPa / 100.0f;
  doc["pressure_max_hpa"] = ts.pressureMaxPa / 100.0f;
  doc["pres_offset_hpa"] = cfg.presOffsetHpa;
  doc["valid_reads"] = ts.validReadCount;
  doc["temp_errors"] = ts.errorCount;
  doc["sensor_ok"] = (ts.status == TempSensorStatus::Ok);
  doc["sensor_status"] = tempStatusToString(ts.status);
  doc["sensor_addr"] = tempService_.sensorAddressHex();
  doc["onewire_pin"] = tempService_.pin();
  doc["i2c_sda_pin"] = tempService_.sdaPin();
  doc["i2c_scl_pin"] = tempService_.sclPin();
  doc["last_read_epoch"] = ts.lastValidEpoch;
  doc["last_read_uptime"] = ts.lastValidUptimeSec;
  doc["reading_stale"] = isReadingStale(ts, upSec32, cfg.intervalSec);
  doc["reading_age_sec"] = (ts.hasValidReading && upSec32 >= ts.lastValidUptimeSec)
                               ? (upSec32 - ts.lastValidUptimeSec)
                               : 0UL;

  doc["last_send_epoch"] = tx.lastSuccessEpoch;
  doc["last_send_uptime"] = tx.lastSuccessUptimeSec;
  doc["last_fail_epoch"] = tx.lastFailureEpoch;
  doc["last_fail_uptime"] = tx.lastFailureUptimeSec;
  doc["last_http_status"] = tx.lastHttpStatus;
  doc["last_tls"] = tx.lastTlsUsed;
  doc["last_mfln"] = tx.lastMflnNegotiated;
  doc["api_reachability"] = apiReachabilityToString(tx.apiReachability);
  doc["last_error_kind"] = apiErrorKindToString(tx.lastErrorKind);
  doc["last_error_permanent"] = tx.lastErrorPermanent;
  doc["tls_status"] = !cfg.apiUseHttps ? "not_used"
                      : (!tx.tlsEverChecked ? "unknown"
                         : (tx.lastTlsOk ? "ok" : "error"));
  doc["last_tls_error"] = tx.lastTlsError;
  doc["tx_ok"] = tx.successCount;
  doc["tx_fail"] = tx.failureCount;
  doc["last_tx_error"] = tx.lastError;
  doc["retry_delay_sec"] = telemetry_.nextRetryDelayMs(cfg.intervalSec, 0) / 1000UL;

  if (runtimeInfoProvider_) {
    const RuntimeInfo rt = runtimeInfoProvider_();
    doc["next_measurement_sec"] = rt.nextMeasurementSec;
    doc["missed_measurements"] = rt.missedMeasurements;
    doc["tx_busy"] = rt.sending;
    doc["buffer_enabled"] = cfg.bufferEnabled;
    doc["buffer_count"] = rt.bufferCount;
    doc["buffer_capacity"] = rt.bufferCapacity;
    doc["buffer_dropped"] = rt.bufferDropped;
    doc["ota_pending_verify"] = rt.otaPendingVerify;
    doc["ota_rolled_back"] = rt.otaRolledBack;
  }

  doc["ota_update_available"] = ota.updateAvailable;
  doc["ota_latest_version"] = ota.latestVersion;
  doc["ota_channel"] = ota.channel.empty() ? cfg.otaChannel : ota.channel;
  doc["ota_can_install"] = (hal::supportsOta() && ota.updateAvailable &&
                            isValidOtaManifestEntry(ota.downloadUrl, ota.sha256Hex));
  doc["ota_message"] = ota.message;
  doc["ota_last_check_epoch"] = ota.lastCheckEpoch;

  const LogEntry* le = diag_.lastError();
  doc["last_log_error"] = le ? le->message : "";

  JsonArray logs = doc["logs"].to<JsonArray>();
  const size_t cnt = diag_.count();
  std::unique_ptr<LogEntry> entryPtr(new LogEntry());
  for (size_t i = 0; i < cnt; ++i) {
    if (diag_.get(i, *entryPtr)) {
      JsonObject o = logs.add<JsonObject>();
      o["up"] = entryPtr->uptimeSec;
      o["ep"] = entryPtr->epochSec;
      o["lvl"] = (entryPtr->level == LogLevel::Error) ? "ERR"
                 : (entryPtr->level == LogLevel::Warn ? "WRN" : "INF");
      o["msg"] = entryPtr->message;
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
    sendMessage(400, false, OTN_STR("Ongeldige configuratiegrootte (max 2048 bytes)"));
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
    sendMessage(403, false, OTN_STR("Stel eerst een admin-wachtwoord in onder Onderhoud voordat je de OTA manifest-URL wijzigt"));
    return;
  }

  configStore_.mutableConfig() = candidate;
  if (!configStore_.save(err)) {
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
  sendMessage(200, true, OTN_STR("Configuratie opgeslagen"));
  // Defer runtime/WiFi reconfiguration so the HTTP 200 response finishes flushing first.
  pendingConfigApply_ = true;
  applyConfigAtMs_ = millis() + 250;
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
    sendMessage(400, false, OTN_STR("Ongeldige bestandsgrootte (max 2048 bytes)"));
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

  configStore_.mutableConfig() = candidate;
  if (!configStore_.save(err)) {
    diag_.add(LogLevel::Error, std::string("Config import opslaan mislukt: ") + err);
    sendMessage(500, false, err);
    return;
  }

  diag_.add(LogLevel::Info, warn.empty()
                                ? "Configuratie geïmporteerd (geheimen behouden)"
                                : ("Configuratie geïmporteerd: " + warn));
  sendMessage(200, true,
              warn.empty()
                  ? "Configuratie geïmporteerd! Beveiligingsgegevens (wachtwoorden/sleutels) zijn behouden."
                  : ("Configuratie geïmporteerd (" + warn + "). Beveiligingsgegevens zijn behouden."));
  pendingConfigApply_ = true;
  applyConfigAtMs_ = millis() + 250;
}

void WebServerApp::handleWifiScan() {
  if (!checkAuth()) return;
  sendJson(200, network_.scanNetworksJson());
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
  onBeforeRestart_ = nullptr;  // Measurements do not survive a factory reset
  diag_.add(LogLevel::Warn, OTN_STR("Fabrieksinstellingen hersteld"));
  scheduleRestart();
  sendMessage(200, true, OTN_STR("Fabrieksinstellingen hersteld; herstart..."));
}

void WebServerApp::handleOtaCheck() {
  if (!requireConfiguredAndAuth()) return;
  const OtaUpdateInfo info = onOtaCheck_ ? onOtaCheck_() : OtaUpdateInfo{};

  JsonDocument doc;
  doc["current_version"] = kFirmwareVersion;
  doc["latest_version"] = info.latestVersion;
  doc["channel"] = info.channel;
  doc["update_available"] = info.updateAvailable;
  doc["can_install"] = (hal::supportsOta() && info.updateAvailable &&
                        isValidOtaManifestEntry(info.downloadUrl, info.sha256Hex));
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
    sendMessage(403, false, OTN_STR("Stel eerst een admin-wachtwoord in onder Onderhoud voordat je firmware installeert"));
    return;
  }
  if (!onOtaCheck_) {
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
  if (!isValidOtaManifestEntry(info.downloadUrl, info.sha256Hex)) {
    sendMessage(400, false, OTN_STR("Manifest bevat geen geldige HTTPS download-URL of SHA-256 voor dit hardwaretype"));
    return;
  }

  diag_.add(LogLevel::Info, OTN_STR("Start pull-OTA naar ") + info.latestVersion);
  hal::resetFreeContStack();
  std::string err;
  if (!hal::performPullOta(info.downloadUrl, info.sha256Hex, info.sizeBytes,
                           configStore_.config().timeoutSec, err)) {
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
    if (hal::getFreeContStack() > 0) {
      diag_.add(LogLevel::Warn, "Pull-OTA cs=" + std::to_string(hal::getFreeContStack()));
    }
#endif
    diag_.add(LogLevel::Error, std::string("Pull-OTA mislukt: ") + err);
    sendMessage(502, false, err);
    return;
  }

  diag_.add(LogLevel::Info, OTN_STR("Pull-OTA voltooid; herstart volgt"));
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
      otaError_ = OTN_STR("Stel eerst een admin-wachtwoord in onder Onderhoud voordat je firmware uploadt");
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
