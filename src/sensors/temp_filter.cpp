#include "sensors/temp_filter.h"

#include <cmath>

namespace otn {

SensorType parseSensorType(const std::string& name) {
  return (name == "dht22" || name == "DHT22") ? SensorType::Dht22 : SensorType::Ds18b20;
}

const char* sensorTypeToString(SensorType type) {
  return (type == SensorType::Dht22) ? "dht22" : "ds18b20";
}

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
  if (!hasPreviousValidReading && tempMilliC == 85000L) {
    return TempSensorStatus::PowerOnResetValue;
  }
  return TempSensorStatus::Ok;
}

TempSensorStatus validateDht22(float tempC, float humidityPct) {
  if (std::isnan(tempC) || std::isnan(humidityPct) ||
      std::isinf(tempC) || std::isinf(humidityPct)) {
    return TempSensorStatus::InvalidValue;
  }
  if (tempC < kDht22MinC || tempC > kDht22MaxC) {
    return TempSensorStatus::InvalidValue;
  }
  if (humidityPct < 0.0f || humidityPct > 100.0f) {
    return TempSensorStatus::InvalidValue;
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

void recordDht22Result(TempStats& stats, TempSensorStatus status, float tempC, float humidityPct,
                       uint32_t uptimeSec, uint32_t epochSec) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }

  stats.currentC = tempC;
  if (!stats.hasValidReading) {
    stats.hasValidReading = true;
    stats.minC = tempC;
    stats.maxC = tempC;
  } else {
    if (tempC < stats.minC) stats.minC = tempC;
    if (tempC > stats.maxC) stats.maxC = tempC;
  }

  stats.humidityPct = humidityPct;
  if (!stats.hasHumidity) {
    stats.hasHumidity = true;
    stats.humidityMinPct = humidityPct;
    stats.humidityMaxPct = humidityPct;
  } else {
    if (humidityPct < stats.humidityMinPct) stats.humidityMinPct = humidityPct;
    if (humidityPct > stats.humidityMaxPct) stats.humidityMaxPct = humidityPct;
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
