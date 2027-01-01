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

TempSensorStatus validateDs18b20MilliC(long tempMilliC, bool hasPreviousValidReading,
                                       float previousValidC, bool confirmedAfterRetry) {
  if (tempMilliC <= -126900L) return TempSensorStatus::InvalidValue;
  if (tempMilliC < static_cast<long>(kDs18b20MinC * 1000.0f) ||
      tempMilliC > static_cast<long>(kDs18b20MaxC * 1000.0f)) {
    return TempSensorStatus::InvalidValue;
  }
  if (tempMilliC == 85000L) {
    if (!hasPreviousValidReading) {
      return confirmedAfterRetry ? TempSensorStatus::Ok : TempSensorStatus::PowerOnResetValue;
    }
    if (!confirmedAfterRetry && std::fabs(previousValidC - 85.0f) > 15.0f) {
      return TempSensorStatus::PowerOnResetValue;
    }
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

static float clampHumidity(float h) {
  if (h < 0.0f) return 0.0f;
  if (h > 100.0f) return 100.0f;
  return h;
}

static float clampPressurePa(float p) {
  if (p < kBmp280MinPa) return kBmp280MinPa;
  if (p > kBmp280MaxPa) return kBmp280MaxPa;
  return p;
}

void recalculateCalibratedStats(TempStats& stats, float tempOffsetC,
                                float humOffsetPct, float presOffsetHpa) {
  if (stats.hasValidReading) {
    stats.currentC = stats.rawCurrentC + tempOffsetC;
    stats.minC = stats.rawMinC + tempOffsetC;
    stats.maxC = stats.rawMaxC + tempOffsetC;
  }
  if (stats.hasHumidity) {
    stats.humidityPct = clampHumidity(stats.rawHumidityPct + humOffsetPct);
    stats.humidityMinPct = clampHumidity(stats.rawHumidityMinPct + humOffsetPct);
    stats.humidityMaxPct = clampHumidity(stats.rawHumidityMaxPct + humOffsetPct);
  }
  if (stats.hasPressure) {
    const float deltaPa = presOffsetHpa * 100.0f;
    stats.pressurePa = clampPressurePa(stats.rawPressurePa + deltaPa);
    stats.pressureMinPa = clampPressurePa(stats.rawPressureMinPa + deltaPa);
    stats.pressureMaxPa = clampPressurePa(stats.rawPressureMaxPa + deltaPa);
  }
}

bool isReadingStale(const TempStats& stats, uint32_t nowUptimeSec, uint32_t intervalSec) {
  if (!stats.hasValidReading) return false;
  if (stats.status != TempSensorStatus::Ok) return true;
  const uint32_t maxAgeSec = (intervalSec * 2UL > 1800UL) ? (intervalSec * 2UL) : 1800UL;
  const uint32_t ageSec = (nowUptimeSec >= stats.lastValidUptimeSec)
                              ? (nowUptimeSec - stats.lastValidUptimeSec)
                              : 0UL;
  return ageSec > maxAgeSec;
}

static void recordCommonTemp(TempStats& stats, float rawC, float offsetC,
                             uint32_t uptimeSec, uint32_t epochSec) {
  const float corrC = rawC + offsetC;
  stats.rawCurrentC = rawC;
  stats.currentC = corrC;
  if (!stats.hasValidReading) {
    stats.hasValidReading = true;
    stats.rawMinC = rawC;
    stats.rawMaxC = rawC;
    stats.minC = corrC;
    stats.maxC = corrC;
  } else {
    if (rawC < stats.rawMinC) stats.rawMinC = rawC;
    if (rawC > stats.rawMaxC) stats.rawMaxC = rawC;
    if (corrC < stats.minC) stats.minC = corrC;
    if (corrC > stats.maxC) stats.maxC = corrC;
  }
  ++stats.validReadCount;
  stats.lastValidUptimeSec = uptimeSec;
  if (epochSec > 0) stats.lastValidEpoch = epochSec;
}

void recordTempResult(TempStats& stats, TempSensorStatus status, long tempMilliC,
                      uint32_t uptimeSec, uint32_t epochSec, float tempOffsetC) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }
  recordCommonTemp(stats, static_cast<float>(tempMilliC) / 1000.0f, tempOffsetC, uptimeSec, epochSec);
}

static void recordHumidity(TempStats& stats, float humidityPct, float humOffsetPct) {
  const float corrHum = clampHumidity(humidityPct + humOffsetPct);
  stats.rawHumidityPct = humidityPct;
  stats.humidityPct = corrHum;
  if (!stats.hasHumidity) {
    stats.hasHumidity = true;
    stats.rawHumidityMinPct = humidityPct;
    stats.rawHumidityMaxPct = humidityPct;
    stats.humidityMinPct = corrHum;
    stats.humidityMaxPct = corrHum;
  } else {
    if (humidityPct < stats.rawHumidityMinPct) stats.rawHumidityMinPct = humidityPct;
    if (humidityPct > stats.rawHumidityMaxPct) stats.rawHumidityMaxPct = humidityPct;
    if (corrHum < stats.humidityMinPct) stats.humidityMinPct = corrHum;
    if (corrHum > stats.humidityMaxPct) stats.humidityMaxPct = corrHum;
  }
}

void recordDht22Result(TempStats& stats, TempSensorStatus status, float tempC, float humidityPct,
                       uint32_t uptimeSec, uint32_t epochSec,
                       float tempOffsetC, float humOffsetPct) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }
  recordCommonTemp(stats, tempC, tempOffsetC, uptimeSec, epochSec);
  recordHumidity(stats, humidityPct, humOffsetPct);
}

void recordBmp280Result(TempStats& stats, TempSensorStatus status, float tempC, float pressurePa,
                        uint32_t uptimeSec, uint32_t epochSec,
                        float tempOffsetC, float presOffsetHpa, float humidityPct, float humOffsetPct) {
  stats.status = status;
  if (status != TempSensorStatus::Ok) {
    ++stats.errorCount;
    return;
  }
  recordCommonTemp(stats, tempC, tempOffsetC, uptimeSec, epochSec);
  if (std::isnan(humidityPct)) {
    stats.hasHumidity = false;
  } else {
    recordHumidity(stats, humidityPct, humOffsetPct);
  }
  const float corrPa = clampPressurePa(pressurePa + (presOffsetHpa * 100.0f));
  stats.rawPressurePa = pressurePa;
  stats.pressurePa = corrPa;
  if (!stats.hasPressure) {
    stats.hasPressure = true;
    stats.rawPressureMinPa = pressurePa;
    stats.rawPressureMaxPa = pressurePa;
    stats.pressureMinPa = corrPa;
    stats.pressureMaxPa = corrPa;
  } else {
    if (pressurePa < stats.rawPressureMinPa) stats.rawPressureMinPa = pressurePa;
    if (pressurePa > stats.rawPressureMaxPa) stats.rawPressureMaxPa = pressurePa;
    if (corrPa < stats.pressureMinPa) stats.pressureMinPa = corrPa;
    if (corrPa > stats.pressureMaxPa) stats.pressureMaxPa = corrPa;
  }
}

const char* tempStatusCode(TempSensorStatus status) {
  switch (status) {
    case TempSensorStatus::Ok: return "ok";
    case TempSensorStatus::NotFound: return "not_found";
    case TempSensorStatus::CrcError: return "crc_error";
    case TempSensorStatus::InvalidValue: return "invalid_value";
    case TempSensorStatus::PowerOnResetValue: return "power_on_value";
    default: return "not_read";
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
