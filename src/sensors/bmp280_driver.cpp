#include "sensors/bmp280_driver.h"

#include <Arduino.h>
#include <Wire.h>

namespace otn {

namespace {
constexpr uint8_t kRegChipId = 0xD0;
constexpr uint8_t kRegCalibStart = 0x88;
constexpr uint8_t kRegCalibH1 = 0xA1;
constexpr uint8_t kRegCalibH2 = 0xE1;
constexpr uint8_t kRegCtrlHum = 0xF2;
constexpr uint8_t kRegCtrlMeas = 0xF4;
constexpr uint8_t kRegConfig = 0xF5;
constexpr uint8_t kRegDataStart = 0xF7;
constexpr uint8_t kChipIdBmp280 = 0x58;
constexpr uint8_t kChipIdBme280 = 0x60;
}  // namespace

bool Bmp280Driver::writeByte(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool Bmp280Driver::readBytes(uint8_t reg, uint8_t* buf, uint8_t len) {
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  uint8_t got = Wire.requestFrom(addr_, len);
  if (got != len) return false;
  for (uint8_t i = 0; i < len; ++i) {
    buf[i] = Wire.read();
  }
  return true;
}

bool Bmp280Driver::readCalibration() {
  uint8_t c[24];
  if (!readBytes(kRegCalibStart, c, sizeof(c))) return false;
  auto u16 = [&](int idx) -> uint16_t {
    return static_cast<uint16_t>(c[idx] | (static_cast<uint16_t>(c[idx + 1]) << 8));
  };
  auto s16 = [&](int idx) -> int16_t { return static_cast<int16_t>(u16(idx)); };

  dig_T1_ = u16(0);
  dig_T2_ = s16(2);
  dig_T3_ = s16(4);
  dig_P1_ = u16(6);
  dig_P2_ = s16(8);
  dig_P3_ = s16(10);
  dig_P4_ = s16(12);
  dig_P5_ = s16(14);
  dig_P6_ = s16(16);
  dig_P7_ = s16(18);
  dig_P8_ = s16(20);
  dig_P9_ = s16(22);

  // Without it, a BME280 still gives temperature and pressure
  humidityReady_ = false;
  if (isBme280_) {
    uint8_t h1 = 0;
    uint8_t h[7];
    if (readBytes(kRegCalibH1, &h1, 1) && readBytes(kRegCalibH2, h, sizeof(h))) {
      humCal_ = parseBme280HumidityCalibration(h1, h);
      humidityReady_ = humCal_.h2 != 0;
    }
  }
  return (dig_T1_ != 0 && dig_P1_ != 0);
}

bool Bmp280Driver::probeAddress(uint8_t addr) {
  addr_ = addr;
  uint8_t chipId = 0;
  if (!readBytes(kRegChipId, &chipId, 1)) return false;
  if (chipId == kChipIdBmp280) {
    isBme280_ = false;
    return true;
  }
  if (chipId == kChipIdBme280) {
    isBme280_ = true;
    return true;
  }
  return false;
}

bool Bmp280Driver::begin(uint8_t sdaPin, uint8_t sclPin) {
  initialized_ = false;
  addr_ = 0;
  isBme280_ = false;

  Wire.begin(sdaPin, sclPin);
  delay(10);

  if (!probeAddress(0x76) && !probeAddress(0x77)) {
    addr_ = 0;
    return false;
  }
  if (!readCalibration()) {
    addr_ = 0;
    return false;
  }
  // Filter off, standby 1000 ms; sleep mode initially (forced per read).
  writeByte(kRegConfig, 0xA0);
  writeByte(kRegCtrlMeas, 0x24);
  initialized_ = true;
  return true;
}

Bmp280Reading Bmp280Driver::read() {
  Bmp280Reading out = measure();
  // Detect the sensor again after an error: a replacement has its own address and calibration
  if (!out.ok) initialized_ = false;
  return out;
}

Bmp280Reading Bmp280Driver::measure() {
  Bmp280Reading out;
  out.address = addr_;
  out.isBme280 = isBme280_;
  if (!initialized_) return out;

  // Humidity oversampling x1; only takes effect with the write to ctrl_meas below
  const bool humidity = humidityReady_ && writeByte(kRegCtrlHum, 0x01);
  // Trigger single forced measurement: oversampling x2 temp (010), x16 pressure (101), forced (01).
  if (!writeByte(kRegCtrlMeas, static_cast<uint8_t>((0x02 << 5) | (0x05 << 2) | 0x01))) {
    return out;
  }
  // Max conversion time for osrs_t=x2, osrs_p=x16 is ~43.2 ms, with humidity x1 ~46.1 ms
  delay(humidity ? 49 : 45);

  uint8_t d[8];
  if (!readBytes(kRegDataStart, d, humidity ? 8 : 6)) return out;

  const int32_t adc_P = (static_cast<int32_t>(d[0]) << 12) |
                        (static_cast<int32_t>(d[1]) << 4) |
                        (static_cast<int32_t>(d[2]) >> 4);
  const int32_t adc_T = (static_cast<int32_t>(d[3]) << 12) |
                        (static_cast<int32_t>(d[4]) << 4) |
                        (static_cast<int32_t>(d[5]) >> 4);
  if (adc_T == 0x80000 || adc_P == 0x80000) return out;

  // Bosch BMP280 datasheet temperature compensation (int32).
  int32_t var1 = ((((adc_T >> 3) - (static_cast<int32_t>(dig_T1_) << 1))) *
                  static_cast<int32_t>(dig_T2_)) >> 11;
  int32_t var2 = (((((adc_T >> 4) - static_cast<int32_t>(dig_T1_)) *
                    ((adc_T >> 4) - static_cast<int32_t>(dig_T1_))) >> 12) *
                  static_cast<int32_t>(dig_T3_)) >> 14;
  int32_t t_fine = var1 + var2;
  int32_t T = (t_fine * 5 + 128) >> 8;
  out.temperatureC = static_cast<float>(T) / 100.0f;

  // Bosch BMP280 datasheet pressure compensation (int64, Q24.8 Pa).
  int64_t p1 = static_cast<int64_t>(t_fine) - 128000;
  int64_t p2 = p1 * p1 * static_cast<int64_t>(dig_P6_);
  p2 = p2 + ((p1 * static_cast<int64_t>(dig_P5_)) << 17);
  p2 = p2 + (static_cast<int64_t>(dig_P4_) << 35);
  p1 = ((p1 * p1 * static_cast<int64_t>(dig_P3_)) >> 8) +
       ((p1 * static_cast<int64_t>(dig_P2_)) << 12);
  p1 = (((static_cast<int64_t>(1) << 47) + p1)) * static_cast<int64_t>(dig_P1_) >> 33;
  if (p1 == 0) return out;

  int64_t p = 1048576 - adc_P;
  p = (((p << 31) - p2) * 3125) / p1;
  p1 = (static_cast<int64_t>(dig_P9_) * (p >> 13) * (p >> 13)) >> 25;
  p2 = (static_cast<int64_t>(dig_P8_) * p) >> 19;
  p = ((p + p1 + p2) >> 8) + (static_cast<int64_t>(dig_P7_) << 4);
  out.pressurePa = static_cast<float>(p) / 256.0f;

  if (humidity) {
    const int32_t adcH = (static_cast<int32_t>(d[6]) << 8) | d[7];
    out.hasHumidity = adcH != 0x8000;  // Value of a skipped measurement
    if (out.hasHumidity) out.humidityPct = compensateBme280Humidity(humCal_, adcH, t_fine);
  }

  out.ok = true;
  return out;
}

}  // namespace otn
