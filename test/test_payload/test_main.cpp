#include <ArduinoJson.h>
#include <unity.h>

#include "telemetry/payload_builder.h"

using namespace otn;

void test_compat_v1_payload_includes_portal_fields_and_runtime_meta() {
  CompatMeasurement m;
  m.deviceId = "12345678";
  m.softwareVersion = "OTN-1.3.1";
  m.temperatureC = 25.00f;  // Explicitly verify 25.00 C is formatted and valid
  m.loopSamples = 33407351;
  m.minLoopMicros = 26;
  m.maxLoopMicros = 1765;
  m.intervalMs = 900000;
  m.rssiDbm = -87;
  m.localIp = "192.168.1.42";
  m.wifiSsid = "Mijn \"WiFi\" Netwerk";
  m.uptimeSec = 4294967296ULL + 123ULL;  // > 32-bit seconds overflow safety check

  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));

  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_STRING("12345678", doc["chip_id"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("12345678", doc["esp8266id"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("OTN-1.3.1", doc["software_version"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("192.168.1.42", doc["local_ip"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("Mijn \"WiFi\" Netwerk", doc["wifi_ssid"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT64(4294967296ULL + 123ULL, doc["uptime_s"].as<uint64_t>());

  JsonArray arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(6, arr.size());
  TEST_ASSERT_EQUAL_STRING("DS18B20_temperature", arr[0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("25.00", arr[0]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("samples", arr[1]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("33407351", arr[1]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("signal", arr[5]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("-87", arr[5]["value"].as<const char*>());
}

void test_sensor_header_normalizes_all_hardware_prefixes() {
  TEST_ASSERT_EQUAL_STRING("sensor-12345678", formatCompatSensorHeader("12345678").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-12345678", formatCompatSensorHeader("esp8266-12345678").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-99887766", formatCompatSensorHeader("esp32-99887766").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-55443322", formatCompatSensorHeader("esp32-s3-55443322").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-55443322", formatCompatSensorHeader("esp32s3-55443322").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-77889900", formatCompatSensorHeader("ESP32-WROOM-32-77889900").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-11223344", formatCompatSensorHeader("otn-11223344").c_str());
  TEST_ASSERT_EQUAL_STRING("sensor-11223344", formatCompatSensorHeader("sensor-11223344").c_str());

  // Strip invalid chars and enforce <= 64 char total header length
  const std::string longId = "esp32-s3-" + std::string(80, 'A');
  const std::string hdr = formatCompatSensorHeader(longId);
  TEST_ASSERT_TRUE(hdr.size() <= 64);
  TEST_ASSERT_TRUE(hdr.rfind("sensor-", 0) == 0);
  TEST_ASSERT_EQUAL_STRING("sensor-AB_12-cd", formatCompatSensorHeader("AB_12-cd!@#").c_str());
}

void test_dht22_payload_uses_temperature_and_humidity() {
  CompatMeasurement m;
  m.deviceId = "esp32-12345678";
  m.softwareVersion = "OTN-1.3.1";
  m.sensorType = "dht22";
  m.temperatureC = 21.5f;
  m.hasHumidity = true;
  m.humidityPct = 48.2f;
  m.loopSamples = 1000;
  m.minLoopMicros = 20;
  m.maxLoopMicros = 500;
  m.intervalMs = 900000;
  m.rssiDbm = -70;
  m.localIp = "10.0.0.12";
  m.wifiSsid = "Kantoor";
  m.uptimeSec = 3600;

  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_STRING("12345678", doc["chip_id"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("10.0.0.12", doc["local_ip"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT64(3600, doc["uptime_s"].as<uint64_t>());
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
  m.softwareVersion = "OTN-1.3.1";
  m.sensorType = "bmp280";
  m.temperatureC = 19.25f;
  m.hasPressure = true;
  m.pressurePa = 101325.0f;
  m.loopSamples = 1000;
  m.minLoopMicros = 20;
  m.maxLoopMicros = 500;
  m.intervalMs = 900000;
  m.rssiDbm = -68;
  m.localIp = "";
  m.wifiSsid = "";
  m.uptimeSec = 0;

  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_STRING("", doc["local_ip"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT64(0, doc["uptime_s"].as<uint64_t>());
  JsonArray arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(8, arr.size());
  TEST_ASSERT_EQUAL_STRING("BMP280_temperature", arr[0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("19.25", arr[0]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("temperature", arr[1]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("BMP280_pressure", arr[2]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("101325", arr[2]["value"].as<const char*>());

  // BME280: the humidity is added, the rest stays the same
  m.hasHumidity = true;
  m.humidityPct = 48.2f;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(9, arr.size());
  TEST_ASSERT_EQUAL_STRING("BMP280_pressure", arr[2]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("humidity", arr[3]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("48.2", arr[3]["value"].as<const char*>());
}

void test_measured_at_only_with_offline_buffer() {
  CompatMeasurement m;
  m.deviceId = "1";
  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  TEST_ASSERT_TRUE(json.find("measured_at") == std::string::npos);  // Same payload as OTN-1.5.2
  TEST_ASSERT_TRUE(json.find("buffered") == std::string::npos);

  m.measuredAtEpoch = 1800000000UL;
  m.buffered = true;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_UINT32(1800000000UL, doc["measured_at"].as<uint32_t>());
  TEST_ASSERT_TRUE(doc["buffered"].as<bool>());
  // Diagnostics of the moment of sending do not belong to an older measurement.
  JsonArray arr = doc["sensordatavalues"].as<JsonArray>();
  TEST_ASSERT_EQUAL_INT(2, arr.size());
  TEST_ASSERT_EQUAL_STRING("DS18B20_temperature", arr[0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("interval", arr[1]["value_type"].as<const char*>());
}

void test_health_and_update_only_when_enabled() {
  CompatMeasurement m;
  m.deviceId = "1";
  std::string plain;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, plain));
  m.health.freeHeap = 1;  // Filled in, but not enabled
  m.update.version = "OTN-9.0.0";
  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  TEST_ASSERT_EQUAL_STRING(plain.c_str(), json.c_str());
  TEST_ASSERT_TRUE(json.find("health") == std::string::npos);

  m.health.enabled = true;
  m.health.resetReason = "PANIC";
  m.health.sensorStatus = "ok";
  m.health.wifiDisconnects = 4;
  m.update.enabled = true;
  m.update.channel = "beta";
  m.update.status = "failed";
  m.update.error = "not_newer";
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_INT(1, doc["health"]["free_heap"].as<int>());
  TEST_ASSERT_EQUAL_INT(4, doc["health"]["wifi_disconnects"].as<int>());
  TEST_ASSERT_EQUAL_STRING("PANIC", doc["health"]["reset_reason"].as<const char*>());
  TEST_ASSERT_FALSE(doc["health"]["wifi_spare"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("not_newer", doc["update"]["error"].as<const char*>());
  TEST_ASSERT_TRUE(doc["update"]["id"].isNull());
}

void test_sign_of_life_without_measurement_has_no_temperature() {
  for (const char* type : {"ds18b20", "dht22", "bmp280"}) {
    CompatMeasurement m;
    m.deviceId = "1";
    m.sensorType = type;
    m.hasTemperature = false;
    std::string json;
    TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
    JsonDocument doc;
    TEST_ASSERT_FALSE(deserializeJson(doc, json));
    TEST_ASSERT_EQUAL_INT(2, doc["sensordatavalues"].size());
    TEST_ASSERT_EQUAL_STRING("interval", doc["sensordatavalues"][0]["value_type"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("signal", doc["sensordatavalues"][1]["value_type"].as<const char*>());
  }
}

void test_second_sensor_and_settings_report() {
  CompatMeasurement m;
  m.deviceId = "1";
  std::string json;
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  for (const char* absent : {"temperature_2", "config", "restart", "sensor2_status"}) {
    TEST_ASSERT_TRUE(json.find(absent) == std::string::npos);
  }
  m.temperatureC = 19.25f;
  m.hasTemperature2 = true;
  m.temperature2C = -4.5f;
  m.health.enabled = true;
  m.health.sensor2Status = "ok";
  m.config.enabled = true;
  m.config.intervalSec = 600;
  m.config.status = "applied";
  m.config.id = "23";
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_STRING("DS18B20_temperature", doc["sensordatavalues"][0]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("19.25", doc["sensordatavalues"][0]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("temperature_2", doc["sensordatavalues"][1]["value_type"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("-4.50", doc["sensordatavalues"][1]["value"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("ok", doc["health"]["sensor2_status"].as<const char*>());
  TEST_ASSERT_TRUE(json.find("limit") == std::string::npos);
  TEST_ASSERT_TRUE(doc["config"]["error"].isNull());
  TEST_ASSERT_TRUE(doc["restart"].isNull());
  m.config.restartId = "24";
  TEST_ASSERT_TRUE(buildCompatV1Payload(m, json));
  TEST_ASSERT_TRUE(json.find("\"restart\":{\"id\":\"24\",\"status\":\"done\"}") != std::string::npos);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_compat_v1_payload_includes_portal_fields_and_runtime_meta);
  RUN_TEST(test_sensor_header_normalizes_all_hardware_prefixes);
  RUN_TEST(test_dht22_payload_uses_temperature_and_humidity);
  RUN_TEST(test_bmp280_payload_includes_compat_temperature_and_pressure);
  RUN_TEST(test_measured_at_only_with_offline_buffer);
  RUN_TEST(test_health_and_update_only_when_enabled);
  RUN_TEST(test_sign_of_life_without_measurement_has_no_temperature);
  RUN_TEST(test_second_sensor_and_settings_report);
  return UNITY_END();
}
