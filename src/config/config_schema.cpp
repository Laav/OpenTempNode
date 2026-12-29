#include "config/config_schema.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>
#include <cmath>

#include "app_version.h"
#include "flash_string.h"
#include "network/wifi_util.h"

namespace otn {

namespace {

std::string trimCopy(const std::string& in) {
  size_t start = 0;
  while (start < in.size() && std::isspace(static_cast<unsigned char>(in[start]))) ++start;
  size_t end = in.size();
  while (end > start && std::isspace(static_cast<unsigned char>(in[end - 1]))) --end;
  return in.substr(start, end - start);
}

std::string clampLen(const std::string& s, size_t maxLen) {
  return s.size() > maxLen ? s.substr(0, maxLen) : s;
}

float roundTenth(float v) {
  return std::round(v * 10.0f) / 10.0f;
}

float clampOffset(float v, float minV, float maxV) {
  if (std::isnan(v) || std::isinf(v)) return 0.0f;
  return roundTenth(std::max(minV, std::min(v, maxV)));
}

bool isValidOffset(float v, float minV, float maxV) {
  return !std::isnan(v) && !std::isinf(v) && v >= minV && v <= maxV;
}

// 1-Wire address as shown by the sensor service
bool isValidRomId(const std::string& id) {
  if (id.size() != 16) return false;
  for (const char c : id) {
    if (!std::isdigit(static_cast<unsigned char>(c)) && (c < 'A' || c > 'F')) return false;
  }
  return true;
}

}  // namespace

bool areValidLimits(float minC, float maxC) {
  return isValidOffset(minC, defaults::kMinLimitC, defaults::kMaxLimitC) &&
         isValidOffset(maxC, defaults::kMinLimitC, defaults::kMaxLimitC) &&
         maxC - minC >= defaults::kMinLimitSpanC;
}

bool isLedPinFree(const DeviceConfig& cfg) {
  if (cfg.sensorType == "bmp280") return cfg.ledPin != cfg.i2cSdaPin && cfg.ledPin != cfg.i2cSclPin;
  return cfg.ledPin != cfg.oneWirePin;
}

void initDefaultConfig(DeviceConfig& cfg, const std::string& chipId) {
  cfg = DeviceConfig{};
  cfg.schemaVersion = kConfigSchemaVersion;
  cfg.configVersion = defaults::kConfigExportVersion;
  cfg.deviceId = chipId;
  cfg.deviceName = std::string(defaults::kDefaultDeviceNamePrefix) + "-" + chipId;
  cfg.sensorType = "ds18b20";
  cfg.oneWirePin = defaults::kDefaultOneWirePin;
  cfg.i2cSdaPin = defaults::kDefaultSdaPin;
  cfg.i2cSclPin = defaults::kDefaultSclPin;
  cfg.tempOffsetC = 0.0f;
  cfg.humOffsetPct = 0.0f;
  cfg.presOffsetHpa = 0.0f;
  cfg.wifiSsid = "";
  cfg.wifiPassword = "";
  cfg.wifi2Enabled = false;
  cfg.wifi2Ssid = "";
  cfg.wifi2Password = "";
  cfg.wifiTxPower = defaults::kDefaultWifiTxPowerDbm;
  cfg.apiEnabled = false;
  cfg.apiUseHttps = true;
  cfg.apiHost = "";
  cfg.apiPath = defaults::kDefaultApiPath;
  cfg.apiPort = defaults::kDefaultHttpsPort;
  cfg.apiKey = "";
  cfg.hmacSecret = "";
  cfg.authMode = "bearer";
  cfg.apiUseHmac = false;
  cfg.intervalSec = defaults::kDefaultIntervalSec;
  cfg.timeoutSec = defaults::kDefaultTimeoutSec;
  cfg.bufferEnabled = false;
  cfg.adminUser = "admin";
  cfg.adminPassword = "";
  cfg.otaManifestUrl = defaults::kDefaultOtaManifestUrl;
  cfg.otaCheckEnabled = defaults::kDefaultOtaCheckEnabled;
  cfg.otaCheckDays = defaults::kDefaultOtaCheckDays;
  cfg.otaChannel = defaults::kDefaultOtaChannel;
  cfg.otaReportHeader = defaults::kDefaultOtaReportHeader;
  cfg.ntpServer1 = defaults::kDefaultNtp1;
  cfg.ntpServer2 = defaults::kDefaultNtp2;
  cfg.dnsExternal = false;
  cfg.dnsServer1 = defaults::kDefaultDns1;
  cfg.dnsServer2 = defaults::kDefaultDns2;
  cfg.mdnsEnabled = defaults::kDefaultMdnsEnabled;
  cfg.readingApiEnabled = false;
  cfg.limitsEnabled = false;
  cfg.limitMinC = defaults::kDefaultLimitMinC;
  cfg.limitMaxC = defaults::kDefaultLimitMaxC;
  cfg.healthEnabled = false;
  cfg.portalUpdatesEnabled = false;
  cfg.portalConfigEnabled = false;
  cfg.sensor2Id = "";
  cfg.ledEnabled = false;
  cfg.ledPin = defaults::kDefaultLedPin;
}

PinProfile currentPinProfile() {
#if defined(OTN_TARGET_ESP32S3)
  return PinProfile::Esp32S3;
#elif defined(OTN_TARGET_ESP32)
  return PinProfile::Esp32;
#else
  return PinProfile::Esp8266;
#endif
}

bool isValidGpioPin(uint8_t pin, PinProfile profile, bool forI2c) {
  switch (profile) {
    case PinProfile::Esp8266:
      // Reject SPI flash (6-11) and UART0 TX/RX (1, 3).
      // GPIO16 (D0) works for 1-Wire/DHT22 bit-banging, but is excluded for I2C (no open-drain).
      if (pin == 16) return !forI2c;
      return pin == 0 || pin == 2 || pin == 4 || pin == 5 ||
             pin == 12 || pin == 13 || pin == 14 || pin == 15;
    case PinProfile::Esp32:
      // Reject SPI flash (6-11), UART0 (1, 3), and input-only GPIOs (34-39).
      // GPIO2 is commonly used for 1-Wire/DHT22 (avoid for I2C due to strapping/onboard LED).
      if (pin == 2) return !forI2c;
      return pin == 4 || pin == 5 || (pin >= 12 && pin <= 19) ||
             pin == 21 || pin == 22 || pin == 23 ||
             pin == 25 || pin == 26 || pin == 27 ||
             pin == 32 || pin == 33;
    case PinProfile::Esp32S3:
      // Reject native USB D-/D+ (19, 20), flash/octal PSRAM (26-37), and UART0 (43, 44).
      return (pin >= 1 && pin <= 18) || pin == 21 ||
             (pin >= 38 && pin <= 42) || (pin >= 45 && pin <= 48);
  }
  return false;
}

bool isValidHost(const std::string& host) {
  if (host.empty() || host.size() > 128) return false;
  for (char c : host) {
    const unsigned char uc = static_cast<unsigned char>(c);
    const bool allowed = std::isalnum(uc) || c == '.' || c == '-' || c == ':' || c == '[' || c == ']';
    if (!allowed) return false;
  }
  return host.find("://") == std::string::npos;
}

bool isValidWifiTxPower(uint8_t dbm) {
  return dbm == 0 || dbm == 8 || dbm == 11 || dbm == 13 || dbm == 15 || dbm == 17 || dbm == 19;
}

void sanitizeConfig(DeviceConfig& cfg) {
  cfg.schemaVersion = kConfigSchemaVersion;
  cfg.configVersion = defaults::kConfigExportVersion;
  cfg.deviceName = clampLen(trimCopy(cfg.deviceName), 64);
  cfg.deviceId = clampLen(trimCopy(cfg.deviceId), 48);
  std::string st = trimCopy(cfg.sensorType);
  std::transform(st.begin(), st.end(), st.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (st == "dht22" || st == "bmp280") {
    cfg.sensorType = st;
  } else {
    cfg.sensorType = "ds18b20";
  }

  cfg.tempOffsetC = clampOffset(cfg.tempOffsetC, defaults::kMinTempOffsetC, defaults::kMaxTempOffsetC);
  cfg.humOffsetPct = clampOffset(cfg.humOffsetPct, defaults::kMinHumOffsetPct, defaults::kMaxHumOffsetPct);
  cfg.presOffsetHpa = clampOffset(cfg.presOffsetHpa, defaults::kMinPresOffsetHpa, defaults::kMaxPresOffsetHpa);

  std::string ch = trimCopy(cfg.otaChannel);
  std::transform(ch.begin(), ch.end(), ch.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  cfg.otaChannel = (ch == "beta") ? "beta" : "stable";

  if (cfg.otaCheckDays < defaults::kMinOtaCheckDays) {
    cfg.otaCheckDays = defaults::kMinOtaCheckDays;
  } else if (cfg.otaCheckDays > defaults::kMaxOtaCheckDays) {
    cfg.otaCheckDays = defaults::kMaxOtaCheckDays;
  }
  if (!isValidGpioPin(cfg.oneWirePin, currentPinProfile(), false)) cfg.oneWirePin = defaults::kDefaultOneWirePin;
  if (!isValidGpioPin(cfg.i2cSdaPin, currentPinProfile(), true)) cfg.i2cSdaPin = defaults::kDefaultSdaPin;
  if (!isValidGpioPin(cfg.i2cSclPin, currentPinProfile(), true)) cfg.i2cSclPin = defaults::kDefaultSclPin;
  if (cfg.i2cSdaPin == cfg.i2cSclPin) {
    cfg.i2cSdaPin = defaults::kDefaultSdaPin;
    cfg.i2cSclPin = defaults::kDefaultSclPin;
  }

  if (!isValidRomId(cfg.sensor2Id)) cfg.sensor2Id.clear();
  if (!isValidGpioPin(cfg.ledPin)) cfg.ledPin = defaults::kDefaultLedPin;
  if (!isLedPinFree(cfg)) cfg.ledEnabled = false;

  cfg.wifiSsid = clampLen(cfg.wifiSsid, 32);
  cfg.wifiPassword = clampLen(cfg.wifiPassword, 64);
  cfg.wifi2Ssid = clampLen(cfg.wifi2Ssid, 32);
  cfg.wifi2Password = clampLen(cfg.wifi2Password, 64);
  if (cfg.wifi2Ssid.empty()) cfg.wifi2Enabled = false;
  if (!isValidWifiTxPower(cfg.wifiTxPower)) cfg.wifiTxPower = defaults::kDefaultWifiTxPowerDbm;
  cfg.apPassword = clampLen(cfg.apPassword, 64);
  cfg.apiHost = clampLen(trimCopy(cfg.apiHost), 128);
  cfg.apiPath = clampLen(trimCopy(cfg.apiPath), 128);
  cfg.apiKey = clampLen(trimCopy(cfg.apiKey), 128);
  cfg.hmacSecret = clampLen(trimCopy(cfg.hmacSecret), 128);
  std::string am = trimCopy(cfg.authMode);
  std::transform(am.begin(), am.end(), am.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  cfg.authMode = (am == "hmac_only") ? "hmac_only" : "bearer";
  cfg.adminUser = clampLen(trimCopy(cfg.adminUser), 32);
  cfg.adminPassword = clampLen(cfg.adminPassword, 64);
  cfg.otaManifestUrl = clampLen(trimCopy(cfg.otaManifestUrl), 192);
  cfg.ntpServer1 = clampLen(trimCopy(cfg.ntpServer1), 64);
  cfg.ntpServer2 = clampLen(trimCopy(cfg.ntpServer2), 64);

  if (cfg.apiPath.empty()) {
    cfg.apiPath = defaults::kDefaultApiPath;
  } else if (cfg.apiPath[0] != '/') {
    cfg.apiPath.insert(cfg.apiPath.begin(), '/');
  }

  if (cfg.apiPort == 0) {
    cfg.apiPort = cfg.apiUseHttps ? defaults::kDefaultHttpsPort : defaults::kDefaultHttpPort;
  }

  cfg.intervalSec = std::max(defaults::kMinIntervalSec,
                             std::min(cfg.intervalSec, defaults::kMaxIntervalSec));
  cfg.timeoutSec = std::max(defaults::kMinTimeoutSec,
                            std::min(cfg.timeoutSec, defaults::kMaxTimeoutSec));

  if (cfg.adminUser.empty()) cfg.adminUser = "admin";
  if (cfg.ntpServer1.empty() || cfg.ntpServer1 == "pool.ntp.org") {
    cfg.ntpServer1 = defaults::kDefaultNtp1;
  }
  if (cfg.ntpServer2.empty()) cfg.ntpServer2 = defaults::kDefaultNtp2;
  if (parseIpv4(cfg.dnsServer1) == 0) cfg.dnsServer1 = defaults::kDefaultDns1;
  if (parseIpv4(cfg.dnsServer2) == 0) cfg.dnsServer2.clear();

  if (!cfg.apiHost.empty() && !isValidHost(cfg.apiHost)) {
    cfg.apiHost.clear();
  }
  if (cfg.apiHost.empty()) {
    cfg.apiEnabled = false;
  }
}

bool serializeConfigJson(const DeviceConfig& cfg, std::string& outJson, bool includeSecrets) {
  // ArduinoJson v7 unified JsonDocument (single instance, no manual sizing).
  JsonDocument doc;

  doc["schema_version"] = cfg.schemaVersion;
  doc["config_version"] = cfg.configVersion;
  doc["device_name"] = cfg.deviceName;
  doc["device_id"] = cfg.deviceId;
  doc["sensor_type"] = cfg.sensorType;
  doc["onewire_pin"] = cfg.oneWirePin;
  doc["i2c_sda_pin"] = cfg.i2cSdaPin;
  doc["i2c_scl_pin"] = cfg.i2cSclPin;
  doc["temp_offset_c"] = roundTenth(cfg.tempOffsetC);
  doc["hum_offset_pct"] = roundTenth(cfg.humOffsetPct);
  doc["pres_offset_hpa"] = roundTenth(cfg.presOffsetHpa);

  doc["wifi_ssid"] = cfg.wifiSsid;
  doc["wifi_password_set"] = !cfg.wifiPassword.empty();
  doc["wifi2_enabled"] = cfg.wifi2Enabled;
  doc["wifi2_ssid"] = cfg.wifi2Ssid;
  doc["wifi2_password_set"] = !cfg.wifi2Password.empty();
  doc["wifi_tx_power"] = cfg.wifiTxPower;
  if (includeSecrets) {
    doc["wifi_password"] = cfg.wifiPassword;
    doc["wifi2_password"] = cfg.wifi2Password;
    if (!cfg.apPassword.empty()) {
      doc["ap_password"] = cfg.apPassword;
    }
  }

  doc["api_enabled"] = cfg.apiEnabled;
  doc["api_https"] = cfg.apiUseHttps;
  doc["api_host"] = cfg.apiHost;
  doc["api_path"] = cfg.apiPath;
  doc["api_port"] = cfg.apiPort;
  doc["api_key_set"] = !cfg.apiKey.empty();
  if (includeSecrets) {
    doc["api_key"] = cfg.apiKey;
  }
  doc["hmac_secret_set"] = !cfg.hmacSecret.empty();
  if (includeSecrets) {
    doc["hmac_secret"] = cfg.hmacSecret;
  }
  doc["auth_mode"] = cfg.authMode;
  doc["api_hmac"] = cfg.apiUseHmac;
  doc["interval_sec"] = cfg.intervalSec;
  doc["timeout_sec"] = cfg.timeoutSec;
  doc["buffer_enabled"] = cfg.bufferEnabled;

  doc["admin_user"] = cfg.adminUser;
  doc["admin_password_set"] = !cfg.adminPassword.empty();
  if (includeSecrets) {
    doc["admin_password"] = cfg.adminPassword;
  }

  doc["ota_manifest_url"] = cfg.otaManifestUrl;
  doc["ota_check_enabled"] = cfg.otaCheckEnabled;
  doc["ota_check_days"] = cfg.otaCheckDays;
  doc["ota_channel"] = cfg.otaChannel;
  doc["ota_report_header"] = cfg.otaReportHeader;
  doc["ntp_server_1"] = cfg.ntpServer1;
  doc["ntp_server_2"] = cfg.ntpServer2;
  doc["dns_external"] = cfg.dnsExternal;
  doc["dns_server_1"] = cfg.dnsServer1;
  doc["dns_server_2"] = cfg.dnsServer2;
  doc["mdns_enabled"] = cfg.mdnsEnabled;
  doc["reading_api_enabled"] = cfg.readingApiEnabled;
  doc["limits_enabled"] = cfg.limitsEnabled;
  doc["limit_min_c"] = roundTenth(cfg.limitMinC);
  doc["limit_max_c"] = roundTenth(cfg.limitMaxC);
  doc["health_enabled"] = cfg.healthEnabled;
  doc["portal_updates_enabled"] = cfg.portalUpdatesEnabled;
  doc["portal_config_enabled"] = cfg.portalConfigEnabled;
  doc["sensor2_id"] = cfg.sensor2Id;
  doc["led_enabled"] = cfg.ledEnabled;
  doc["led_pin"] = cfg.ledPin;

  outJson.clear();
  return serializeJson(doc, outJson) > 0;
}

bool serializeConfigExportJson(const DeviceConfig& cfg, std::string& outJson) {
  // Explicitly whitelist safe non-secret user settings only.
  JsonDocument doc;
  doc["config_version"] = defaults::kConfigExportVersion;
  doc["schema_version"] = cfg.schemaVersion;
  doc["device_name"] = cfg.deviceName;
  doc["device_id"] = cfg.deviceId;
  doc["sensor_type"] = cfg.sensorType;
  doc["onewire_pin"] = cfg.oneWirePin;
  doc["i2c_sda_pin"] = cfg.i2cSdaPin;
  doc["i2c_scl_pin"] = cfg.i2cSclPin;
  doc["temp_offset_c"] = roundTenth(cfg.tempOffsetC);
  doc["hum_offset_pct"] = roundTenth(cfg.humOffsetPct);
  doc["pres_offset_hpa"] = roundTenth(cfg.presOffsetHpa);
  doc["wifi_ssid"] = cfg.wifiSsid;
  doc["wifi2_enabled"] = cfg.wifi2Enabled;
  doc["wifi2_ssid"] = cfg.wifi2Ssid;
  doc["wifi_tx_power"] = cfg.wifiTxPower;
  doc["api_enabled"] = cfg.apiEnabled;
  doc["api_https"] = cfg.apiUseHttps;
  doc["api_host"] = cfg.apiHost;
  doc["api_path"] = cfg.apiPath;
  doc["api_port"] = cfg.apiPort;
  doc["auth_mode"] = cfg.authMode;
  doc["api_hmac"] = cfg.apiUseHmac;
  doc["interval_sec"] = cfg.intervalSec;
  doc["timeout_sec"] = cfg.timeoutSec;
  doc["buffer_enabled"] = cfg.bufferEnabled;
  doc["admin_user"] = cfg.adminUser;
  doc["ota_manifest_url"] = cfg.otaManifestUrl;
  doc["ota_check_enabled"] = cfg.otaCheckEnabled;
  doc["ota_check_days"] = cfg.otaCheckDays;
  doc["ota_channel"] = cfg.otaChannel;
  doc["ota_report_header"] = cfg.otaReportHeader;
  doc["ntp_server_1"] = cfg.ntpServer1;
  doc["ntp_server_2"] = cfg.ntpServer2;
  doc["dns_external"] = cfg.dnsExternal;
  doc["dns_server_1"] = cfg.dnsServer1;
  doc["dns_server_2"] = cfg.dnsServer2;
  doc["mdns_enabled"] = cfg.mdnsEnabled;
  doc["reading_api_enabled"] = cfg.readingApiEnabled;
  doc["limits_enabled"] = cfg.limitsEnabled;
  doc["limit_min_c"] = roundTenth(cfg.limitMinC);
  doc["limit_max_c"] = roundTenth(cfg.limitMaxC);
  doc["health_enabled"] = cfg.healthEnabled;
  doc["portal_updates_enabled"] = cfg.portalUpdatesEnabled;
  doc["portal_config_enabled"] = cfg.portalConfigEnabled;
  doc["sensor2_id"] = cfg.sensor2Id;
  doc["led_enabled"] = cfg.ledEnabled;
  doc["led_pin"] = cfg.ledPin;
  outJson.clear();
  return serializeJsonPretty(doc, outJson) > 0;
}

bool deserializeConfigImportJson(const std::string& json, DeviceConfig& cfg,
                                 std::string& outError, std::string* outWarning) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, json);
  if (err) {
    outError = std::string("Ongeldig JSON-bestand: ") + err.c_str();
    return false;
  }
  if (!doc.is<JsonObject>()) {
    OTN_ASSIGN(outError, "Importbestand moet een JSON-object zijn");
    return false;
  }

  // Validate explicit config_version (reject incompatible future versions).
  if (!doc["config_version"].isNull()) {
    if (!doc["config_version"].is<int>()) {
      OTN_ASSIGN(outError, "Ongeldig type voor config_version (getal verwacht)");
      return false;
    }
    const int cv = doc["config_version"].as<int>();
    if (cv < 1) {
      OTN_ASSIGN(outError, "Ongeldige config_version");
      return false;
    }
    if (cv > static_cast<int>(defaults::kConfigExportVersion)) {
      OTN_ASSIGN(outError, "Niet-ondersteunde toekomstige config_version (werk eerst de firmware bij)");
      return false;
    }
  } else if (!doc["schema_version"].isNull()) {
    if (!doc["schema_version"].is<int>() || doc["schema_version"].as<int>() > kConfigSchemaVersion) {
      OTN_ASSIGN(outError, "Niet-ondersteunde schema_version in importbestand");
      return false;
    }
    if (outWarning) OTN_ASSIGN(*outWarning, "Geen config_version gevonden; legacy formaat gemigreerd naar versie 1");
  }

  // Strict type checks for present known non-secret fields.
  auto requireBool = [&](const char* k) -> bool {
    if (!doc[k].isNull() && !doc[k].is<bool>()) {
      outError = OTN_STR("Ongeldig datatype (boolean verwacht) voor ") + k;
      return false;
    }
    return true;
  };
  auto requireStr = [&](const char* k) -> bool {
    if (!doc[k].isNull() && !doc[k].is<const char*>()) {
      outError = OTN_STR("Ongeldig datatype (tekst verwacht) voor ") + k;
      return false;
    }
    return true;
  };
  auto requireNum = [&](const char* k) -> bool {
    if (!doc[k].isNull() && !doc[k].is<float>() && !doc[k].is<int>() && !doc[k].is<uint32_t>()) {
      outError = OTN_STR("Ongeldig datatype (getal verwacht) voor ") + k;
      return false;
    }
    return true;
  };
  auto requireInt = [&](const char* k) -> bool {
    if (doc[k].isNull()) return true;
    if (!doc[k].is<long>() && !doc[k].is<uint32_t>() && !doc[k].is<int>()) {
      outError = OTN_STR("Ongeldig datatype (geheel getal verwacht) voor ") + k;
      return false;
    }
    return true;
  };

  if (!requireStr("device_name") || !requireStr("device_id") || !requireStr("sensor_type") ||
      !requireStr("wifi_ssid") || !requireStr("api_host") || !requireStr("api_path") ||
      !requireStr("auth_mode") || !requireStr("admin_user") || !requireStr("ota_manifest_url") ||
      !requireStr("ota_channel") || !requireStr("ntp_server_1") || !requireStr("ntp_server_2") ||
      !requireStr("dns_server_1") || !requireStr("dns_server_2") || !requireBool("dns_external") ||
      !requireBool("mdns_enabled") || !requireBool("reading_api_enabled") ||
      !requireBool("health_enabled") || !requireBool("portal_updates_enabled") ||
      !requireBool("portal_config_enabled") || !requireBool("led_enabled") ||
      !requireInt("led_pin") || !requireStr("sensor2_id") ||
      !requireBool("wifi2_enabled") || !requireStr("wifi2_ssid") ||
      !requireBool("limits_enabled") || !requireNum("limit_min_c") || !requireNum("limit_max_c") ||
      !requireBool("api_enabled") || !requireBool("api_https") || !requireBool("api_hmac") ||
      !requireBool("buffer_enabled") ||
      !requireBool("ota_check_enabled") || !requireBool("ota_report_header") ||
      !requireInt("onewire_pin") || !requireInt("i2c_sda_pin") || !requireInt("i2c_scl_pin") ||
      !requireInt("api_port") || !requireInt("interval_sec") || !requireInt("timeout_sec") ||
      !requireInt("ota_check_days") || !requireNum("temp_offset_c") ||
      !requireNum("hum_offset_pct") || !requireNum("pres_offset_hpa") ||
      !requireInt("wifi_tx_power")) {
    return false;
  }

  // Copy into a temporary JSON object with ALL secret/clear fields stripped so
  // existing passwords, API keys, HMAC secrets, and AP password can NEVER be overwritten by import.
  doc.remove("wifi_password");
  doc.remove("wifi2_password");
  doc.remove("ap_password");
  doc.remove("api_key");
  doc.remove("hmac_secret");
  doc.remove("admin_password");
  doc.remove("clear_wifi_password");
  doc.remove("clear_wifi2_password");
  doc.remove("clear_api_key");
  doc.remove("clear_hmac_secret");
  doc.remove("clear_admin_password");

  // Validate against a working copy so failed imports never partially mutate cfg.
  DeviceConfig next = cfg;
  const std::string savedWifiPwd = cfg.wifiPassword;
  const std::string savedSsid = cfg.wifiSsid;
  std::string stripped;
  serializeJson(doc, stripped);
  if (!deserializeConfigJson(stripped, next, true, outError, true, outWarning)) {
    return false;
  }
  if (next.wifiSsid == savedSsid) {
    next.wifiPassword = savedWifiPwd;
  }
  cfg = next;
  return true;
}

bool deserializeConfigJson(const std::string& json, DeviceConfig& cfg,
                           bool preserveExistingSecrets, std::string& outError,
                           bool strictValidation, std::string* outWarning) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, json);
  if (err) {
    outError = std::string("Ongeldige JSON: ") + err.c_str();
    return false;
  }
  if (!doc.is<JsonObject>()) {
    OTN_ASSIGN(outError, "Configuratie moet een JSON-object zijn");
    return false;
  }

  // Work on a copy so a validation error never leaves cfg partially updated.
  DeviceConfig next = cfg;

  auto appendWarn = [&](const char* msg) {
    if (!outWarning) return;
    if (!outWarning->empty()) *outWarning += "; ";
    *outWarning += msg;
  };

  if (doc["api_host"].is<const char*>()) {
    std::string candidateHost = trimCopy(doc["api_host"].as<const char*>());
    if (!candidateHost.empty() && !isValidHost(candidateHost)) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldig serveradres (gebruik domeinnaam of IP zonder http://)");
        return false;
      }
      appendWarn("ongeldig api_host gewist");
      candidateHost.clear();
    }
    next.apiHost = candidateHost;
  }

  if (doc["ota_manifest_url"].is<const char*>()) {
    std::string url = trimCopy(doc["ota_manifest_url"].as<const char*>());
    if (!url.empty() && url.rfind("https://", 0) != 0) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "OTA manifest URL moet beginnen met https://");
        return false;
      }
      appendWarn("ongeldige ota_manifest_url gewist");
      url.clear();
    }
    next.otaManifestUrl = url;
  }

  if (doc["schema_version"].is<uint16_t>()) next.schemaVersion = doc["schema_version"].as<uint16_t>();
  if (doc["device_name"].is<const char*>()) next.deviceName = doc["device_name"].as<const char*>();
  if (doc["device_id"].is<const char*>()) next.deviceId = doc["device_id"].as<const char*>();
  if (doc["sensor_type"].is<const char*>()) next.sensorType = doc["sensor_type"].as<const char*>();
  if (doc["onewire_pin"].is<int>()) {
    const int p = doc["onewire_pin"].as<int>();
    if (p < 0 || p > 255 || !isValidGpioPin(static_cast<uint8_t>(p), currentPinProfile(), false)) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldige sensor GPIO-pin voor dit hardwaretype");
        return false;
      }
      appendWarn("ongeldige onewire_pin teruggezet naar standaard");
      next.oneWirePin = defaults::kDefaultOneWirePin;
    } else {
      next.oneWirePin = static_cast<uint8_t>(p);
    }
  }
  if (doc["i2c_sda_pin"].is<int>()) {
    const int p = doc["i2c_sda_pin"].as<int>();
    if (p < 0 || p > 255 || !isValidGpioPin(static_cast<uint8_t>(p), currentPinProfile(), true)) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldige I2C SDA-pin voor dit hardwaretype");
        return false;
      }
      appendWarn("ongeldige i2c_sda_pin teruggezet naar standaard");
      next.i2cSdaPin = defaults::kDefaultSdaPin;
    } else {
      next.i2cSdaPin = static_cast<uint8_t>(p);
    }
  }
  if (doc["i2c_scl_pin"].is<int>()) {
    const int p = doc["i2c_scl_pin"].as<int>();
    if (p < 0 || p > 255 || !isValidGpioPin(static_cast<uint8_t>(p), currentPinProfile(), true)) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldige I2C SCL-pin voor dit hardwaretype");
        return false;
      }
      appendWarn("ongeldige i2c_scl_pin teruggezet naar standaard");
      next.i2cSclPin = defaults::kDefaultSclPin;
    } else {
      next.i2cSclPin = static_cast<uint8_t>(p);
    }
  }
  if ((doc["i2c_sda_pin"].is<int>() || doc["i2c_scl_pin"].is<int>()) &&
      next.i2cSdaPin == next.i2cSclPin) {
    if (strictValidation) {
      OTN_ASSIGN(outError, "I2C SDA- en SCL-pin mogen niet gelijk zijn");
      return false;
    }
    appendWarn("gelijke I2C SDA/SCL teruggezet naar standaard");
    next.i2cSdaPin = defaults::kDefaultSdaPin;
    next.i2cSclPin = defaults::kDefaultSclPin;
  }

  const auto readNetwork = [&](const char* ssidKey, const char* passwordKey, const char* clearKey,
                               std::string& ssid, std::string& password) {
    const std::string oldSsid = ssid;
    const std::string oldPassword = password;
    bool newPassword = false;
    if (doc[ssidKey].is<const char*>()) ssid = doc[ssidKey].as<const char*>();
    if (doc[passwordKey].is<const char*>()) {
      const std::string val = doc[passwordKey].as<const char*>();
      if (!preserveExistingSecrets || !val.empty()) {
        password = val;
        newPassword = !val.empty();
      }
    }
    // A password belongs to its network; without a new one the other network is an open one.
    if (ssid != oldSsid && !newPassword) password.clear();
    if (doc[clearKey].is<bool>() && doc[clearKey].as<bool>()) password.clear();
    // Only checked when something changes: settings from an older version must stay editable.
    if (!strictValidation || (ssid == oldSsid && password == oldPassword)) return true;
    if (ssid.size() > kMaxSsidBytes) {
      OTN_ASSIGN(outError, "WiFi-naam is te lang (maximaal 32 bytes; é of een emoji telt als meer dan 1)");
      return false;
    }
    if (!isValidWifiPassword(password)) {
      OTN_ASSIGN(outError, "WiFi-wachtwoord moet 8 tot 63 tekens hebben (of 64 hexadecimale), of leeg zijn voor een open netwerk");
      return false;
    }
    return true;
  };
  if (!readNetwork("wifi_ssid", "wifi_password", "clear_wifi_password", next.wifiSsid, next.wifiPassword) ||
      !readNetwork("wifi2_ssid", "wifi2_password", "clear_wifi2_password", next.wifi2Ssid,
                   next.wifi2Password)) {
    return false;
  }
  if (doc["wifi2_enabled"].is<bool>()) next.wifi2Enabled = doc["wifi2_enabled"].as<bool>();
  if (strictValidation && next.wifi2Enabled && next.wifi2Ssid.empty()) {
    OTN_ASSIGN(outError, "Vul de naam van het reservenetwerk in, of zet Reserve-WiFi uit");
    return false;
  }
  if (!doc["wifi_tx_power"].isNull()) {
    if (!doc["wifi_tx_power"].is<int>()) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldige waarde voor WiFi-zendvermogen");
        return false;
      }
      appendWarn("ongeldig wifi_tx_power teruggezet naar standaard");
      next.wifiTxPower = defaults::kDefaultWifiTxPowerDbm;
    } else {
      const int pwr = doc["wifi_tx_power"].as<int>();
      if (pwr < 0 || pwr > 255 || !isValidWifiTxPower(static_cast<uint8_t>(pwr))) {
        if (strictValidation) {
          OTN_ASSIGN(outError, "Ongeldige waarde voor WiFi-zendvermogen (kies 0, 8, 11, 13, 15, 17 of 19 dBm)");
          return false;
        }
        appendWarn("ongeldig wifi_tx_power teruggezet naar standaard");
        next.wifiTxPower = defaults::kDefaultWifiTxPowerDbm;
      } else {
        next.wifiTxPower = static_cast<uint8_t>(pwr);
      }
    }
  }
  // AP password is flash-only: ignore it on Web UI updates (strictValidation == true).
  if (!strictValidation && doc["ap_password"].is<const char*>()) {
    next.apPassword = doc["ap_password"].as<const char*>();
  }

  if (doc["api_enabled"].is<bool>()) next.apiEnabled = doc["api_enabled"].as<bool>();
  if (doc["api_https"].is<bool>()) next.apiUseHttps = doc["api_https"].as<bool>();
  if (doc["api_path"].is<const char*>()) next.apiPath = doc["api_path"].as<const char*>();
  if (!doc["api_port"].isNull()) {
    if (!doc["api_port"].is<int>()) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldige API-poort (1-65535)");
        return false;
      }
      appendWarn("ongeldige api_port teruggezet naar standaard");
      next.apiPort = next.apiUseHttps ? defaults::kDefaultHttpsPort : defaults::kDefaultHttpPort;
    } else {
      const long port = doc["api_port"].as<long>();
      if (port < 1 || port > 65535) {
        if (strictValidation) {
          OTN_ASSIGN(outError, "API-poort moet tussen 1 en 65535 liggen");
          return false;
        }
        appendWarn("api_port buiten bereik teruggezet naar standaard");
        next.apiPort = next.apiUseHttps ? defaults::kDefaultHttpsPort : defaults::kDefaultHttpPort;
      } else {
        next.apiPort = static_cast<uint16_t>(port);
      }
    }
  }
  if (doc["api_key"].is<const char*>()) {
    const std::string val = doc["api_key"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) next.apiKey = val;
  }
  if (doc["clear_api_key"].is<bool>() && doc["clear_api_key"].as<bool>()) {
    next.apiKey.clear();
  }
  if (doc["hmac_secret"].is<const char*>()) {
    const std::string val = doc["hmac_secret"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) next.hmacSecret = val;
  }
  if (doc["clear_hmac_secret"].is<bool>() && doc["clear_hmac_secret"].as<bool>()) {
    next.hmacSecret.clear();
  }
  if (doc["auth_mode"].is<const char*>()) next.authMode = doc["auth_mode"].as<const char*>();
  if (doc["api_hmac"].is<bool>()) next.apiUseHmac = doc["api_hmac"].as<bool>();
  if (doc["buffer_enabled"].is<bool>()) next.bufferEnabled = doc["buffer_enabled"].as<bool>();
  if (!doc["interval_sec"].isNull()) {
    if (!doc["interval_sec"].is<int>() && !doc["interval_sec"].is<uint32_t>()) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldig meetinterval (30-86400 sec)");
        return false;
      }
      appendWarn("ongeldig interval_sec teruggezet naar standaard");
      next.intervalSec = defaults::kDefaultIntervalSec;
    } else {
      const long iv = doc["interval_sec"].as<long>();
      if (iv < static_cast<long>(defaults::kMinIntervalSec) ||
          iv > static_cast<long>(defaults::kMaxIntervalSec)) {
        if (strictValidation) {
          OTN_ASSIGN(outError, "Meetinterval moet tussen 30 en 86400 seconden liggen");
          return false;
        }
        appendWarn("interval_sec begrensd op 30-86400");
        next.intervalSec = (iv < static_cast<long>(defaults::kMinIntervalSec))
                               ? defaults::kMinIntervalSec
                               : defaults::kMaxIntervalSec;
      } else {
        next.intervalSec = static_cast<uint32_t>(iv);
      }
    }
  }
  if (!doc["timeout_sec"].isNull()) {
    if (!doc["timeout_sec"].is<int>()) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Ongeldige HTTP time-out (3-60 sec)");
        return false;
      }
      appendWarn("ongeldige timeout_sec teruggezet naar standaard");
      next.timeoutSec = defaults::kDefaultTimeoutSec;
    } else {
      const long to = doc["timeout_sec"].as<long>();
      if (to < static_cast<long>(defaults::kMinTimeoutSec) ||
          to > static_cast<long>(defaults::kMaxTimeoutSec)) {
        if (strictValidation) {
          OTN_ASSIGN(outError, "HTTP time-out moet tussen 3 en 60 seconden liggen");
          return false;
        }
        appendWarn("timeout_sec begrensd op 3-60");
        next.timeoutSec = (to < static_cast<long>(defaults::kMinTimeoutSec))
                              ? defaults::kMinTimeoutSec
                              : defaults::kMaxTimeoutSec;
      } else {
        next.timeoutSec = static_cast<uint16_t>(to);
      }
    }
  }

  auto handleOffset = [&](const char* key, float& target, float minV, float maxV, const char* label) -> bool {
    if (doc[key].isNull()) return true;
    if (!doc[key].is<float>() && !doc[key].is<int>()) {
      if (strictValidation) {
        outError = std::string("Ongeldige ") + label;
        return false;
      }
      appendWarn(label);
      target = 0.0f;
      return true;
    }
    const float v = doc[key].as<float>();
    if (!isValidOffset(v, minV, maxV)) {
      if (strictValidation) {
        outError = std::string(label) + " buiten geldig bereik";
        return false;
      }
      appendWarn(label);
      target = clampOffset(v, minV, maxV);
      return true;
    }
    target = roundTenth(v);
    return true;
  };
  if (!handleOffset("temp_offset_c", next.tempOffsetC, defaults::kMinTempOffsetC, defaults::kMaxTempOffsetC,
                    "temperatuurcorrectie")) return false;
  if (!handleOffset("hum_offset_pct", next.humOffsetPct, defaults::kMinHumOffsetPct, defaults::kMaxHumOffsetPct,
                    "luchtvochtigheidscorrectie")) return false;
  if (!handleOffset("pres_offset_hpa", next.presOffsetHpa, defaults::kMinPresOffsetHpa, defaults::kMaxPresOffsetHpa,
                    "luchtdrukcorrectie")) return false;

  if (doc["admin_user"].is<const char*>()) next.adminUser = doc["admin_user"].as<const char*>();
  if (doc["admin_password"].is<const char*>()) {
    const std::string val = doc["admin_password"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) next.adminPassword = val;
  }
  if (doc["clear_admin_password"].is<bool>() && doc["clear_admin_password"].as<bool>()) {
    next.adminPassword.clear();
  }

  if (doc["ota_check_enabled"].is<bool>()) next.otaCheckEnabled = doc["ota_check_enabled"].as<bool>();
  if (!doc["ota_check_days"].isNull()) {
    if (!doc["ota_check_days"].is<int>()) {
      if (strictValidation) {
        OTN_ASSIGN(outError, "Controle-interval moet een geheel getal tussen 1 en 93 dagen zijn");
        return false;
      }
      appendWarn("ongeldige ota_check_days teruggezet naar standaard");
      next.otaCheckDays = defaults::kDefaultOtaCheckDays;
    } else {
      const int d = doc["ota_check_days"].as<int>();
      if (d < static_cast<int>(defaults::kMinOtaCheckDays) ||
          d > static_cast<int>(defaults::kMaxOtaCheckDays)) {
        if (strictValidation) {
          OTN_ASSIGN(outError, "Controle-interval moet tussen 1 en 93 dagen liggen");
          return false;
        }
        appendWarn("ota_check_days begrensd op 1-93");
        next.otaCheckDays = (d < static_cast<int>(defaults::kMinOtaCheckDays))
                                ? defaults::kMinOtaCheckDays
                                : defaults::kMaxOtaCheckDays;
      } else {
        next.otaCheckDays = static_cast<uint8_t>(d);
      }
    }
  }
  if (doc["ota_channel"].is<const char*>()) next.otaChannel = doc["ota_channel"].as<const char*>();
  if (doc["ota_report_header"].is<bool>()) next.otaReportHeader = doc["ota_report_header"].as<bool>();

  if (doc["ntp_server_1"].is<const char*>()) next.ntpServer1 = doc["ntp_server_1"].as<const char*>();
  if (doc["ntp_server_2"].is<const char*>()) next.ntpServer2 = doc["ntp_server_2"].as<const char*>();
  if (doc["mdns_enabled"].is<bool>()) next.mdnsEnabled = doc["mdns_enabled"].as<bool>();
  if (doc["reading_api_enabled"].is<bool>()) next.readingApiEnabled = doc["reading_api_enabled"].as<bool>();
  if (doc["health_enabled"].is<bool>()) next.healthEnabled = doc["health_enabled"].as<bool>();
  if (doc["portal_updates_enabled"].is<bool>()) {
    next.portalUpdatesEnabled = doc["portal_updates_enabled"].as<bool>();
  }
  if (doc["portal_config_enabled"].is<bool>()) next.portalConfigEnabled = doc["portal_config_enabled"].as<bool>();
  if (doc["sensor2_id"].is<const char*>()) {
    next.sensor2Id = doc["sensor2_id"].as<const char*>();
    if (strictValidation && !next.sensor2Id.empty() && !isValidRomId(next.sensor2Id)) {
      OTN_ASSIGN(outError, "Ongeldig adres voor de tweede sensor");
      return false;
    }
  }
  if (doc["led_enabled"].is<bool>()) next.ledEnabled = doc["led_enabled"].as<bool>();
  if (doc["led_pin"].is<int>()) {
    const int p = doc["led_pin"].as<int>();
    const bool valid = p >= 0 && p <= 255 && isValidGpioPin(static_cast<uint8_t>(p));
    if (!valid && strictValidation) {
      OTN_ASSIGN(outError, "Ongeldige pin voor het statuslampje");
      return false;
    }
    next.ledPin = valid ? static_cast<uint8_t>(p) : defaults::kDefaultLedPin;
  }
  if (strictValidation && next.ledEnabled && !isLedPinFree(next)) {
    OTN_ASSIGN(outError, "Het statuslampje en de sensor zitten op dezelfde pin; kies een andere pin of zet het lampje uit");
    return false;
  }
  if (doc["limits_enabled"].is<bool>()) next.limitsEnabled = doc["limits_enabled"].as<bool>();
  const auto readLimit = [&doc](const char* key, float& target) {
    if (doc[key].isNull()) return true;
    if (!doc[key].is<float>()) return false;
    target = doc[key].as<float>();
    return true;
  };
  if (!readLimit("limit_min_c", next.limitMinC) || !readLimit("limit_max_c", next.limitMaxC) ||
      !areValidLimits(next.limitMinC, next.limitMaxC)) {
    if (strictValidation) {
      OTN_ASSIGN(outError, "Temperatuurgrenzen moeten tussen -40 en 85 graden liggen, met minstens 2 graden ertussen");
      return false;
    }
    appendWarn("temperatuurgrenzen teruggezet naar standaard");
    next.limitMinC = defaults::kDefaultLimitMinC;
    next.limitMaxC = defaults::kDefaultLimitMaxC;
  }
  if (doc["dns_external"].is<bool>()) next.dnsExternal = doc["dns_external"].as<bool>();
  if (doc["dns_server_1"].is<const char*>()) next.dnsServer1 = trimCopy(doc["dns_server_1"].as<const char*>());
  if (doc["dns_server_2"].is<const char*>()) next.dnsServer2 = trimCopy(doc["dns_server_2"].as<const char*>());
  if (strictValidation && ((next.dnsServer1.empty() ? next.dnsExternal : parseIpv4(next.dnsServer1) == 0) ||
                           (!next.dnsServer2.empty() && parseIpv4(next.dnsServer2) == 0))) {
    OTN_ASSIGN(outError, "Vul een geldig IPv4-adres in voor de DNS-server, bijvoorbeeld 9.9.9.9");
    return false;
  }

  // Too long values would be cut off silently, which for a password means being locked out.
  if (strictValidation) {
    if (next.adminPassword != cfg.adminPassword && !next.adminPassword.empty() &&
        (next.adminPassword.size() < 8 || next.adminPassword.size() > 64)) {
      OTN_ASSIGN(outError, "Beheerwachtwoord moet 8 tot 64 tekens hebben");
      return false;
    }
    if (next.apiKey.size() > 128 || next.hmacSecret.size() > 128) {
      OTN_ASSIGN(outError, "API-key en HMAC-secret mogen maximaal 128 tekens zijn");
      return false;
    }
  }

  sanitizeConfig(next);
  cfg = next;
  return true;
}

}  // namespace otn
