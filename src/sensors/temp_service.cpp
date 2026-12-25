#include "sensors/temp_service.h"

#include <Arduino.h>
#include <DHTesp.h>
#include <cstdio>
#include <time.h>

#include "OneWireNg_CurrentPlatform.h"
#include "default_config.h"
#include "drivers/DSTherm.h"
#include "hal/hal_interfaces.h"
#include "utils/Placeholder.h"

namespace otn {

namespace {

Placeholder<OneWireNg_CurrentPlatform> g_ow;
DHTesp g_dht;

std::string formatRomId(const OneWireNg::Id& id) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X%02X%02X",
           id[0], id[1], id[2], id[3], id[4], id[5], id[6], id[7]);
  return std::string(buf);
}

bool isSupportedDallasFamily(uint8_t family) {
  return family == DSTherm::DS18B20 || family == DSTherm::DS18S20 ||
         family == DSTherm::DS1822 || family == DSTherm::DS28EA00;
}

uint32_t currentEpochIfValid() {
  const time_t now = time(nullptr);
  return (static_cast<uint32_t>(now) >= defaults::kMinValidEpoch)
             ? static_cast<uint32_t>(now)
             : 0;
}

}  // namespace

void TempService::begin(SensorType type, uint8_t pin, uint8_t sdaPin, uint8_t sclPin) {
  type_ = type;
  pin_ = pin;
  sdaPin_ = sdaPin;
  sclPin_ = sclPin;
  stats_ = TempStats{};
  sensorAddrHex_.clear();
  lastDhtReadMs_ = 0;

  if (type_ == SensorType::Dht22) {
    g_dht.setup(pin_, DHTesp::DHT22);
    sensorAddrHex_ = "DHT22";
  } else if (type_ == SensorType::Bmp280) {
    if (bmp280_.begin(sdaPin_, sclPin_)) {
      char buf[24];
      snprintf(buf, sizeof(buf), "%s@0x%02X",
               bmp280_.isBme280() ? "BME280" : "BMP280", bmp280_.address());
      sensorAddrHex_ = buf;
    }
  } else {
    new (&g_ow) OneWireNg_CurrentPlatform(pin_, false);
  }
  initialized_ = true;
}

bool TempService::readNow() {
  if (!initialized_) return false;
  switch (type_) {
    case SensorType::Dht22: return readDht22();
    case SensorType::Bmp280: return readBmp280();
    default: return readDs18b20();
  }
}

bool TempService::readDs18b20() {
  hal::feedWatchdog();
  OneWireNg& ow = static_cast<OneWireNg&>(g_ow);
  DSTherm drv(ow);
  drv.writeScratchpadAll(0, 0, DSTherm::RES_12_BIT);
  drv.convertTempAll(DSTherm::SCAN_BUS, false);

  bool foundAny = false;
  bool crcFailed = false;
  long readingMilliC = 0;

  for (const auto& id : ow) {
    hal::feedWatchdog();
    if (!isSupportedDallasFamily(id[0])) continue;
    foundAny = true;
    sensorAddrHex_ = formatRomId(id);

    Placeholder<DSTherm::Scratchpad> scrpd;
    if (drv.readScratchpad(id, scrpd) != OneWireNg::EC_SUCCESS) {
      crcFailed = true;
      continue;
    }
    const long milliC = static_cast<DSTherm::Scratchpad&>(scrpd).getTemp();
    if (milliC == 85000L && !stats_.hasValidReading) {
      delay(50);
      hal::feedWatchdog();
      drv.convertTempAll(DSTherm::SCAN_BUS, false);
      if (drv.readScratchpad(id, scrpd) == OneWireNg::EC_SUCCESS) {
        readingMilliC = static_cast<DSTherm::Scratchpad&>(scrpd).getTemp();
      } else {
        crcFailed = true;
      }
    } else {
      readingMilliC = milliC;
    }
    break;
  }

  const uint32_t uptimeSec = millis() / 1000UL;
  const uint32_t epochSec = currentEpochIfValid();

  if (!foundAny) {
    sensorAddrHex_.clear();
    recordTempResult(stats_, TempSensorStatus::NotFound, 0, uptimeSec, epochSec);
    return false;
  }
  if (crcFailed) {
    recordTempResult(stats_, TempSensorStatus::CrcError, 0, uptimeSec, epochSec);
    return false;
  }

  const TempSensorStatus status = validateDs18b20MilliC(readingMilliC, stats_.hasValidReading);
  recordTempResult(stats_, status, readingMilliC, uptimeSec, epochSec);
  return status == TempSensorStatus::Ok;
}

bool TempService::readDht22() {
  hal::feedWatchdog();
  const uint32_t nowMs = millis();
  if (lastDhtReadMs_ != 0 && (nowMs - lastDhtReadMs_) < 2200UL) {
    return stats_.hasValidReading;
  }

  TempAndHumidity data = g_dht.getTempAndHumidity();
  lastDhtReadMs_ = millis();

  if (g_dht.getStatus() != DHTesp::ERROR_NONE) {
    delay(2100);
    hal::feedWatchdog();
    data = g_dht.getTempAndHumidity();
    lastDhtReadMs_ = millis();
  }

  const uint32_t uptimeSec = millis() / 1000UL;
  const uint32_t epochSec = currentEpochIfValid();
  const DHTesp::DHT_ERROR_t dhtErr = g_dht.getStatus();

  if (dhtErr == DHTesp::ERROR_TIMEOUT) {
    recordDht22Result(stats_, TempSensorStatus::NotFound, 0.0f, 0.0f, uptimeSec, epochSec);
    return false;
  }
  if (dhtErr == DHTesp::ERROR_CHECKSUM) {
    recordDht22Result(stats_, TempSensorStatus::CrcError, 0.0f, 0.0f, uptimeSec, epochSec);
    return false;
  }

  const TempSensorStatus status = validateDht22(data.temperature, data.humidity);
  recordDht22Result(stats_, status, data.temperature, data.humidity, uptimeSec, epochSec);
  return status == TempSensorStatus::Ok;
}

bool TempService::readBmp280() {
  hal::feedWatchdog();
  const uint32_t uptimeSec = millis() / 1000UL;
  const uint32_t epochSec = currentEpochIfValid();

  if (!bmp280_.initialized()) {
    if (!bmp280_.begin(sdaPin_, sclPin_)) {
      sensorAddrHex_.clear();
      recordBmp280Result(stats_, TempSensorStatus::NotFound, 0.0f, 0.0f, uptimeSec, epochSec);
      return false;
    }
    char buf[24];
    snprintf(buf, sizeof(buf), "%s@0x%02X",
             bmp280_.isBme280() ? "BME280" : "BMP280", bmp280_.address());
    sensorAddrHex_ = buf;
  }

  const Bmp280Reading r = bmp280_.read();
  if (!r.ok) {
    recordBmp280Result(stats_, TempSensorStatus::CrcError, 0.0f, 0.0f, uptimeSec, epochSec);
    return false;
  }

  const TempSensorStatus status = validateBmp280(r.temperatureC, r.pressurePa);
  recordBmp280Result(stats_, status, r.temperatureC, r.pressurePa, uptimeSec, epochSec);
  return status == TempSensorStatus::Ok;
}

}  // namespace otn
