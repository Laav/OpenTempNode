#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace otn {

enum class SensorType : uint8_t {
  Ds18b20 = 0,
  Dht22 = 1,
  Bmp280 = 2,
};

enum class TempSensorStatus : uint8_t {
  Uninitialized = 0,
  Ok = 1,
  NotFound = 2,
  CrcError = 3,
  InvalidValue = 4,
  PowerOnResetValue = 5,
};

// Fixed codes for the server
const char* tempStatusCode(TempSensorStatus status);

struct TempStats {
  bool hasValidReading = false;
  float rawCurrentC = 0.0f;
  float rawMinC = 0.0f;
  float rawMaxC = 0.0f;
  float currentC = 0.0f;
  float minC = 0.0f;
  float maxC = 0.0f;

  // Humidity metrics (DHT22 and BME280)
  bool hasHumidity = false;
  float rawHumidityPct = 0.0f;
  float rawHumidityMinPct = 0.0f;
  float rawHumidityMaxPct = 0.0f;
  float humidityPct = 0.0f;
  float humidityMinPct = 0.0f;
  float humidityMaxPct = 0.0f;

  // Pressure metrics in Pa (BMP280 / BME280)
  bool hasPressure = false;
  float rawPressurePa = 0.0f;
  float rawPressureMinPa = 0.0f;
  float rawPressureMaxPa = 0.0f;
  float pressurePa = 0.0f;
  float pressureMinPa = 0.0f;
  float pressureMaxPa = 0.0f;

  // Second DS18B20 on the same wire
  bool hasSecond = false;
  float secondC = 0.0f;
  TempSensorStatus secondStatus = TempSensorStatus::Uninitialized;

  uint32_t validReadCount = 0;
  uint32_t errorCount = 0;
  uint32_t lastValidEpoch = 0;
  uint32_t lastValidUptimeSec = 0;
  TempSensorStatus status = TempSensorStatus::Uninitialized;
};

constexpr float kDs18b20MinC = -55.0f;
constexpr float kDs18b20MaxC = 125.0f;
constexpr float kDht22MinC = -40.0f;
constexpr float kDht22MaxC = 80.0f;
constexpr float kBmp280MinC = -40.0f;
constexpr float kBmp280MaxC = 85.0f;
constexpr float kBmp280MinPa = 30000.0f;   // 300 hPa
constexpr float kBmp280MaxPa = 115000.0f;  // 1150 hPa

SensorType parseSensorType(const std::string& name);
const char* sensorTypeToString(SensorType type);

// Context-aware DS18B20 validation:
// Rejects 85.000 C (power-on-reset default) before the first valid read, AND after
// a previous valid read when it arrives unconfirmed with a >15 C jump (e.g. brownout reset).
// A confirmed retry reading 85 C (or gradual rise within 15 C) is accepted as valid.
TempSensorStatus validateDs18b20MilliC(long tempMilliC, bool hasPreviousValidReading,
                                       float previousValidC = 0.0f,
                                       bool confirmedAfterRetry = false);
TempSensorStatus validateDht22(float tempC, float humidityPct);
TempSensorStatus validateBmp280(float tempC, float pressurePa);

// Recomputes calibrated current/min/max values from stored raw readings after a calibration change.
void recalculateCalibratedStats(TempStats& stats, float tempOffsetC,
                                float humOffsetPct, float presOffsetHpa);

// Returns true when the last valid reading should be flagged as stale in status/UI.
bool isReadingStale(const TempStats& stats, uint32_t nowUptimeSec, uint32_t intervalSec);

void recordTempResult(TempStats& stats, TempSensorStatus status, long tempMilliC,
                      uint32_t uptimeSec, uint32_t epochSec, float tempOffsetC = 0.0f);
void recordDht22Result(TempStats& stats, TempSensorStatus status, float tempC, float humidityPct,
                       uint32_t uptimeSec, uint32_t epochSec,
                       float tempOffsetC = 0.0f, float humOffsetPct = 0.0f);
void recordBmp280Result(TempStats& stats, TempSensorStatus status, float tempC, float pressurePa,
                        uint32_t uptimeSec, uint32_t epochSec,
                        float tempOffsetC = 0.0f, float presOffsetHpa = 0.0f,
                        float humidityPct = NAN, float humOffsetPct = 0.0f);  // NAN: no humidity (BMP280)

const char* tempStatusToString(TempSensorStatus status);

}  // namespace otn
