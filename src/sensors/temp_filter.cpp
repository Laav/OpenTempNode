#include "sensors/temp_filter.h"

namespace otn {

TempSensorStatus validateDs18b20MilliC(long tempMilliC, bool hasPreviousValidReading) {
  // Exact -127.000 °C or out-of-range indicates disconnected / shorted sensor.
  if (tempMilliC <= -126900L) {
    return TempSensorStatus::InvalidValue;
  }
  if (tempMilliC < static_cast<long>(kDs18b20MinC * 1000.0f) ||
      tempMilliC > static_cast<long>(kDs18b20MaxC * 1000.0f)) {
    return TempSensorStatus::InvalidValue;
  }
  // DS18B20 scratchpad initializes to 85.000 °C on power-on reset.
  // Reject 85.0 °C until at least one real reading has succeeded (or if jumping directly from much lower).
  if (!hasPreviousValidReading && tempMilliC == 85000L) {
    return TempSensorStatus::PowerOnResetValue;
  }
  return TempSensorStatus::Ok;
}

void recordTempResult(TempStats& stats, TempSensorStatus status, long tempMilliC,
                      uint32_t uptimeSec, uint32_t epochSec) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }

  const float c = static_cast<float>(tempMilliC) / 1000.0f;
  stats.currentC = c;
  if (!stats.hasValidReading) {
    stats.hasValidReading = true;
    stats.minC = c;
    stats.maxC = c;
  } else {
    if (c < stats.minC) stats.minC = c;
    if (c > stats.maxC) stats.maxC = c;
  }
  ++stats.validReadCount;
  stats.lastValidUptimeSec = uptimeSec;
  if (epochSec > 0) {
    stats.lastValidEpoch = epochSec;
  }
}

const char* tempStatusToString(TempSensorStatus status) {
  switch (status) {
    case TempSensorStatus::Ok: return "OK";
    case TempSensorStatus::NotFound: return "Sensor niet gevonden";
    case TempSensorStatus::CrcError: return "CRC-leesfout";
    case TempSensorStatus::InvalidValue: return "Ongeldige meetwaarde";
    case TempSensorStatus::PowerOnResetValue: return "Power-on reset waarde (85°C) genegeerd";
    default: return "Nog niet uitgelezen";
  }
}

}  // namespace otn
