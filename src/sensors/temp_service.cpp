#include "sensors/temp_service.h"

#include <Arduino.h>
#include <DHTesp.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <time.h>

#include "app/uptime_clock.h"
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

const char* owErrStr(OneWireNg::ErrorCode ec) {
  switch (ec) {
    case OneWireNg::EC_SUCCESS: return "OK";
    case OneWireNg::EC_NO_DEVS: return "NO_DEVS";
    case OneWireNg::EC_CRC_ERROR: return "CRC_ERR";
    case OneWireNg::EC_BUS_ERROR: return "BUS_ERR";
    case OneWireNg::EC_UNSUPPORED: return "UNSUP";
    case OneWireNg::EC_FULL: return "FULL";
    default: return "ERR";
  }
}

uint32_t currentEpochIfValid() {
  const time_t now = time(nullptr);
  return (static_cast<uint32_t>(now) >= defaults::kMinValidEpoch)
             ? static_cast<uint32_t>(now)
             : 0;
}

}  // namespace

void TempService::initOneWire(bool internalPullUp) {
  usingInternalPullUp_ = internalPullUp;
  new (&g_ow) OneWireNg_CurrentPlatform(pin_, internalPullUp);
}

void TempService::begin(SensorType type, uint8_t pin, uint8_t sdaPin, uint8_t sclPin) {
  type_ = type;
  pin_ = pin;
  sdaPin_ = sdaPin;
  sclPin_ = sclPin;
  stats_ = TempStats{};
  sensorAddrHex_.clear();
  foundAddrs_.clear();
  lastDiag_.clear();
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
    initOneWire(false);
  }
  initialized_ = true;
}

void TempService::setCalibration(float tempOffsetC, float humOffsetPct, float presOffsetHpa) {
  const bool changed = (std::fabs(tempOffsetC - tempOffsetC_) > 0.001f) ||
                       (std::fabs(humOffsetPct - humOffsetPct_) > 0.001f) ||
                       (std::fabs(presOffsetHpa - presOffsetHpa_) > 0.001f);
  tempOffsetC_ = tempOffsetC;
  humOffsetPct_ = humOffsetPct;
  presOffsetHpa_ = presOffsetHpa;
  if (changed) {
    recalculateCalibratedStats(stats_, tempOffsetC_, humOffsetPct_, presOffsetHpa_);
  }
}

void TempService::setSecondSensor(const std::string& addressHex) {
  if (addressHex == secondAddrHex_) return;
  secondAddrHex_ = addressHex;
  stats_.hasSecond = false;
  stats_.secondStatus = TempSensorStatus::Uninitialized;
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

  // Sample idle pin level before bus init (reveals short to GND or missing pull-up resistor).
  pinMode(pin_, INPUT);
  delayMicroseconds(50);
  const int rawExt = digitalRead(pin_);
  pinMode(pin_, INPUT_PULLUP);
  delayMicroseconds(50);
  const int rawInt = digitalRead(pin_);

  bool foundSecond = false;
  OneWireNg::Id secondId{};
  auto scanBus = [&](bool useIntPullUp, OneWireNg::ErrorCode& outResetEc,
                     bool& outFoundAny, bool& outFoundDallas,
                     OneWireNg::Id& outTargetId, uint8_t& outFirstFam,
                     int& outDevCount) {
    initOneWire(useIntPullUp);
    OneWireNg& ow = static_cast<OneWireNg&>(g_ow);
    outResetEc = ow.reset();
    outFoundAny = false;
    outFoundDallas = false;
    outFirstFam = 0;
    outDevCount = 0;
    foundSecond = false;
    foundAddrs_.clear();

    ow.searchReset();
    OneWireNg::Id id;
    for (int i = 0; i < 8; ++i) {
      hal::feedWatchdog();
      const OneWireNg::ErrorCode sec = ow.search(id);
      if (sec != OneWireNg::EC_MORE) {
        if (sec != OneWireNg::EC_NO_DEVS && outResetEc == OneWireNg::EC_SUCCESS) {
          outResetEc = sec;
        }
        break;
      }
      if (!outFoundAny) outFirstFam = id[0];
      outFoundAny = true;
      ++outDevCount;
      if (!isSupportedDallasFamily(id[0])) continue;
      const std::string address = formatRomId(id);
      if (!foundAddrs_.empty()) foundAddrs_ += ' ';
      foundAddrs_ += address;
      // The second sensor never takes the place of a failing first one
      if (address == secondAddrHex_) {
        foundSecond = true;
        std::memcpy(secondId, id, sizeof(OneWireNg::Id));
      } else if (!outFoundDallas) {
        outFoundDallas = true;
        std::memcpy(outTargetId, id, sizeof(OneWireNg::Id));
      }
    }
  };

  OneWireNg::ErrorCode resetEc = OneWireNg::EC_NO_DEVS;
  bool foundAny = false;
  bool foundDallas = false;
  OneWireNg::Id targetId{};
  uint8_t firstFam = 0;
  int devCount = 0;
  const bool preferInt = usingInternalPullUp_;
  bool retriedNoDevs = false;

  scanBus(preferInt, resetEc, foundAny, foundDallas, targetId, firstFam, devCount);
  if (!foundDallas && resetEc == OneWireNg::EC_NO_DEVS) {
    // Brief settling retry on transient NO_DEVS (e.g. minor power ripple or contact bounce).
    retriedNoDevs = true;
    hal::feedWatchdog();
    delay(25);
    hal::feedWatchdog();
    scanBus(preferInt, resetEc, foundAny, foundDallas, targetId, firstFam, devCount);
  }
  if (!foundDallas && !preferInt) {
    // Automatically retry once with internal pull-up in case the external 4.7k resistor is missing/weak.
    OneWireNg::ErrorCode intResetEc = OneWireNg::EC_NO_DEVS;
    bool intFoundAny = false;
    bool intFoundDallas = false;
    OneWireNg::Id intTargetId{};
    uint8_t intFirstFam = 0;
    int intDevCount = 0;
    scanBus(true, intResetEc, intFoundAny, intFoundDallas, intTargetId, intFirstFam, intDevCount);
    if (intFoundDallas || (intFoundAny && !foundAny)) {
      resetEc = intResetEc;
      foundAny = intFoundAny;
      foundDallas = intFoundDallas;
      std::memcpy(targetId, intTargetId, sizeof(OneWireNg::Id));
      firstFam = intFirstFam;
      devCount = intDevCount;
    } else {
      // Keep external pull-up default when internal pull-up did not help either.
      initOneWire(false);
    }
  }

  const uint32_t uptimeSec = uptime::nowSeconds32();
  const uint32_t epochSec = currentEpochIfValid();
  char diagBuf[128];

  const float previousSecondC = stats_.secondC;
  const bool hadSecond = stats_.hasSecond;
  stats_.hasSecond = false;
  stats_.secondStatus = secondAddrHex_.empty() ? TempSensorStatus::Uninitialized : TempSensorStatus::NotFound;
  if (!foundDallas) {
    sensorAddrHex_.clear();
    if (foundAny) {
      snprintf(diagBuf, sizeof(diagBuf),
               "pin=%u ext=%s int=%s rst=%s devs=%d fam=0x%02X%s (%s)",
               pin_, rawExt ? "H" : "L", rawInt ? "H" : "L",
               owErrStr(resetEc), devCount, firstFam, retriedNoDevs ? " retry=1" : "",
               foundSecond ? "alleen tweede sensor" : "geen Dallas");
    } else {
      snprintf(diagBuf, sizeof(diagBuf),
               "pin=%u ext=%s int=%s rst=%s pull=%s%s",
               pin_, rawExt ? "H" : "L", rawInt ? "H" : "L",
               owErrStr(resetEc), usingInternalPullUp_ ? "int" : "ext+int",
               retriedNoDevs ? " retry=1" : "");
    }
    lastDiag_ = diagBuf;
    recordTempResult(stats_, TempSensorStatus::NotFound, 0, uptimeSec, epochSec);
    return false;
  }

  sensorAddrHex_ = formatRomId(targetId);
  OneWireNg& ow = static_cast<OneWireNg&>(g_ow);
  DSTherm drv(ow);

  // Best-effort 12-bit config: do NOT abort if a clone sensor ignores writeScratchpad.
  const OneWireNg::ErrorCode wsEc = drv.writeScratchpadAll(0, 0, DSTherm::RES_12_BIT);

  auto tryConvert = [&](const OneWireNg::Id& id, int convTime, bool parasitic, bool& outCrcErr, long& outMilliC) {
    hal::feedWatchdog();
    outCrcErr = false;
    outMilliC = -127000L;
    const OneWireNg::ErrorCode cEc = drv.convertTemp(id, convTime, parasitic);
    if (cEc != OneWireNg::EC_SUCCESS) {
      outCrcErr = true;
      return false;
    }
    hal::feedWatchdog();
    Placeholder<DSTherm::Scratchpad> scrpd;
    const OneWireNg::ErrorCode rEc = drv.readScratchpad(id, scrpd);
    if (rEc != OneWireNg::EC_SUCCESS) {
      outCrcErr = true;
      return false;
    }
    outMilliC = static_cast<DSTherm::Scratchpad&>(scrpd).getTemp();
    return true;
  };

  if (foundSecond) {
    bool failed = false;
    long milliC = -127000L;
    tryConvert(secondId, DSTherm::MAX_CONV_TIME, false, failed, milliC);
    stats_.secondStatus = failed ? TempSensorStatus::CrcError
                                 : validateDs18b20MilliC(milliC, hadSecond, previousSecondC, false);
    stats_.hasSecond = stats_.secondStatus == TempSensorStatus::Ok;
    if (stats_.hasSecond) stats_.secondC = static_cast<float>(milliC) / 1000.0f;
  }

  bool crcFailed = false;
  long readingMilliC = -127000L;
  bool confirmed85 = false;
  const char* mode = "scan";

  bool ok = tryConvert(targetId, DSTherm::SCAN_BUS, false, crcFailed, readingMilliC);
  const bool firstSaw85 = (ok && readingMilliC == 85000L);
  if (!ok || firstSaw85 || readingMilliC <= -127000L) {
    // Fallback 1: explicit 750ms wait (resolves power-on-reset 85 C glitches and clones
    // that misreport busy status during SCAN_BUS).
    mode = "750ms";
    ok = tryConvert(targetId, DSTherm::MAX_CONV_TIME, false, crcFailed, readingMilliC);
    if (firstSaw85 && ok && readingMilliC == 85000L && stats_.hasValidReading) {
      confirmed85 = true;
    }
  }
  if (!ok || (readingMilliC == 85000L && !confirmed85) || readingMilliC <= -127000L) {
    // Fallback 2: parasite power 750ms (helps 2-wire DS18B20 wiring).
    const bool prevSaw85 = (ok && readingMilliC == 85000L);
    mode = "para";
    ok = tryConvert(targetId, DSTherm::MAX_CONV_TIME, true, crcFailed, readingMilliC);
    if (prevSaw85 && ok && readingMilliC == 85000L && stats_.hasValidReading) {
      confirmed85 = true;
    }
  }

  snprintf(diagBuf, sizeof(diagBuf),
           "pin=%u ext=%s pull=%s id=%s fam=0x%02X ws=%s m=%s raw=%ld",
           pin_, rawExt ? "H" : "L", usingInternalPullUp_ ? "int" : "ext",
           sensorAddrHex_.c_str(), targetId[0], owErrStr(wsEc), mode, readingMilliC);
  lastDiag_ = diagBuf;

  if (!ok && crcFailed) {
    recordTempResult(stats_, TempSensorStatus::CrcError, 0, uptimeSec, epochSec);
    return false;
  }

  const TempSensorStatus status = validateDs18b20MilliC(
      readingMilliC, stats_.hasValidReading, stats_.rawCurrentC, confirmed85);
  recordTempResult(stats_, status, readingMilliC, uptimeSec, epochSec, tempOffsetC_);
  return status == TempSensorStatus::Ok;
}

bool TempService::readDht22() {
  hal::feedWatchdog();
  const uint32_t nowMs = millis();
  if (lastDhtReadMs_ != 0 && static_cast<uint32_t>(nowMs - lastDhtReadMs_) < 2200UL) {
    return (stats_.hasValidReading && stats_.status == TempSensorStatus::Ok);
  }

  TempAndHumidity data = g_dht.getTempAndHumidity();
  lastDhtReadMs_ = millis();

  if (g_dht.getStatus() != DHTesp::ERROR_NONE) {
    delay(2100);
    hal::feedWatchdog();
    data = g_dht.getTempAndHumidity();
    lastDhtReadMs_ = millis();
  }

  const uint32_t uptimeSec = uptime::nowSeconds32();
  const uint32_t epochSec = currentEpochIfValid();
  const DHTesp::DHT_ERROR_t dhtErr = g_dht.getStatus();

  char diagBuf[96];
  snprintf(diagBuf, sizeof(diagBuf), "DHT22 pin=%u status=%s t=%.1f h=%.1f",
           pin_, g_dht.getStatusString(), data.temperature, data.humidity);
  lastDiag_ = diagBuf;

  if (dhtErr == DHTesp::ERROR_TIMEOUT) {
    recordDht22Result(stats_, TempSensorStatus::NotFound, 0.0f, 0.0f, uptimeSec, epochSec);
    return false;
  }
  if (dhtErr == DHTesp::ERROR_CHECKSUM) {
    recordDht22Result(stats_, TempSensorStatus::CrcError, 0.0f, 0.0f, uptimeSec, epochSec);
    return false;
  }

  const TempSensorStatus status = validateDht22(data.temperature, data.humidity);
  recordDht22Result(stats_, status, data.temperature, data.humidity, uptimeSec, epochSec,
                    tempOffsetC_, humOffsetPct_);
  return status == TempSensorStatus::Ok;
}

bool TempService::readBmp280() {
  hal::feedWatchdog();
  const uint32_t uptimeSec = uptime::nowSeconds32();
  const uint32_t epochSec = currentEpochIfValid();

  if (!bmp280_.initialized()) {
    if (!bmp280_.begin(sdaPin_, sclPin_)) {
      sensorAddrHex_.clear();
      char diagBuf[80];
      snprintf(diagBuf, sizeof(diagBuf), "BMP280 SDA=%u SCL=%u init=FAIL (0x76/0x77)", sdaPin_, sclPin_);
      lastDiag_ = diagBuf;
      recordBmp280Result(stats_, TempSensorStatus::NotFound, 0.0f, 0.0f, uptimeSec, epochSec);
      return false;
    }
    char buf[24];
    snprintf(buf, sizeof(buf), "%s@0x%02X",
             bmp280_.isBme280() ? "BME280" : "BMP280", bmp280_.address());
    sensorAddrHex_ = buf;
  }

  const Bmp280Reading r = bmp280_.read();
  char diagBuf[96];
  snprintf(diagBuf, sizeof(diagBuf), "%s SDA=%u SCL=%u ok=%d t=%.2f p=%.0f",
           sensorAddrHex_.c_str(), sdaPin_, sclPin_, r.ok ? 1 : 0, r.temperatureC, r.pressurePa);
  lastDiag_ = diagBuf;
  if (r.hasHumidity) {
    snprintf(diagBuf, sizeof(diagBuf), " h=%.0f", r.humidityPct);
    lastDiag_ += diagBuf;
  }

  if (!r.ok) {
    recordBmp280Result(stats_, TempSensorStatus::CrcError, 0.0f, 0.0f, uptimeSec, epochSec);
    return false;
  }

  const TempSensorStatus status = validateBmp280(r.temperatureC, r.pressurePa);
  recordBmp280Result(stats_, status, r.temperatureC, r.pressurePa, uptimeSec, epochSec,
                     tempOffsetC_, presOffsetHpa_, r.hasHumidity ? r.humidityPct : NAN, humOffsetPct_);
  return status == TempSensorStatus::Ok;
}

}  // namespace otn
