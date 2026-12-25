#include "sensors/temp_filter.h"

#include <cmath>

namespace otn {

SensorType parseSensorType(const std::string& name) {
  if (name == "dht22" || name == "DHT22") return SensorType::Dht22;
  if (name == "bmp280" || name == "BMP280") return SensorType::Bmp280;
  return SensorType::Ds18b20;
}

const char* sensorTypeToString(SensorType type) {
  switch (type) {
    case SensorType::Dht22: return "dht22";
    case SensorType::Bmp280: return "bmp280";
    default: return "ds18b20";
  }
}

TempSensorStatus validateDs18b20MilliC(long tempMilliC, bool hasPreviousValidReading) {
  if (tempMilliC <= -126900L) return TempSensorStatus::InvalidValue;
  if (tempMilliC < static_cast<long>(kDs18b20MinC * 1000.0f) ||
      tempMilliC > static_cast<long>(kDs18b20MaxC * 1000.0f)) {
    return TempSensorStatus::InvalidValue;
  }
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
  if (tempC < kDht22MinC || tempC > kDht22MaxC) return TempSensorStatus::InvalidValue;
  if (humidityPct < 0.0f || humidityPct > 100.0f) return TempSensorStatus::InvalidValue;
  return TempSensorStatus::Ok;
}

TempSensorStatus validateBmp280(float tempC, float pressurePa) {
  if (std::isnan(tempC) || std::isnan(pressurePa) ||
      std::isinf(tempC) || std::isinf(pressurePa)) {
    return TempSensorStatus::InvalidValue;
  }
  if (tempC < kBmp280MinC || tempC > kBmp280MaxC) return TempSensorStatus::InvalidValue;
  if (pressurePa < kBmp280MinPa || pressurePa > kBmp280MaxPa) return TempSensorStatus::InvalidValue;
  return TempSensorStatus::Ok;
}

static void recordCommonTemp(TempStats& stats, float c, uint32_t uptimeSec, uint32_t epochSec) {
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
  if (epochSec > 0) stats.lastValidEpoch = epochSec;
}

void recordTempResult(TempStats& stats, TempSensorStatus status, long tempMilliC,
                      uint32_t uptimeSec, uint32_t epochSec) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }
  recordCommonTemp(stats, static_cast<float>(tempMilliC) / 1000.0f, uptimeSec, epochSec);
}

void recordDht22Result(TempStats& stats, TempSensorStatus status, float tempC, float humidityPct,
                       uint32_t uptimeSec, uint32_t epochSec) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }
  recordCommonTemp(stats, tempC, uptimeSec, epochSec);
  stats.humidityPct = humidityPct;
  if (!stats.hasHumidity) {
    stats.hasHumidity = true;
    stats.humidityMinPct = humidityPct;
    stats.humidityMaxPct = humidityPct;
  } else {
    if (humidityPct < stats.humidityMinPct) stats.humidityMinPct = humidityPct;
    if (humidityPct > stats.humidityMaxPct) stats.humidityMaxPct = humidityPct;
  }
}

void recordBmp280Result(TempStats& stats, TempSensorStatus status, float tempC, float pressurePa,
                        uint32_t uptimeSec, uint32_t epochSec) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }
  recordCommonTemp(stats, tempC, uptimeSec, epochSec);
  stats.pressurePa = pressurePa;
  if (!stats.hasPressure) {
    stats.hasPressure = true;
    stats.pressureMinPa = pressurePa;
    stats.pressureMaxPa = pressurePa;
  } else {
    if (pressurePa < stats.pressureMinPa) stats.pressureMinPa = pressurePa;
    if (pressurePa > stats.pressureMaxPa) stats.pressureMaxPa = pressurePa;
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
