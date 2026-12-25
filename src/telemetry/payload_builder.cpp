#include "telemetry/payload_builder.h"

#include <ArduinoJson.h>
#include <cstdio>

namespace otn {

bool buildCompatV1Payload(const CompatMeasurement& m, std::string& outJson) {
  JsonDocument doc;
  doc["esp8266id"] = m.deviceId;
  doc["software_version"] = m.softwareVersion;

  JsonArray values = doc["sensordatavalues"].to<JsonArray>();

  auto addValue = [&](const char* type, const std::string& val) {
    JsonObject obj = values.add<JsonObject>();
    obj["value_type"] = type;
    obj["value"] = val;
  };

  char tempBuf[24];
  std::snprintf(tempBuf, sizeof(tempBuf), "%.2f", static_cast<double>(m.temperatureC));

  if (m.sensorType == "dht22") {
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
  }
  addValue("samples", std::to_string(m.loopSamples));
  addValue("min_micro", std::to_string(m.minLoopMicros));
  addValue("max_micro", std::to_string(m.maxLoopMicros));
  addValue("interval", std::to_string(m.intervalMs));
  addValue("signal", std::to_string(m.rssiDbm));

  outJson.clear();
  return serializeJson(doc, outJson) > 0;
}

std::string formatCompatSensorHeader(const std::string& deviceId) {
  if (deviceId.rfind("esp8266-", 0) == 0 || deviceId.rfind("esp32-", 0) == 0) {
    return deviceId;
  }
  return std::string("esp8266-") + deviceId;
}

}  // namespace otn
