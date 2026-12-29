#pragma once

#include <cstdint>
#include <string>

namespace otn {

// Optional: tells the server why a device falters (OTN-2.0)
struct HealthReport {
  bool enabled = false;
  uint32_t freeHeap = 0;
  uint32_t minFreeHeap = 0;  // Lowest since the restart
  uint32_t maxBlock = 0;     // Largest free block
  uint32_t minMaxBlock = 0;
  std::string resetReason;
  const char* sensorStatus = "";  // Fixed codes, see docs/portal-koppeling.md
  const char* sensor2Status = nullptr;  // Only with a second sensor
  uint32_t sensorErrors = 0;      // Counters since the restart
  uint32_t wifiDisconnects = 0;
  uint32_t sendFailures = 0;
  bool spareWifi = false;
};

// Optional: what became of an update the server asked for (OTN-2.0)
struct UpdateReport {
  bool enabled = false;
  std::string channel;
  const char* status = "";
  std::string version;
  std::string id;
  std::string error;
  std::string detail;
};

// Optional: the settings in use and what became of a request to change them (OTN-2.0)
struct ConfigReport {
  bool enabled = false;
  uint32_t intervalSec = 0;
  bool limitsEnabled = false;
  float limitMinC = 0.0f;
  float limitMaxC = 0.0f;
  const char* status = "";
  std::string id;
  std::string error;
  std::string detail;
  std::string restartId;  // Last restart carried out for the server
};

struct CompatMeasurement {
  std::string deviceId;
  std::string softwareVersion;
  std::string sensorType = "ds18b20";  // "ds18b20", "dht22", or "bmp280"
  bool hasTemperature = true;  // False: only a sign of life with the health report
  float temperatureC = 0.0f;
  bool hasTemperature2 = false;  // Second DS18B20
  float temperature2C = 0.0f;
  bool hasHumidity = false;
  float humidityPct = 0.0f;
  bool hasPressure = false;
  float pressurePa = 0.0f;
  uint32_t loopSamples = 0;
  uint32_t minLoopMicros = 0;
  uint32_t maxLoopMicros = 0;
  uint32_t intervalMs = 900000;
  int32_t rssiDbm = 0;
  // Runtime metadata included on every API upload (OTN-1.3.1+)
  std::string localIp;     // IPv4 string (e.g. "192.168.1.42"), "" if disconnected
  std::string wifiSsid;    // Connected WiFi SSID
  uint64_t uptimeSec = 0;  // Overflow-safe uptime in seconds
  // Offline buffer (OTN-1.5.3+). 0 = omit `measured_at`, which keeps the payload identical to 1.5.2.
  uint32_t measuredAtEpoch = 0;
  bool buffered = false;  // Late delivery: loop/RSSI diagnostics of that moment are unknown and omitted
  HealthReport health;
  UpdateReport update;
  ConfigReport config;
};

// Strips known hardware/portal prefixes (esp8266-, esp32-, esp32-s3-, otn-, sensor-, etc.),
// keeps only [a-zA-Z0-9_-], and clamps length to 57 chars so "sensor-<ID>" is <= 64 chars.
std::string normalizeDeviceId(const std::string& rawDeviceId);

// Builds the Sensor Portal / Sensor.Community v1 compatible JSON payload.
// Sends `chip_id` (matching <ID> in X-Sensor header), legacy `esp8266id` alias,
// `software_version`, `local_ip`, `wifi_ssid`, `uptime_s`, and `sensordatavalues`.
bool buildCompatV1Payload(const CompatMeasurement& m, std::string& outJson);

// Formats X-Sensor header value neutrally as "sensor-<ID>" (max 64 chars, [a-zA-Z0-9_-]),
// matching app_normalize_hostname() in Sensor Portal.
std::string formatCompatSensorHeader(const std::string& deviceId);

}  // namespace otn
