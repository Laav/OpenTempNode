#include <ArduinoJson.h>
#include <unity.h>

#include "config/config_schema.h"

using namespace otn;

void test_secrets_are_masked_when_include_secrets_false() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.wifiSsid = "MijnWiFi";
  cfg.wifiPassword = "super-secret-wifi-pwd";
  cfg.apiHost = "sensor.domein.nl";
  cfg.apiKey = "deadbeef1234";
  cfg.adminPassword = "admin-secret";
  cfg.apiEnabled = true;

  std::string publicJson;
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, publicJson, false));
  TEST_ASSERT_TRUE(publicJson.find("super-secret-wifi-pwd") == std::string::npos);
  TEST_ASSERT_TRUE(publicJson.find("deadbeef1234") == std::string::npos);
  TEST_ASSERT_TRUE(publicJson.find("admin-secret") == std::string::npos);

  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, publicJson));
  TEST_ASSERT_TRUE(doc["wifi_password_set"].as<bool>());
  TEST_ASSERT_TRUE(doc["api_key_set"].as<bool>());
  TEST_ASSERT_TRUE(doc["admin_password_set"].as<bool>());
}

void test_preserve_secrets_on_partial_update() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.apiKey = "keep-me";
  cfg.apiHost = "sensor.domein.nl";
  cfg.apiEnabled = true;

  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"api_key":"","interval_sec":600})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("keep-me", cfg.apiKey.c_str());
  TEST_ASSERT_EQUAL_UINT32(600, cfg.intervalSec);
}

void test_reject_invalid_host_with_scheme() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  std::string err;
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"api_host":"https://bad.example.com"})", cfg, true, err));
}

void test_interval_clamped_and_host_required() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.apiEnabled = true;
  cfg.apiHost = "";
  cfg.intervalSec = 5;
  sanitizeConfig(cfg);
  TEST_ASSERT_FALSE(cfg.apiEnabled);
  TEST_ASSERT_EQUAL_UINT32(defaults::kMinIntervalSec, cfg.intervalSec);
}

void test_sensor_type_validation() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"sensor_type":"DHT22"})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("dht22", cfg.sensorType.c_str());
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"sensor_type":"BMP280"})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("bmp280", cfg.sensorType.c_str());
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"sensor_type":"unknown"})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("ds18b20", cfg.sensorType.c_str());
}

void test_ota_check_days_range_and_defaults() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  TEST_ASSERT_TRUE(cfg.otaCheckEnabled);
  TEST_ASSERT_EQUAL_UINT8(21, cfg.otaCheckDays);
  TEST_ASSERT_FALSE(cfg.otaReportHeader);
  TEST_ASSERT_EQUAL_STRING("stable", cfg.otaChannel.c_str());
  TEST_ASSERT_EQUAL_STRING(defaults::kDefaultOtaManifestUrl, cfg.otaManifestUrl.c_str());

  std::string err;
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"ota_check_days":0})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"ota_check_days":94})", cfg, true, err));
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"ota_check_days":1,"ota_channel":"beta","ota_report_header":true})", cfg, true, err));
  TEST_ASSERT_EQUAL_UINT8(1, cfg.otaCheckDays);
  TEST_ASSERT_EQUAL_STRING("beta", cfg.otaChannel.c_str());
  TEST_ASSERT_TRUE(cfg.otaReportHeader);
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"ota_check_days":93})", cfg, true, err));
  TEST_ASSERT_EQUAL_UINT8(93, cfg.otaCheckDays);
}

void test_gpio_pin_whitelists_and_sda_scl() {
  // ESP8266: reject flash (6-11), UART (1,3); GPIO16 allowed for 1-Wire/DHT but NOT I2C
  TEST_ASSERT_TRUE(isValidGpioPin(13, PinProfile::Esp8266, false));
  TEST_ASSERT_TRUE(isValidGpioPin(4, PinProfile::Esp8266, true));
  TEST_ASSERT_FALSE(isValidGpioPin(6, PinProfile::Esp8266, false));
  TEST_ASSERT_FALSE(isValidGpioPin(11, PinProfile::Esp8266, false));
  TEST_ASSERT_FALSE(isValidGpioPin(1, PinProfile::Esp8266, false));
  TEST_ASSERT_TRUE(isValidGpioPin(16, PinProfile::Esp8266, false));
  TEST_ASSERT_FALSE(isValidGpioPin(16, PinProfile::Esp8266, true));

  // ESP32: reject flash (6-11) and input-only (34-39); GPIO2 allowed for 1-Wire/DHT but NOT I2C
  TEST_ASSERT_TRUE(isValidGpioPin(32, PinProfile::Esp32, false));
  TEST_ASSERT_TRUE(isValidGpioPin(2, PinProfile::Esp32, false));
  TEST_ASSERT_FALSE(isValidGpioPin(2, PinProfile::Esp32, true));
  TEST_ASSERT_FALSE(isValidGpioPin(7, PinProfile::Esp32, false));
  TEST_ASSERT_FALSE(isValidGpioPin(34, PinProfile::Esp32, false));

  // ESP32-S3: reject native USB (19, 20) and PSRAM/flash (26-37)
  TEST_ASSERT_TRUE(isValidGpioPin(4, PinProfile::Esp32S3, false));
  TEST_ASSERT_FALSE(isValidGpioPin(19, PinProfile::Esp32S3, false));
  TEST_ASSERT_FALSE(isValidGpioPin(33, PinProfile::Esp32S3, false));

  // Reject flash pin and SDA == SCL via JSON update; sanitize falls back safely
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  std::string err;
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"onewire_pin":7})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"i2c_sda_pin":4,"i2c_scl_pin":4})", cfg, true, err));

  cfg.oneWirePin = 8;
  cfg.i2cSdaPin = 5;
  cfg.i2cSclPin = 5;
  sanitizeConfig(cfg);
  TEST_ASSERT_EQUAL_UINT8(defaults::kDefaultOneWirePin, cfg.oneWirePin);
  TEST_ASSERT_EQUAL_UINT8(defaults::kDefaultSdaPin, cfg.i2cSdaPin);
  TEST_ASSERT_EQUAL_UINT8(defaults::kDefaultSclPin, cfg.i2cSclPin);
}

void test_wifi_ssid_change_and_clear_password_buttons() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.wifiSsid = "HomeWiFi";
  cfg.wifiPassword = "secret-password";
  cfg.adminPassword = "admin-password";

  std::string err;
  // Keeping same SSID with empty password preserves old password.
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"wifi_ssid":"HomeWiFi","wifi_password":""})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("secret-password", cfg.wifiPassword.c_str());

  // Changing SSID without a new password clears the old password (open WiFi / new network).
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"wifi_ssid":"OpenCafe","wifi_password":""})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("", cfg.wifiPassword.c_str());

  // Re-set password, then explicitly clear via clear_wifi_password and clear_admin_password.
  cfg.wifiPassword = "temp-password";
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"clear_wifi_password":true,"clear_admin_password":true})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("", cfg.wifiPassword.c_str());
  TEST_ASSERT_EQUAL_STRING("", cfg.adminPassword.c_str());
}

void test_hmac_secret_and_auth_mode() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  TEST_ASSERT_EQUAL_STRING("bearer", cfg.authMode.c_str());

  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson(
      R"({"auth_mode":"HMAC_ONLY","hmac_secret":"my-hmac-secret"})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("hmac_only", cfg.authMode.c_str());
  TEST_ASSERT_EQUAL_STRING("my-hmac-secret", cfg.hmacSecret.c_str());

  // Public JSON must mask hmac_secret
  std::string pub;
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, pub, false));
  TEST_ASSERT_TRUE(pub.find("my-hmac-secret") == std::string::npos);
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, pub));
  TEST_ASSERT_TRUE(doc["hmac_secret_set"].as<bool>());

  // Clearing hmac_secret and invalid auth_mode fallback
  TEST_ASSERT_TRUE(deserializeConfigJson(
      R"({"auth_mode":"unknown","clear_hmac_secret":true})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("bearer", cfg.authMode.c_str());
  TEST_ASSERT_EQUAL_STRING("", cfg.hmacSecret.c_str());
}

void test_legacy_config_load_preserves_settings_and_fixes_bad_pin() {
  // Simulates upgrading an OTN-1.1.5 flash config containing an invalid GPIO pin (e.g. 7).
  const char* legacyJson = R"({
    "schema_version": 1,
    "device_name": "Veld Sensor 1",
    "device_id": "87654321",
    "sensor_type": "ds18b20",
    "onewire_pin": 7,
    "i2c_sda_pin": 4,
    "i2c_scl_pin": 4,
    "wifi_ssid": "ThuisNetwerk",
    "wifi_password": "wifi-secret-value",
    "api_enabled": true,
    "api_https": true,
    "api_host": "sensor.domein.nl",
    "api_path": "/api/ingest.php",
    "api_port": 443,
    "api_key": "api-secret-value",
    "interval_sec": 900,
    "timeout_sec": 15,
    "ota_check_days": 0
  })";

  DeviceConfig cfg;
  initDefaultConfig(cfg, "11111111");
  std::string err;
  std::string warn;

  // Strict mode (Web UI) MUST reject the invalid pin.
  TEST_ASSERT_FALSE(deserializeConfigJson(legacyJson, cfg, false, err, true, &warn));

  // Non-strict mode (flash load) MUST preserve WiFi/API/device_id and only sanitize bad fields.
  initDefaultConfig(cfg, "11111111");
  err.clear();
  warn.clear();
  TEST_ASSERT_TRUE(deserializeConfigJson(legacyJson, cfg, false, err, false, &warn));
  TEST_ASSERT_FALSE(warn.empty());
  TEST_ASSERT_EQUAL_STRING("87654321", cfg.deviceId.c_str());
  TEST_ASSERT_EQUAL_STRING("ThuisNetwerk", cfg.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("wifi-secret-value", cfg.wifiPassword.c_str());
  TEST_ASSERT_EQUAL_STRING("sensor.domein.nl", cfg.apiHost.c_str());
  TEST_ASSERT_EQUAL_STRING("api-secret-value", cfg.apiKey.c_str());
  TEST_ASSERT_TRUE(cfg.apiEnabled);
  TEST_ASSERT_EQUAL_UINT8(defaults::kDefaultOneWirePin, cfg.oneWirePin);
  TEST_ASSERT_EQUAL_UINT8(defaults::kDefaultSdaPin, cfg.i2cSdaPin);
  TEST_ASSERT_EQUAL_UINT8(defaults::kDefaultSclPin, cfg.i2cSclPin);
  TEST_ASSERT_EQUAL_UINT8(defaults::kMinOtaCheckDays, cfg.otaCheckDays);
}

void test_ap_password_flash_only_never_in_public_json() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.apPassword = "RndApPass9";

  std::string pub;
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, pub, false));
  TEST_ASSERT_TRUE(pub.find("RndApPass9") == std::string::npos);
  TEST_ASSERT_TRUE(pub.find("ap_password") == std::string::npos);

  // Flash serialization MUST include ap_password.
  std::string flashJson;
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, flashJson, true));
  TEST_ASSERT_TRUE(flashJson.find("RndApPass9") != std::string::npos);

  // Web UI (strictValidation = true) MUST ignore ap_password attempts.
  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"ap_password":"AttackerPwd"})", cfg, true, err, true));
  TEST_ASSERT_EQUAL_STRING("RndApPass9", cfg.apPassword.c_str());

  // Flash load (strictValidation = false) MUST load ap_password.
  DeviceConfig loaded;
  initDefaultConfig(loaded, "12345678");
  TEST_ASSERT_TRUE(deserializeConfigJson(flashJson, loaded, false, err, false));
  TEST_ASSERT_EQUAL_STRING("RndApPass9", loaded.apPassword.c_str());
}

void test_export_never_contains_secrets_and_import_preserves_them() {
  DeviceConfig src;
  initDefaultConfig(src, "12345678");
  src.deviceName = "Tuin Sensor";
  src.sensorType = "bmp280";
  src.tempOffsetC = -0.4f;
  src.presOffsetHpa = 1.2f;
  src.wifiSsid = "ThuisWiFi";
  src.wifiPassword = "ultra-secret-wifi";
  src.apPassword = "ultra-secret-ap";
  src.apiHost = "api.domein.nl";
  src.apiEnabled = true;
  src.apiKey = "ultra-secret-key";
  src.hmacSecret = "ultra-secret-hmac";
  src.adminPassword = "ultra-secret-admin";

  std::string exported;
  TEST_ASSERT_TRUE(serializeConfigExportJson(src, exported));
  TEST_ASSERT_TRUE(exported.find("\"config_version\"") != std::string::npos);
  TEST_ASSERT_TRUE(exported.find("ultra-secret-wifi") == std::string::npos);
  TEST_ASSERT_TRUE(exported.find("ultra-secret-ap") == std::string::npos);
  TEST_ASSERT_TRUE(exported.find("ultra-secret-key") == std::string::npos);
  TEST_ASSERT_TRUE(exported.find("ultra-secret-hmac") == std::string::npos);
  TEST_ASSERT_TRUE(exported.find("ultra-secret-admin") == std::string::npos);

  // Import into target device that already has secrets; secrets MUST remain intact.
  DeviceConfig dst;
  initDefaultConfig(dst, "99999999");
  dst.wifiSsid = "ThuisWiFi";
  dst.wifiPassword = "keep-wifi";
  dst.apiKey = "keep-api";
  dst.hmacSecret = "keep-hmac";
  dst.adminPassword = "keep-admin";
  dst.apPassword = "keep-ap";

  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigImportJson(exported, dst, err));
  TEST_ASSERT_EQUAL_STRING("Tuin Sensor", dst.deviceName.c_str());
  TEST_ASSERT_EQUAL_STRING("bmp280", dst.sensorType.c_str());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -0.4f, dst.tempOffsetC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.2f, dst.presOffsetHpa);
  TEST_ASSERT_EQUAL_STRING("keep-wifi", dst.wifiPassword.c_str());
  TEST_ASSERT_EQUAL_STRING("keep-api", dst.apiKey.c_str());
  TEST_ASSERT_EQUAL_STRING("keep-hmac", dst.hmacSecret.c_str());
  TEST_ASSERT_EQUAL_STRING("keep-admin", dst.adminPassword.c_str());
  TEST_ASSERT_EQUAL_STRING("keep-ap", dst.apPassword.c_str());
}

void test_import_rejects_bad_json_future_version_and_wrong_types() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.deviceName = "Origineel";
  cfg.apiKey = "secret-stays";
  std::string err;

  TEST_ASSERT_FALSE(deserializeConfigImportJson("{broken", cfg, err));
  TEST_ASSERT_FALSE(deserializeConfigImportJson("[1,2,3]", cfg, err));
  TEST_ASSERT_FALSE(deserializeConfigImportJson(R"({"config_version":99})", cfg, err));
  TEST_ASSERT_FALSE(deserializeConfigImportJson(R"({"config_version":1,"api_enabled":"yes"})", cfg, err));
  TEST_ASSERT_FALSE(deserializeConfigImportJson(R"({"config_version":1,"temp_offset_c":25.0})", cfg, err));
  TEST_ASSERT_EQUAL_STRING("Origineel", cfg.deviceName.c_str());
  TEST_ASSERT_EQUAL_STRING("secret-stays", cfg.apiKey.c_str());

  // Secret fields injected into import file MUST be ignored.
  TEST_ASSERT_TRUE(deserializeConfigImportJson(
      R"({"config_version":1,"api_key":"evil","admin_password":"evil","clear_api_key":true,"unknown_field":123})",
      cfg, err));
  TEST_ASSERT_EQUAL_STRING("secret-stays", cfg.apiKey.c_str());
}

void test_calibration_offsets_validation_and_legacy_defaults() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cfg.tempOffsetC);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cfg.humOffsetPct);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cfg.presOffsetHpa);

  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"temp_offset_c":-0.44,"hum_offset_pct":2.5,"pres_offset_hpa":-3.2})",
                                         cfg, true, err));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -0.4f, cfg.tempOffsetC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.5f, cfg.humOffsetPct);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -3.2f, cfg.presOffsetHpa);

  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"temp_offset_c":15.0})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"hum_offset_pct":-30.0})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"pres_offset_hpa":80.0})", cfg, true, err));
}

void test_wifi_tx_power_validation_and_export_import() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  TEST_ASSERT_EQUAL_UINT8(0, cfg.wifiTxPower);

  std::string err;
  for (int p : {0, 8, 11, 13, 15, 17, 19}) {
    TEST_ASSERT_TRUE(deserializeConfigJson("{\"wifi_tx_power\":" + std::to_string(p) + "}", cfg, true, err));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(p), cfg.wifiTxPower);
  }
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"wifi_tx_power":10})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"wifi_tx_power":"max"})", cfg, true, err));

  // Lenient flash load corrects bad value to 0 (default/max) without wiping config.
  std::string warn;
  cfg.deviceName = "Behouden";
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"wifi_tx_power":99})", cfg, true, err, false, &warn));
  TEST_ASSERT_EQUAL_UINT8(0, cfg.wifiTxPower);
  TEST_ASSERT_EQUAL_STRING("Behouden", cfg.deviceName.c_str());

  // Export & import preserve wifi_tx_power.
  cfg.wifiTxPower = 13;
  std::string exported;
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, exported));
  DeviceConfig dst;
  initDefaultConfig(dst, "87654321");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(exported, dst, err));
  TEST_ASSERT_EQUAL_UINT8(13, dst.wifiTxPower);
}

void test_strict_validation_is_atomic_and_checks_port_interval_timeout() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.deviceName = "Ongewijzigd";
  cfg.apiPort = 443;
  cfg.intervalSec = 900;
  cfg.timeoutSec = 15;
  std::string err;

  // First field (device_name) is valid, second field (onewire_pin) is invalid:
  // cfg MUST remain completely unchanged.
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"device_name":"HalfWay","onewire_pin":7})", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("Ongewijzigd", cfg.deviceName.c_str());

  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"api_port":0})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"api_port":70000})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"interval_sec":5})", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"timeout_sec":120})", cfg, true, err));
  TEST_ASSERT_EQUAL_UINT16(443, cfg.apiPort);
  TEST_ASSERT_EQUAL_UINT32(900, cfg.intervalSec);
  TEST_ASSERT_EQUAL_UINT16(15, cfg.timeoutSec);

  // Import must reject fractional floats for integer fields.
  TEST_ASSERT_FALSE(deserializeConfigImportJson(R"({"config_version":1,"onewire_pin":13.5})", cfg, err));
  TEST_ASSERT_FALSE(deserializeConfigImportJson(R"({"config_version":1,"api_port":443.2})", cfg, err));
  TEST_ASSERT_FALSE(deserializeConfigJson(R"({"ota_check_days":"abc"})", cfg, true, err));
}

void test_buffer_setting_is_off_by_default_and_backward_compatible() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  TEST_ASSERT_FALSE(cfg.bufferEnabled);
  std::string err;
  // Configuration file written by OTN-1.5.2 or older
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"device_name":"Oud"})", cfg, true, err, false));
  TEST_ASSERT_FALSE(cfg.bufferEnabled);
  TEST_ASSERT_TRUE(deserializeConfigJson(R"({"buffer_enabled":true})", cfg, true, err));
  TEST_ASSERT_TRUE(cfg.bufferEnabled);
  std::string exported;
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, exported));
  DeviceConfig imported;
  initDefaultConfig(imported, "1");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(exported, imported, err));
  TEST_ASSERT_TRUE(imported.bufferEnabled);
  TEST_ASSERT_FALSE(deserializeConfigImportJson(R"({"config_version":1,"buffer_enabled":1})", imported, err));
}

void test_wifi_fields_are_checked_by_length_in_bytes() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  std::string err;
  const auto set = [&](const std::string& ssid, const std::string& pwd) {
    DeviceConfig c = cfg;
    return deserializeConfigJson("{\"wifi_ssid\":\"" + ssid + "\",\"wifi_password\":\"" + pwd + "\"}", c, true, err);
  };
  TEST_ASSERT_TRUE(set(std::string(32, 'a'), "12345678"));
  TEST_ASSERT_FALSE(set(std::string(33, 'a'), "12345678"));
  TEST_ASSERT_FALSE(set("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9"
                        "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", "12345678"));
  TEST_ASSERT_FALSE(set("Thuis", "1234567"));
  TEST_ASSERT_TRUE(set("Open netwerk", ""));
  TEST_ASSERT_TRUE(set(" Spatie ", "p@ss' <w>rd"));
  // Settings that an older version stored stay editable
  cfg.wifiPassword = "kort";
  cfg.wifiSsid = "Oud";
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"wifi_ssid\":\"Oud\",\"interval_sec\":60}", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("kort", cfg.wifiPassword.c_str());
}

void test_external_dns_settings() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  std::string err;
  // An old configuration without these fields keeps using the router
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"device_name\":\"x\"}", cfg, false, err, false));
  TEST_ASSERT_FALSE(cfg.dnsExternal);
  TEST_ASSERT_EQUAL_STRING("9.9.9.9", cfg.dnsServer1.c_str());
  TEST_ASSERT_TRUE(deserializeConfigJson(
      "{\"dns_external\":true,\"dns_server_1\":\"1.1.1.1\",\"dns_server_2\":\"\"}", cfg, true, err));
  TEST_ASSERT_TRUE(cfg.dnsExternal);
  TEST_ASSERT_EQUAL_STRING("1.1.1.1", cfg.dnsServer1.c_str());
  TEST_ASSERT_EQUAL_STRING("", cfg.dnsServer2.c_str());
  for (const char* bad : {"dns.quad9.net", "9.9.9", "9.9.9.256", "0.0.0.0", "9.9.9.9.9", ""}) {
    TEST_ASSERT_FALSE(deserializeConfigJson(std::string("{\"dns_server_1\":\"") + bad + "\"}", cfg, true, err));
  }
  std::string json;
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, json));
  DeviceConfig copy;
  initDefaultConfig(copy, "2");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(json, copy, err));
  TEST_ASSERT_TRUE(copy.dnsExternal);
  TEST_ASSERT_EQUAL_STRING("1.1.1.1", copy.dnsServer1.c_str());
}

void test_mdns_setting() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  std::string err;
  // An old configuration without this field gets the default: on
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"device_name\":\"x\"}", cfg, false, err, false));
  TEST_ASSERT_TRUE(cfg.mdnsEnabled);
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"mdns_enabled\":false}", cfg, true, err));
  TEST_ASSERT_FALSE(cfg.mdnsEnabled);
  // Another change leaves it alone, and export and import keep it
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"device_name\":\"y\"}", cfg, true, err));
  TEST_ASSERT_FALSE(cfg.mdnsEnabled);
  std::string json;
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, json));
  DeviceConfig copy;
  initDefaultConfig(copy, "2");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(json, copy, err));
  TEST_ASSERT_FALSE(copy.mdnsEnabled);
}

void test_optional_extras_are_off_by_default() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  std::string err;
  // Also after an update from a version without these fields
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"device_name\":\"x\",\"mdns_enabled\":true}", cfg, false, err, false));
  TEST_ASSERT_FALSE(cfg.readingApiEnabled);
  TEST_ASSERT_FALSE(cfg.limitsEnabled);
  TEST_ASSERT_EQUAL_FLOAT(5.0f, cfg.limitMinC);
  TEST_ASSERT_EQUAL_FLOAT(40.0f, cfg.limitMaxC);
  TEST_ASSERT_TRUE(deserializeConfigJson(
      "{\"reading_api_enabled\":true,\"limits_enabled\":true,\"limit_min_c\":-2.5,\"limit_max_c\":30}", cfg, true, err));
  for (const char* bad : {"{\"limit_min_c\":29}", "{\"limit_max_c\":-3}", "{\"limit_max_c\":86}",
                          "{\"limit_min_c\":-41}", "{\"limit_min_c\":\"koud\"}"}) {
    TEST_ASSERT_FALSE(deserializeConfigJson(bad, cfg, true, err));
    TEST_ASSERT_EQUAL_FLOAT(-2.5f, cfg.limitMinC);
  }
  std::string json;
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, json));
  DeviceConfig copy;
  initDefaultConfig(copy, "2");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(json, copy, err));
  TEST_ASSERT_TRUE(copy.readingApiEnabled);
  TEST_ASSERT_TRUE(copy.limitsEnabled);
  TEST_ASSERT_EQUAL_FLOAT(-2.5f, copy.limitMinC);
  TEST_ASSERT_EQUAL_FLOAT(30.0f, copy.limitMaxC);
  // A damaged file does not stop the device
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"limit_min_c\":50,\"limit_max_c\":10}", copy, false, err, false));
  TEST_ASSERT_EQUAL_FLOAT(5.0f, copy.limitMinC);
}

void test_too_long_secrets_are_refused_instead_of_cut_off() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  std::string err;
  TEST_ASSERT_FALSE(deserializeConfigJson("{\"admin_password\":\"" + std::string(65, 'a') + "\"}", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson("{\"admin_password\":\"kort\"}", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson("{\"api_key\":\"" + std::string(129, 'a') + "\"}", cfg, true, err));
  TEST_ASSERT_TRUE(cfg.adminPassword.empty());
}

void test_spare_wifi_and_portal_options() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"device_name\":\"x\",\"wifi_ssid\":\"Thuis\"}", cfg, false, err, false));
  TEST_ASSERT_FALSE(cfg.wifi2Enabled);
  TEST_ASSERT_FALSE(cfg.healthEnabled);
  TEST_ASSERT_FALSE(cfg.portalUpdatesEnabled);

  TEST_ASSERT_FALSE(deserializeConfigJson("{\"wifi2_enabled\":true}", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson("{\"wifi2_ssid\":\"R\",\"wifi2_password\":\"kort\"}", cfg, true, err));
  TEST_ASSERT_FALSE(deserializeConfigJson("{\"wifi2_ssid\":\"" + std::string(33, 'a') + "\"}", cfg, true, err));
  TEST_ASSERT_TRUE(deserializeConfigJson(
      "{\"wifi2_enabled\":true,\"wifi2_ssid\":\"Reserve\",\"wifi2_password\":\"reserve-geheim\","
      "\"health_enabled\":true,\"portal_updates_enabled\":true}", cfg, true, err));
  // An empty password keeps the stored one; both networks are independent
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"wifi2_ssid\":\"Reserve\",\"wifi2_password\":\"\"}", cfg, true, err));
  TEST_ASSERT_EQUAL_STRING("reserve-geheim", cfg.wifi2Password.c_str());
  TEST_ASSERT_EQUAL_STRING("Thuis", cfg.wifiSsid.c_str());
  TEST_ASSERT_TRUE(cfg.wifiPassword.empty());

  // The password is never shown or exported, and an import cannot change it
  std::string json;
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, json, false));
  TEST_ASSERT_TRUE(json.find("reserve-geheim") == std::string::npos);
  TEST_ASSERT_TRUE(json.find("\"wifi2_password_set\":true") != std::string::npos);
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, json));
  TEST_ASSERT_TRUE(json.find("wifi2_password") == std::string::npos);
  TEST_ASSERT_TRUE(json.find("reserve-geheim") == std::string::npos);
  TEST_ASSERT_TRUE(deserializeConfigImportJson(
      "{\"wifi2_ssid\":\"Reserve\",\"wifi2_password\":\"ingesmokkeld\",\"clear_wifi2_password\":true}", cfg, err));
  TEST_ASSERT_EQUAL_STRING("reserve-geheim", cfg.wifi2Password.c_str());
  DeviceConfig copy;
  initDefaultConfig(copy, "2");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(json, copy, err));
  TEST_ASSERT_TRUE(copy.wifi2Enabled);
  TEST_ASSERT_TRUE(copy.wifi2Password.empty());
  TEST_ASSERT_TRUE(copy.healthEnabled);
  TEST_ASSERT_TRUE(copy.portalUpdatesEnabled);

  // Storage keeps everything
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, json, true));
  TEST_ASSERT_TRUE(deserializeConfigJson(json, copy, false, err, false));
  TEST_ASSERT_EQUAL_STRING("reserve-geheim", copy.wifi2Password.c_str());
  // Another network never gets the old password; without a name there is no spare
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"wifi2_ssid\":\"Gasten\"}", cfg, true, err));
  TEST_ASSERT_TRUE(cfg.wifi2Password.empty());
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"wifi2_enabled\":false,\"wifi2_ssid\":\"\"}", cfg, true, err));
  TEST_ASSERT_FALSE(cfg.wifi2Enabled);
}

void test_largest_settings_still_fit() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, std::string(48, '9'));
  cfg.deviceName = std::string(64, 'n');
  cfg.wifiSsid = cfg.wifi2Ssid = std::string(32, 's');
  cfg.wifiPassword = cfg.wifi2Password = cfg.apPassword = std::string(63, 'p');
  cfg.apiHost = std::string(128, 'h');
  cfg.apiPath = "/" + std::string(127, 'q');
  cfg.apiKey = cfg.hmacSecret = std::string(128, 'k');
  cfg.adminUser = std::string(32, 'u');
  cfg.adminPassword = std::string(64, 'w');
  cfg.otaManifestUrl = "https://" + std::string(184, 'm');
  cfg.sensor2Id = std::string(16, 'A');
  cfg.ntpServer1 = cfg.ntpServer2 = std::string(64, 't');
  std::string json;
  TEST_ASSERT_TRUE(serializeConfigJson(cfg, json, true));
  TEST_ASSERT_LESS_OR_EQUAL(defaults::kMaxConfigFileBytes, json.size());
  TEST_ASSERT_TRUE(serializeConfigExportJson(cfg, json));
  printf("export max %zu\n", json.size());
  TEST_ASSERT_LESS_OR_EQUAL(defaults::kMaxImportBodyBytes, json.size());
}

void test_led_second_sensor_and_portal_settings() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "1");
  TEST_ASSERT_FALSE(cfg.ledEnabled);
  TEST_ASSERT_FALSE(cfg.portalConfigEnabled);
  TEST_ASSERT_TRUE(cfg.sensor2Id.empty());
  std::string err;
  TEST_ASSERT_TRUE(deserializeConfigJson(
      "{\"led_enabled\":true,\"portal_config_enabled\":true,\"sensor2_id\":\"28FF1234567890AB\"}", cfg, true, err));
  std::string json;
  serializeConfigExportJson(cfg, json);
  DeviceConfig copy;
  initDefaultConfig(copy, "2");
  TEST_ASSERT_TRUE(deserializeConfigImportJson(json, copy, err));
  TEST_ASSERT_TRUE(copy.ledEnabled && copy.portalConfigEnabled);
  TEST_ASSERT_EQUAL_STRING("28FF1234567890AB", copy.sensor2Id.c_str());

  for (const char* bad : {"{\"sensor2_id\":\"28ff1234567890ab\"}", "{\"sensor2_id\":\"28\"}", "{\"led_pin\":6}",
                          "{\"led_pin\":300}", "{\"led_pin\":13}", "{\"onewire_pin\":2}",
                          "{\"sensor_type\":\"bmp280\",\"i2c_sda_pin\":2}"}) {
    TEST_ASSERT_FALSE(deserializeConfigJson(bad, cfg, true, err));
  }
  // The pin only counts for the sensor in use, and not at all while the LED is off
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"led_enabled\":false,\"onewire_pin\":2}", cfg, true, err));
  TEST_ASSERT_FALSE(isLedPinFree(cfg));
  // A damaged file on flash never leads to a refused configuration
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"led_enabled\":true,\"led_pin\":6,\"sensor2_id\":\"x\"}", cfg, false, err, false));
  TEST_ASSERT_FALSE(cfg.ledEnabled);
  TEST_ASSERT_TRUE(cfg.sensor2Id.empty());
  TEST_ASSERT_TRUE(deserializeConfigJson("{\"sensor2_id\":\"\"}", cfg, true, err));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_secrets_are_masked_when_include_secrets_false);
  RUN_TEST(test_preserve_secrets_on_partial_update);
  RUN_TEST(test_reject_invalid_host_with_scheme);
  RUN_TEST(test_interval_clamped_and_host_required);
  RUN_TEST(test_sensor_type_validation);
  RUN_TEST(test_ota_check_days_range_and_defaults);
  RUN_TEST(test_gpio_pin_whitelists_and_sda_scl);
  RUN_TEST(test_wifi_ssid_change_and_clear_password_buttons);
  RUN_TEST(test_hmac_secret_and_auth_mode);
  RUN_TEST(test_legacy_config_load_preserves_settings_and_fixes_bad_pin);
  RUN_TEST(test_ap_password_flash_only_never_in_public_json);
  RUN_TEST(test_export_never_contains_secrets_and_import_preserves_them);
  RUN_TEST(test_import_rejects_bad_json_future_version_and_wrong_types);
  RUN_TEST(test_calibration_offsets_validation_and_legacy_defaults);
  RUN_TEST(test_wifi_tx_power_validation_and_export_import);
  RUN_TEST(test_strict_validation_is_atomic_and_checks_port_interval_timeout);
  RUN_TEST(test_buffer_setting_is_off_by_default_and_backward_compatible);
  RUN_TEST(test_wifi_fields_are_checked_by_length_in_bytes);
  RUN_TEST(test_external_dns_settings);
  RUN_TEST(test_mdns_setting);
  RUN_TEST(test_optional_extras_are_off_by_default);
  RUN_TEST(test_too_long_secrets_are_refused_instead_of_cut_off);
  RUN_TEST(test_spare_wifi_and_portal_options);
  RUN_TEST(test_largest_settings_still_fit);
  RUN_TEST(test_led_second_sensor_and_portal_settings);
  return UNITY_END();
}
