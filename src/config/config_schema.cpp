#include "config/config_schema.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>

#include "app_version.h"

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

}  // namespace

void initDefaultConfig(DeviceConfig& cfg, const std::string& chipId) {
  cfg = DeviceConfig{};
  cfg.schemaVersion = kConfigSchemaVersion;
  cfg.deviceId = chipId;
  cfg.deviceName = std::string(defaults::kDefaultDeviceNamePrefix) + "-" + chipId;
  cfg.sensorType = "ds18b20";
  cfg.oneWirePin = defaults::kDefaultOneWirePin;
  cfg.i2cSdaPin = defaults::kDefaultSdaPin;
  cfg.i2cSclPin = defaults::kDefaultSclPin;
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
  cfg.adminUser = "admin";
  cfg.adminPassword = "";
  cfg.otaManifestUrl = defaults::kDefaultOtaManifestUrl;
  cfg.otaCheckEnabled = defaults::kDefaultOtaCheckEnabled;
  cfg.otaCheckDays = defaults::kDefaultOtaCheckDays;
  cfg.otaChannel = defaults::kDefaultOtaChannel;
  cfg.otaReportHeader = defaults::kDefaultOtaReportHeader;
  cfg.ntpServer1 = defaults::kDefaultNtp1;
  cfg.ntpServer2 = defaults::kDefaultNtp2;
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

void sanitizeConfig(DeviceConfig& cfg) {
  cfg.schemaVersion = kConfigSchemaVersion;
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

  cfg.wifiSsid = clampLen(cfg.wifiSsid, 32);
  cfg.wifiPassword = clampLen(cfg.wifiPassword, 64);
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

  if (cfg.apiHost.empty()) {
    cfg.apiEnabled = false;
  }
}

bool serializeConfigJson(const DeviceConfig& cfg, std::string& outJson, bool includeSecrets) {
  // ArduinoJson v7 unified JsonDocument (single instance, no manual sizing).
  JsonDocument doc;

  doc["schema_version"] = cfg.schemaVersion;
  doc["device_name"] = cfg.deviceName;
  doc["device_id"] = cfg.deviceId;
  doc["sensor_type"] = cfg.sensorType;
  doc["onewire_pin"] = cfg.oneWirePin;
  doc["i2c_sda_pin"] = cfg.i2cSdaPin;
  doc["i2c_scl_pin"] = cfg.i2cSclPin;

  doc["wifi_ssid"] = cfg.wifiSsid;
  doc["wifi_password_set"] = !cfg.wifiPassword.empty();
  if (includeSecrets) {
    doc["wifi_password"] = cfg.wifiPassword;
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

  outJson.clear();
  return serializeJson(doc, outJson) > 0;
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

  auto appendWarn = [&](const char* msg) {
    if (!outWarning) return;
    if (!outWarning->empty()) *outWarning += "; ";
    *outWarning += msg;
  };

  if (doc["api_host"].is<const char*>()) {
    std::string candidateHost = trimCopy(doc["api_host"].as<const char*>());
    if (!candidateHost.empty() && !isValidHost(candidateHost)) {
      if (strictValidation) {
        outError = "Ongeldig serveradres (gebruik domeinnaam of IP zonder http://)";
        return false;
      }
      appendWarn("ongeldig api_host gewist");
      candidateHost.clear();
    }
    cfg.apiHost = candidateHost;
  }

  if (doc["ota_manifest_url"].is<const char*>()) {
    std::string url = trimCopy(doc["ota_manifest_url"].as<const char*>());
    if (!url.empty() && url.rfind("https://", 0) != 0) {
      if (strictValidation) {
        outError = "OTA manifest URL moet beginnen met https://";
        return false;
      }
      appendWarn("ongeldige ota_manifest_url gewist");
      url.clear();
    }
    cfg.otaManifestUrl = url;
  }

  if (doc["schema_version"].is<uint16_t>()) cfg.schemaVersion = doc["schema_version"].as<uint16_t>();
  if (doc["device_name"].is<const char*>()) cfg.deviceName = doc["device_name"].as<const char*>();
  if (doc["device_id"].is<const char*>()) cfg.deviceId = doc["device_id"].as<const char*>();
  if (doc["sensor_type"].is<const char*>()) cfg.sensorType = doc["sensor_type"].as<const char*>();
  if (doc["onewire_pin"].is<int>()) {
    const int p = doc["onewire_pin"].as<int>();
    if (p < 0 || p > 255 || !isValidGpioPin(static_cast<uint8_t>(p), currentPinProfile(), false)) {
      if (strictValidation) {
        outError = "Ongeldige sensor GPIO-pin voor dit hardwaretype";
        return false;
      }
      appendWarn("ongeldige onewire_pin teruggezet naar standaard");
      cfg.oneWirePin = defaults::kDefaultOneWirePin;
    } else {
      cfg.oneWirePin = static_cast<uint8_t>(p);
    }
  }
  if (doc["i2c_sda_pin"].is<int>()) {
    const int p = doc["i2c_sda_pin"].as<int>();
    if (p < 0 || p > 255 || !isValidGpioPin(static_cast<uint8_t>(p), currentPinProfile(), true)) {
      if (strictValidation) {
        outError = "Ongeldige I2C SDA-pin voor dit hardwaretype";
        return false;
      }
      appendWarn("ongeldige i2c_sda_pin teruggezet naar standaard");
      cfg.i2cSdaPin = defaults::kDefaultSdaPin;
    } else {
      cfg.i2cSdaPin = static_cast<uint8_t>(p);
    }
  }
  if (doc["i2c_scl_pin"].is<int>()) {
    const int p = doc["i2c_scl_pin"].as<int>();
    if (p < 0 || p > 255 || !isValidGpioPin(static_cast<uint8_t>(p), currentPinProfile(), true)) {
      if (strictValidation) {
        outError = "Ongeldige I2C SCL-pin voor dit hardwaretype";
        return false;
      }
      appendWarn("ongeldige i2c_scl_pin teruggezet naar standaard");
      cfg.i2cSclPin = defaults::kDefaultSclPin;
    } else {
      cfg.i2cSclPin = static_cast<uint8_t>(p);
    }
  }
  if ((doc["i2c_sda_pin"].is<int>() || doc["i2c_scl_pin"].is<int>()) &&
      cfg.i2cSdaPin == cfg.i2cSclPin) {
    if (strictValidation) {
      outError = "I2C SDA- en SCL-pin mogen niet gelijk zijn";
      return false;
    }
    appendWarn("gelijke I2C SDA/SCL teruggezet naar standaard");
    cfg.i2cSdaPin = defaults::kDefaultSdaPin;
    cfg.i2cSclPin = defaults::kDefaultSclPin;
  }

  const std::string prevWifiSsid = cfg.wifiSsid;
  bool ssidChanged = false;
  if (doc["wifi_ssid"].is<const char*>()) {
    cfg.wifiSsid = doc["wifi_ssid"].as<const char*>();
    ssidChanged = (cfg.wifiSsid != prevWifiSsid);
  }
  bool newWifiPwdProvided = false;
  if (doc["wifi_password"].is<const char*>()) {
    const std::string val = doc["wifi_password"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) {
      cfg.wifiPassword = val;
      newWifiPwdProvided = !val.empty();
    }
  }
  // Clear old WiFi password when switching SSID without entering a new password (supports open networks).
  if (ssidChanged && !newWifiPwdProvided) {
    cfg.wifiPassword.clear();
  }
  if (doc["clear_wifi_password"].is<bool>() && doc["clear_wifi_password"].as<bool>()) {
    cfg.wifiPassword.clear();
  }
  // AP password is flash-only: ignore it on Web UI updates (strictValidation == true).
  if (!strictValidation && doc["ap_password"].is<const char*>()) {
    cfg.apPassword = doc["ap_password"].as<const char*>();
  }

  if (doc["api_enabled"].is<bool>()) cfg.apiEnabled = doc["api_enabled"].as<bool>();
  if (doc["api_https"].is<bool>()) cfg.apiUseHttps = doc["api_https"].as<bool>();
  if (doc["api_path"].is<const char*>()) cfg.apiPath = doc["api_path"].as<const char*>();
  if (doc["api_port"].is<uint16_t>()) cfg.apiPort = doc["api_port"].as<uint16_t>();
  if (doc["api_key"].is<const char*>()) {
    const std::string val = doc["api_key"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) cfg.apiKey = val;
  }
  if (doc["clear_api_key"].is<bool>() && doc["clear_api_key"].as<bool>()) {
    cfg.apiKey.clear();
  }
  if (doc["hmac_secret"].is<const char*>()) {
    const std::string val = doc["hmac_secret"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) cfg.hmacSecret = val;
  }
  if (doc["clear_hmac_secret"].is<bool>() && doc["clear_hmac_secret"].as<bool>()) {
    cfg.hmacSecret.clear();
  }
  if (doc["auth_mode"].is<const char*>()) cfg.authMode = doc["auth_mode"].as<const char*>();
  if (doc["api_hmac"].is<bool>()) cfg.apiUseHmac = doc["api_hmac"].as<bool>();
  if (doc["interval_sec"].is<uint32_t>()) cfg.intervalSec = doc["interval_sec"].as<uint32_t>();
  if (doc["timeout_sec"].is<uint16_t>()) cfg.timeoutSec = doc["timeout_sec"].as<uint16_t>();

  if (doc["admin_user"].is<const char*>()) cfg.adminUser = doc["admin_user"].as<const char*>();
  if (doc["admin_password"].is<const char*>()) {
    const std::string val = doc["admin_password"].as<const char*>();
    if (!preserveExistingSecrets || !val.empty()) cfg.adminPassword = val;
  }
  if (doc["clear_admin_password"].is<bool>() && doc["clear_admin_password"].as<bool>()) {
    cfg.adminPassword.clear();
  }

  if (doc["ota_check_enabled"].is<bool>()) cfg.otaCheckEnabled = doc["ota_check_enabled"].as<bool>();
  if (doc["ota_check_days"].is<int>()) {
    const int d = doc["ota_check_days"].as<int>();
    if (d < static_cast<int>(defaults::kMinOtaCheckDays) ||
        d > static_cast<int>(defaults::kMaxOtaCheckDays)) {
      if (strictValidation) {
        outError = "Controle-interval moet tussen 1 en 93 dagen liggen";
        return false;
      }
      appendWarn("ota_check_days begrensd op 1-93");
      cfg.otaCheckDays = (d < static_cast<int>(defaults::kMinOtaCheckDays))
                             ? defaults::kMinOtaCheckDays
                             : defaults::kMaxOtaCheckDays;
    } else {
      cfg.otaCheckDays = static_cast<uint8_t>(d);
    }
  }
  if (doc["ota_channel"].is<const char*>()) cfg.otaChannel = doc["ota_channel"].as<const char*>();
  if (doc["ota_report_header"].is<bool>()) cfg.otaReportHeader = doc["ota_report_header"].as<bool>();

  if (doc["ntp_server_1"].is<const char*>()) cfg.ntpServer1 = doc["ntp_server_1"].as<const char*>();
  if (doc["ntp_server_2"].is<const char*>()) cfg.ntpServer2 = doc["ntp_server_2"].as<const char*>();

  sanitizeConfig(cfg);
  return true;
}

}  // namespace otn
