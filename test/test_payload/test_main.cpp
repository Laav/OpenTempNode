#include <ArduinoJson.h>
#include <unity.h>

#include "telemetry/payload_builder.h"

using namespace otn;

void test_compat_v1_payload_matches_legacy_schema() {
  CompatMeasurement m;
  m.deviceId = "12345678";
  m.softwareVersion = "OTN-1.0.0";
  m.temperatureC = 11.44f;
  m.loopSamples = 33407351;
  m.minLoopMicros = 26;
  m.maxLoopMicros = 1765;
  m.intervalMs = 900000;
  m.rssiDbm = -87;

  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));

  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_STRING("12345678", doc["esp8266id"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("OTN-1.0.0", doc["software_version"].as<const char*>());

  JsonArray arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(6, arr.size());
  TEST_ASSERT_EQUAL_STRING("DS18B20_temperature", arr[0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("11.44", arr[0]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("samples", arr[1]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("33407351", arr[1]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("signal", arr[5]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("-87", arr[5]["value"].as<const char*>());
}

void test_sensor_header_avoids_double_prefix() {
  TEST_ASSERT_EQUAL_STRING("esp8266-12345678", formatCompatSensorHeader("12345678").c_str());
  TEST_ASSERT_EQUAL_STRING("esp8266-12345678", formatCompatSensorHeader("esp8266-12345678").c_str());
  TEST_ASSERT_EQUAL_STRING("esp32-99887766", formatCompatSensorHeader("esp32-99887766").c_str());
}

void test_dht22_payload_uses_temperature_and_humidity() {
  CompatMeasurement m;
  m.deviceId = "12345678";
  m.softwareVersion = "OTN-1.0.0";
  m.sensorType = "dht22";
  m.temperatureC = 21.5f;
  m.hasHumidity = true;
  m.humidityPct = 48.2f;
  m.loopSamples = 1000;
  m.minLoopMicros = 20;
  m.maxLoopMicros = 500;
  m.intervalMs = 900000;
  m.rssiDbm = -70;

  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  JsonArray arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(7, arr.size());
  TEST_ASSERT_EQUAL_STRING("temperature", arr[0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("21.50", arr[0]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("humidity", arr[1]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("48.2", arr[1]["value"].as<const char*>());
}

void test_bmp280_payload_includes_compat_temperature_and_pressure() {
  CompatMeasurement m;
  m.deviceId = "12345678";
  m.softwareVersion = "OTN-1.1.0";
  m.sensorType = "bmp280";
  m.temperatureC = 19.25f;
  m.hasPressure = true;
  m.pressurePa = 101325.0f;
  m.loopSamples = 1000;
  m.minLoopMicros = 20;
  m.maxLoopMicros = 500;
  m.intervalMs = 900000;
  m.rssiDbm = -68;

  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  JsonArray arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(8, arr.size());
  TEST_ASSERT_EQUAL_STRING("BMP280_temperature", arr[0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("19.25", arr[0]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("temperature", arr[1]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("BMP280_pressure", arr[2]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("101325", arr[2]["value"].as<const char*>());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_compat_v1_payload_matches_legacy_schema);
  RUN_TEST(test_sensor_header_avoids_double_prefix);
  RUN_TEST(test_dht22_payload_uses_temperature_and_humidity);
  RUN_TEST(test_bmp280_payload_includes_compat_temperature_and_pressure);
  return UNITY_END();
}
