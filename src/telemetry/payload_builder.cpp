#include "telemetry/payload_builder.h"

#include <ArduinoJson.h>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace otn {

namespace {

bool startsWithIgnoreCase(const std::string& s, const char* prefix) {
  const size_t n = std::strlen(prefix);
  if (s.size() < n) return false;
  for (size_t i = 0; i < n; ++i) {
    if (std::tolower(static_cast<unsigned char>(s[i])) !=
        std::tolower(static_cast<unsigned char>(prefix[i]))) {
      return false;
    }
  }
  return true;
}

}  // namespace

std::string normalizeDeviceId(const std::string& rawDeviceId) {
  // Ordered longest-first so e.g. "esp32-s3-123" strips to "123" rather than "s3-123".
  static const char* const kPrefixes[] = {
      "esp32-wroom-32-", "esp32-wroom-", "esp32wroom32-", "esp32-s3-", "esp32-s2-",
      "esp32-c3-",       "esp32-c6-",    "esp32s3-",      "esp32s2-",  "esp32c3-",
      "esp32c6-",        "esp8266-",     "esp32-",        "sensor-",   "otn-",
  };

  size_t start = 0;
  size_t end = rawDeviceId.size();
  while (start < end && std::isspace(static_cast<unsigned char>(rawDeviceId[start]))) ++start;
  while (end > start && std::isspace(static_cast<unsigned char>(rawDeviceId[end - 1]))) --end;
  std::string s = rawDeviceId.substr(start, end - start);

  for (const char* p : kPrefixes) {
    if (startsWithIgnoreCase(s, p)) {
      const size_t plen = std::strlen(p);
      if (plen < s.size()) {
        s = s.substr(plen);
        break;
      }
    }
  }

  std::string clean;
  clean.reserve(s.size());
  for (char c : s) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (std::isalnum(uc) || c == '_' || c == '-') {
      clean.push_back(c);
      if (clean.size() >= 57) break;  // "sensor-" (7) + 57 = max 64 chars
    }
  }
  return clean;
}

bool buildCompatV1Payload(const CompatMeasurement& m, std::string& outJson) {
  const std::string chipId = normalizeDeviceId(m.deviceId);

  JsonDocument doc;
  doc["chip_id"] = chipId;
  doc["esp8266id"] = chipId;  // Legacy alias for older Sensor.Community v1 endpoints
  doc["software_version"] = m.softwareVersion;
  doc["local_ip"] = m.localIp;
  doc["wifi_ssid"] = m.wifiSsid;
  doc["uptime_s"] = m.uptimeSec;

  if (m.measuredAtEpoch > 0) {
    doc["measured_at"] = m.measuredAtEpoch;
    doc["buffered"] = m.buffered;
  }

  if (m.health.enabled) {
    const HealthReport& h = m.health;
    JsonObject o = doc["health"].to<JsonObject>();
    o["free_heap"] = h.freeHeap;
    o["min_free_heap"] = h.minFreeHeap;
    o["max_block"] = h.maxBlock;
    o["min_max_block"] = h.minMaxBlock;
    o["reset_reason"] = h.resetReason;
    o["sensor_status"] = h.sensorStatus;
    if (h.sensor2Status) o["sensor2_status"] = h.sensor2Status;
    o["sensor_errors"] = h.sensorErrors;
    o["wifi_disconnects"] = h.wifiDisconnects;
    o["wifi_spare"] = h.spareWifi;
    o["send_failures"] = h.sendFailures;
  }
  if (m.update.enabled) {
    const UpdateReport& u = m.update;
    JsonObject o = doc["update"].to<JsonObject>();
    o["channel"] = u.channel;
    o["status"] = u.status;
    if (!u.version.empty()) o["version"] = u.version;
    if (!u.id.empty()) o["id"] = u.id;
    if (!u.error.empty()) o["error"] = u.error;
    if (!u.detail.empty()) o["detail"] = u.detail;
  }

  if (m.config.enabled) {
    const ConfigReport& c = m.config;
    const auto tenth = [](float v) { return std::lround(v * 10.0f) / 10.0; };
    JsonObject o = doc["config"].to<JsonObject>();
    o["interval_s"] = c.intervalSec;
    o["limits_enabled"] = c.limitsEnabled;
    o["limit_min"] = tenth(c.limitMinC);
    o["limit_max"] = tenth(c.limitMaxC);
    o["status"] = c.status;
    if (!c.id.empty()) o["id"] = c.id;
    if (!c.error.empty()) o["error"] = c.error;
    if (!c.detail.empty()) o["detail"] = c.detail;
    if (!c.restartId.empty()) {
      JsonObject r = doc["restart"].to<JsonObject>();
      r["id"] = c.restartId;
      r["status"] = "done";
    }
  }

  JsonArray values = doc["sensordatavalues"].to<JsonArray>();

  auto addValue = [&](const char* type, const std::string& val) {
    JsonObject obj = values.add<JsonObject>();
    obj["value_type"] = type;
    obj["value"] = val;
  };

  char tempBuf[24];
  std::snprintf(tempBuf, sizeof(tempBuf), "%.2f", static_cast<double>(m.temperatureC));

  if (!m.hasTemperature) {
    // No made-up value: the server must not store a measurement
  } else if (m.sensorType == "dht22") {
    addValue("temperature", tempBuf);
    if (m.hasHumidity) {
      char humBuf[24];
      std::snprintf(humBuf, sizeof(humBuf), "%.1f", static_cast<double>(m.humidityPct));
      addValue("humidity", humBuf);
    }
  } else if (m.sensorType == "bmp280") {
    addValue("BMP280_temperature", tempBuf);
    addValue("temperature", tempBuf);  // Direct compatibility with legacy PHP checks
    if (m.hasPressure) {
      char presBuf[24];
      std::snprintf(presBuf, sizeof(presBuf), "%.0f", static_cast<double>(m.pressurePa));
      addValue("BMP280_pressure", presBuf);
    }
  } else {
    addValue("DS18B20_temperature", tempBuf);
    if (m.hasTemperature2) {
      std::snprintf(tempBuf, sizeof(tempBuf), "%.2f", static_cast<double>(m.temperature2C));
      addValue("temperature_2", tempBuf);
    }
  }
  if (!m.buffered && m.hasTemperature) {
    addValue("samples", std::to_string(m.loopSamples));
    addValue("min_micro", std::to_string(m.minLoopMicros));
    addValue("max_micro", std::to_string(m.maxLoopMicros));
  }
  addValue("interval", std::to_string(m.intervalMs));
  if (!m.buffered) addValue("signal", std::to_string(m.rssiDbm));

  outJson.clear();
  return serializeJson(doc, outJson) > 0;
}

std::string formatCompatSensorHeader(const std::string& deviceId) {
  return std::string("sensor-") + normalizeDeviceId(deviceId);
}

}  // namespace otn
