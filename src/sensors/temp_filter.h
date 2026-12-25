#pragma once

#include <cstdint>

namespace otn {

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
  uint32_t validReadCount = 0;
  uint32_t errorCount = 0;
  uint32_t lastValidEpoch = 0;
  uint32_t lastValidUptimeSec = 0;
  TempSensorStatus status = TempSensorStatus::Uninitialized;
};

// DS18B20 operational range is -55.0 °C to +125.0 °C.
constexpr float kDs18b20MinC = -55.0f;
constexpr float kDs18b20MaxC = 125.0f;

// Validates a raw DS18B20 reading (in milli-degrees Celsius as returned by OneWireNg).
// Rejects out-of-range, -127 °C disconnect, and power-on reset 85.0 °C on first reading.
TempSensorStatus validateDs18b20MilliC(long tempMilliC, bool hasPreviousValidReading);

// Applies a reading or error outcome to TempStats.
void recordTempResult(TempStats& stats, TempSensorStatus status, long tempMilliC,
                      uint32_t uptimeSec, uint32_t epochSec);

const char* tempStatusToString(TempSensorStatus status);

}  // namespace otn
