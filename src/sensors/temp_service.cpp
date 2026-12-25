#include "sensors/temp_service.h"

#include <Arduino.h>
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

}  // namespace

void TempService::begin(uint8_t pin) {
  pin_ = pin;
  new (&g_ow) OneWireNg_CurrentPlatform(pin_, false);
  initialized_ = true;
}

bool TempService::readNow() {
  if (!initialized_) return false;

  hal::feedWatchdog();
  OneWireNg& ow = static_cast<OneWireNg&>(g_ow);
  DSTherm drv(ow);

  // Set 12-bit resolution (0.0625 °C) and run conversion (non-parasitic power).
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
    OneWireNg::ErrorCode ec = drv.readScratchpad(id, scrpd);
    if (ec != OneWireNg::EC_SUCCESS) {
      crcFailed = true;
      continue;
    }

    const long milliC = static_cast<DSTherm::Scratchpad&>(scrpd).getTemp();
    // Skip duplicate 85.0 °C power-on-reset if a second read clears it.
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
  const time_t now = time(nullptr);
  const uint32_t epochSec = (static_cast<uint32_t>(now) >= defaults::kMinValidEpoch)
                                ? static_cast<uint32_t>(now)
                                : 0;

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

}  // namespace otn
