#pragma once

#include <cstdint>
#include <string>

namespace otn {

enum class SensorType : uint8_t {
  Ds18b20 = 0,
  Dht22 = 1,
};

enum class TempSensorStatus : uint8_t {
  Uninitialized = 0,
  Ok = 1,
  NotFound = 2,
  CrcError = 3,
  InvalidValue = 4,
  PowerOnResetValue = 5,
};

struct TempStats {
  bool hasValidReading = false;
  float currentC = 0.0f;
  float minC = 0.0f;
  float maxC = 0.0f;

  // Humidity metrics (populated for DHT22; unused for DS18B20)
  bool hasHumidity = false;
  float humidityPct = 0.0f;
  float humidityMinPct = 0.0f;
  float humidityMaxPct = 0.0f;

  uint32_t validReadCount = 0;
  uint32_t errorCount = 0;
  uint32_t lastValidEpoch = 0;
  uint32_t lastValidUptimeSec = 0;
  TempSensorStatus status = TempSensorStatus::Uninitialized;
};

// DS18B20 operational range is -55.0 °C to +125.0 °C.
constexpr float kDs18b20MinC = -55.0f;
constexpr float kDs18b20MaxC = 125.0f;

// DHT22 (AM2302) operational range is -40.0 °C to +80.0 °C, 0% to 100% RH.
constexpr float kDht22MinC = -40.0f;
constexpr float kDht22MaxC = 80.0f;

SensorType parseSensorType(const std::string& name);
const char* sensorTypeToString(SensorType type);

// Validates a raw DS18B20 reading (in milli-degrees Celsius as returned by OneWireNg).
TempSensorStatus validateDs18b20MilliC(long tempMilliC, bool hasPreviousValidReading);

// Validates a DHT22 temperature + humidity reading.
TempSensorStatus validateDht22(float tempC, float humidityPct);

// Applies a DS18B20 reading or error outcome to TempStats.
void recordTempResult(TempStats& stats, TempSensorStatus status, long tempMilliC,
                      uint32_t uptimeSec, uint32_t epochSec);

// Applies a DHT22 reading or error outcome to TempStats.
void recordDht22Result(TempStats& stats, TempSensorStatus status, float tempC, float humidityPct,
                       uint32_t uptimeSec, uint32_t epochSec);

const char* tempStatusToString(TempSensorStatus status);

}  // namespace otn
