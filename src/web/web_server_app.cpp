#include "web/web_server_app.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <cstring>

#if defined(OTN_TARGET_ESP8266)
#include <Updater.h>
#else
#include <Update.h>
#endif

#include "app_version.h"
#include "hal/hal_interfaces.h"
#include "web/web_assets.h"

namespace otn {

WebServerApp::WebServerApp(ConfigStore& configStore, NetworkManager& network,
                           TempService& tempService, TelemetryClient& telemetry, DiagLog& diag)
    : configStore_(configStore),
      network_(network),
      tempService_(tempService),
      telemetry_(telemetry),
      diag_(diag) {}

void WebServerApp::begin() {
#if defined(OTN_TARGET_ESP8266)
  server_.collectHeaders("Origin", "Referer", "Host");
#else
  static const char* kCollectedHeaders[] = {"Origin", "Referer", "Host"};
  server_.collectHeaders(kCollectedHeaders, 3);
#endif
  registerRoutes();
  server_.begin();
}

void WebServerApp::loop() {
  server_.handleClient();
  if (pendingReboot_ && static_cast<int32_t>(millis() - rebootAtMs_) >= 0) {
    hal::restartDevice();
  }
}

bool WebServerApp::checkAuth() {
  const auto& cfg = configStore_.config();
  if (cfg.adminPassword.empty()) return true;
  if (!server_.authenticate(cfg.adminUser.c_str(), cfg.adminPassword.c_str())) {
    server_.requestAuthentication(BASIC_AUTH, "OpenTempNode Admin");
    return false;
  }
  return true;
}

bool WebServerApp::checkSameOrigin() {
  // Basic CSRF mitigation for state-changing POST requests from browsers.
  if (!server_.hasHeader("Origin")) return true;
  String origin = server_.header("Origin");
  String host = server_.header("Host");
  if (host.length() == 0) return true;
  if (origin.startsWith("http://")) origin = origin.substring(7);
  else if (origin.startsWith("https://")) origin = origin.substring(8);
  return origin.equalsIgnoreCase(host);
}

void WebServerApp::sendJson(int code, const std::string& json) {
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("X-Frame-Options", "DENY");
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
  server_.on("/api/status", HTTP_GET, [this]() { handleGetStatus(); });
  server_.on("/api/config", HTTP_GET, [this]() { handleGetConfig(); });
  server_.on("/api/config", HTTP_POST, [this]() { handlePostConfig(); });
  server_.on("/api/wifi/scan", HTTP_GET, [this]() { handleWifiScan(); });
  server_.on("/api/sensor/read", HTTP_POST, [this]() { handleManualRead(); });
  server_.on("/api/test-send", HTTP_POST, [this]() { handleTestSend(); });
  server_.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });
  server_.on("/api/factory-reset", HTTP_POST, [this]() { handleFactoryReset(); });
  server_.on("/api/ota/check", HTTP_GET, [this]() { handleOtaCheck(); });
  server_.on(
      "/api/ota/upload", HTTP_POST,
      [this]() { handleOtaUploadResult(); },
      [this]() { handleOtaUploadChunk(); });

  // Captive portal catch-all redirect when AP is active.
  server_.onNotFound([this]() {
    if (network_.isApActive()) {
      server_.sendHeader("Location", std::string("http://" + network_.apIp() + "/").c_str(), true);
      server_.send(302, "text/plain", "");
    } else {
      sendMessage(404, false, "Niet gevonden");
    }
  });
}

void WebServerApp::handleIndex() {
  if (!checkAuth()) return;
  server_.sendHeader("Cache-Control", "no-store");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.send_P(200, "text/html; charset=utf-8", web::kIndexHtml);
}

void WebServerApp::handleGetStatus() {
  if (!checkAuth()) return;
  const auto& cfg = configStore_.config();
  const auto& ts = tempService_.stats();
  const auto& tx = telemetry_.status();

  JsonDocument doc;
  doc["device_name"] = cfg.deviceName;
  doc["device_id"] = cfg.deviceId;
  doc["chip_id"] = hal::getChipIdString();
  doc["mac"] = hal::getMacString();
  doc["hardware_type"] = hal::getHardwareType();
  doc["firmware_version"] = kFirmwareVersion;
  doc["partition"] = hal::getActivePartitionName();
  doc["hw_rollback"] = hal::supportsHardwareRollback();
  doc["uptime_sec"] = millis() / 1000UL;
  doc["free_heap"] = hal::getFreeHeap();
  doc["max_alloc"] = hal::getMaxAllocBlock();
  doc["heap_frag"] = hal::getHeapFragmentation();
  doc["reset_reason"] = hal::getResetReason();
  doc["ntp_synced"] = network_.isTimeSynced();

  doc["wifi_connected"] = network_.isConnected();
  doc["wifi_status"] = network_.statusText();
  doc["ip"] = network_.localIp();
  doc["rssi"] = network_.rssi();
  doc["ap_active"] = network_.isApActive();
  doc["ap_ssid"] = network_.apSsid();
  doc["ap_ip"] = network_.apIp();

  doc["has_reading"] = ts.hasValidReading;
  doc["temp_c"] = ts.currentC;
  doc["temp_min"] = ts.minC;
  doc["temp_max"] = ts.maxC;
  doc["sensor_type"] = sensorTypeToString(tempService_.sensorType());
  doc["has_humidity"] = ts.hasHumidity;
  doc["humidity_pct"] = ts.humidityPct;
  doc["humidity_min"] = ts.humidityMinPct;
  doc["humidity_max"] = ts.humidityMaxPct;
  doc["valid_reads"] = ts.validReadCount;
  doc["temp_errors"] = ts.errorCount;
  doc["sensor_ok"] = (ts.status == TempSensorStatus::Ok);
  doc["sensor_status"] = tempStatusToString(ts.status);
  doc["sensor_addr"] = tempService_.sensorAddressHex();
  doc["onewire_pin"] = tempService_.pin();
  doc["last_read_epoch"] = ts.lastValidEpoch;
  doc["last_read_uptime"] = ts.lastValidUptimeSec;

  doc["last_send_epoch"] = tx.lastSuccessEpoch;
  doc["last_send_uptime"] = tx.lastSuccessUptimeSec;
  doc["last_http_status"] = tx.lastHttpStatus;
  doc["last_tls"] = tx.lastTlsUsed;
  doc["last_mfln"] = tx.lastMflnNegotiated;
  doc["tx_ok"] = tx.successCount;
  doc["tx_fail"] = tx.failureCount;
  doc["last_tx_error"] = tx.lastError;

  const LogEntry* le = diag_.lastError();
  doc["last_log_error"] = le ? le->message : "";

  JsonArray logs = doc["logs"].to<JsonArray>();
  const size_t cnt = diag_.count();
  for (size_t i = 0; i < cnt; ++i) {
    LogEntry entry;
    if (diag_.get(i, entry)) {
      JsonObject o = logs.add<JsonObject>();
      o["up"] = entry.uptimeSec;
      o["lvl"] = (entry.level == LogLevel::Error) ? "ERR"
                 : (entry.level == LogLevel::Warn ? "WRN" : "INF");
      o["msg"] = entry.message;
    }
  }

  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

void WebServerApp::handleGetConfig() {
  if (!checkAuth()) return;
  std::string out;
  // Never expose secrets (WiFi password, API key, admin password) over GET.
  serializeConfigJson(configStore_.config(), out, false);
  sendJson(200, out);
}

void WebServerApp::handlePostConfig() {
  if (!checkAuth()) return;
  if (!checkSameOrigin()) {
    sendMessage(403, false, "Origin niet toegestaan");
    return;
  }

  const std::string body = server_.arg("plain").c_str();
  DeviceConfig candidate = configStore_.config();
  std::string err;
  if (!deserializeConfigJson(body, candidate, true, err)) {
    sendMessage(400, false, err);
    return;
  }

  configStore_.mutableConfig() = candidate;
  if (!configStore_.save(err)) {
    diag_.add(LogLevel::Error, std::string("Config opslaan mislukt: ") + err);
    sendMessage(500, false, err);
    return;
  }

  diag_.add(LogLevel::Info, "Configuratie bijgewerkt en opgeslagen");
  if (onConfigChanged_) onConfigChanged_();
  sendMessage(200, true, "Configuratie opgeslagen");
}

void WebServerApp::handleWifiScan() {
  if (!checkAuth()) return;
  sendJson(200, network_.scanNetworksJson());
}

void WebServerApp::handleManualRead() {
  if (!checkAuth() || !checkSameOrigin()) {
    sendMessage(403, false, "Niet toegestaan");
    return;
  }
  if (onManualRead_) onManualRead_();
  sendMessage(200, true, "Meting uitgevoerd");
}

void WebServerApp::handleTestSend() {
  if (!checkAuth() || !checkSameOrigin()) {
    sendMessage(403, false, "Niet toegestaan");
    return;
  }
  if (onTestSend_) onTestSend_();
  const auto& tx = telemetry_.status();
  if (tx.lastAttemptOk) {
    sendMessage(200, true, "Verzending geslaagd (HTTP " + std::to_string(tx.lastHttpStatus) + ")");
  } else {
    sendMessage(502, false, tx.lastError.empty() ? "Verzending mislukt" : tx.lastError);
  }
}

void WebServerApp::handleReboot() {
  if (!checkAuth() || !checkSameOrigin()) {
    sendMessage(403, false, "Niet toegestaan");
    return;
  }
  diag_.add(LogLevel::Info, "Handmatige herstart aangevraagd");
  pendingReboot_ = true;
  rebootAtMs_ = millis() + 800;
  sendMessage(200, true, "Apparaat wordt herstart...");
}

void WebServerApp::handleFactoryReset() {
  if (!checkAuth() || !checkSameOrigin()) {
    sendMessage(403, false, "Niet toegestaan");
    return;
  }
  std::string err;
  configStore_.factoryReset(hal::getChipIdString(), err);
  diag_.add(LogLevel::Warn, "Fabrieksinstellingen hersteld");
  pendingReboot_ = true;
  rebootAtMs_ = millis() + 800;
  sendMessage(200, true, "Fabrieksinstellingen hersteld; herstart...");
}

void WebServerApp::handleOtaCheck() {
  if (!checkAuth()) return;
  const auto& cfg = configStore_.config();
  JsonDocument doc;
  doc["current_version"] = kFirmwareVersion;

  if (cfg.otaManifestUrl.empty()) {
    doc["latest_version"] = "";
    doc["message"] = "Geen OTA manifest URL ingesteld";
    std::string out;
    serializeJson(doc, out);
    sendJson(200, out);
    return;
  }

  HttpResponse res = hal::httpGet(true, cfg.otaManifestUrl, cfg.timeoutSec);
  if (!res.ok) {
    sendMessage(502, false, res.error.empty() ? "Manifest ophalen mislukt" : res.error);
    return;
  }

  JsonDocument manifest;
  if (deserializeJson(manifest, res.body)) {
    sendMessage(502, false, "Ongeldige manifest JSON");
    return;
  }

  const char* latest = manifest["version"] | "";
  doc["latest_version"] = latest;
  doc["update_available"] = (std::strlen(latest) > 0 && std::strcmp(latest, kFirmwareVersion) != 0);
  doc["message"] = doc["update_available"].as<bool>() ? "Nieuwe versie beschikbaar" : "Up-to-date";
  std::string out;
  serializeJson(doc, out);
  sendJson(200, out);
}

void WebServerApp::handleOtaUploadChunk() {
  if (!checkAuth() || !checkSameOrigin()) {
    otaError_ = "Niet toegestaan";
    return;
  }
  HTTPUpload& upload = server_.upload();

  if (upload.status == UPLOAD_FILE_START) {
    otaOk_ = false;
    otaError_.clear();
    diag_.add(LogLevel::Info, std::string("OTA upload gestart: ") + upload.filename.c_str());
#if defined(OTN_TARGET_ESP8266)
    uint32_t maxSketchSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
    if (!Update.begin(maxSketchSpace, U_FLASH)) {
      otaError_ = Update.getErrorString().c_str();
    }
#else
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
      otaError_ = Update.errorString();
    }
#endif
  } else if (upload.status == UPLOAD_FILE_WRITE && otaError_.empty()) {
    hal::feedWatchdog();
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
#if defined(OTN_TARGET_ESP8266)
      otaError_ = Update.getErrorString().c_str();
#else
      otaError_ = Update.errorString();
#endif
    }
  } else if (upload.status == UPLOAD_FILE_END && otaError_.empty()) {
    if (Update.end(true)) {
      otaOk_ = true;
      diag_.add(LogLevel::Info, "OTA upload voltooid; herstart volgt");
    } else {
#if defined(OTN_TARGET_ESP8266)
      otaError_ = Update.getErrorString().c_str();
#else
      otaError_ = Update.errorString();
#endif
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
#if defined(OTN_TARGET_ESP8266)
    Update.end(false);
#else
    Update.abort();
#endif
    otaError_ = "OTA upload afgebroken";
  }
}

void WebServerApp::handleOtaUploadResult() {
  if (!checkAuth()) return;
  if (otaOk_) {
    pendingReboot_ = true;
    rebootAtMs_ = millis() + 800;
    sendMessage(200, true, "Firmware bijgewerkt; herstart...");
  } else {
    diag_.add(LogLevel::Error, std::string("OTA fout: ") + otaError_);
    sendMessage(500, false, otaError_.empty() ? "OTA mislukt" : otaError_);
  }
}

}  // namespace otn
