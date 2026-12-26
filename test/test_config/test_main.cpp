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
  // ESP8266: reject flash (6-11), UART (1,3), GPIO16; allow D7 (13), D2 (4), D1 (5)
  TEST_ASSERT_TRUE(isValidGpioPin(13, PinProfile::Esp8266));
  TEST_ASSERT_TRUE(isValidGpioPin(4, PinProfile::Esp8266));
  TEST_ASSERT_FALSE(isValidGpioPin(6, PinProfile::Esp8266));
  TEST_ASSERT_FALSE(isValidGpioPin(11, PinProfile::Esp8266));
  TEST_ASSERT_FALSE(isValidGpioPin(1, PinProfile::Esp8266));
  TEST_ASSERT_FALSE(isValidGpioPin(16, PinProfile::Esp8266));

  // ESP32: reject flash (6-11) and input-only (34-39)
  TEST_ASSERT_TRUE(isValidGpioPin(32, PinProfile::Esp32));
  TEST_ASSERT_FALSE(isValidGpioPin(7, PinProfile::Esp32));
  TEST_ASSERT_FALSE(isValidGpioPin(34, PinProfile::Esp32));

  // ESP32-S3: reject native USB (19, 20) and PSRAM/flash (26-37)
  TEST_ASSERT_TRUE(isValidGpioPin(4, PinProfile::Esp32S3));
  TEST_ASSERT_FALSE(isValidGpioPin(19, PinProfile::Esp32S3));
  TEST_ASSERT_FALSE(isValidGpioPin(33, PinProfile::Esp32S3));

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
  return UNITY_END();
}
