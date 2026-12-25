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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_secrets_are_masked_when_include_secrets_false);
  RUN_TEST(test_preserve_secrets_on_partial_update);
  RUN_TEST(test_reject_invalid_host_with_scheme);
  RUN_TEST(test_interval_clamped_and_host_required);
  RUN_TEST(test_sensor_type_validation);
  RUN_TEST(test_ota_check_days_range_and_defaults);
  return UNITY_END();
}
