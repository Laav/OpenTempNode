#pragma once

#include <cstdint>
#include <string>

namespace otn {

struct CompatMeasurement {
  std::string deviceId;
  std::string softwareVersion;
  float temperatureC = 0.0f;
  uint32_t loopSamples = 0;
  uint32_t minLoopMicros = 0;
  uint32_t maxLoopMicros = 0;
  uint32_t intervalMs = 900000;
  int32_t rssiDbm = 0;
};

// Builds the Sensor.Community v1 compatible JSON payload expected by legacy
// PHP ingest endpoints.
bool buildCompatV1Payload(const CompatMeasurement& m, std::string& outJson);

// Formats X-Sensor header value without double-prefixing if deviceId already
// begins with "esp8266-" or "esp32-".
std::string formatCompatSensorHeader(const std::string& deviceId);

}  // namespace otn
