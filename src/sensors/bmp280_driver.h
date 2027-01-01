#pragma once

#include <cstdint>

#include "sensors/bme280_humidity.h"

namespace otn {

struct Bmp280Reading {
  bool ok = false;
  bool isBme280 = false;
  uint8_t address = 0;
  float temperatureC = 0.0f;
  float pressurePa = 0.0f;
  bool hasHumidity = false;  // BME280 only
  float humidityPct = 0.0f;
};

// Minimal zero-dependency Bosch BMP280 I2C driver (forced mode, auto 0x76/0x77).
// A BME280 (chip ID 0x60) also gives the humidity.
class Bmp280Driver {
 public:
  bool begin(uint8_t sdaPin, uint8_t sclPin);
  Bmp280Reading read();
  uint8_t address() const { return addr_; }
  bool isBme280() const { return isBme280_; }
  bool initialized() const { return initialized_; }

 private:
  Bmp280Reading measure();
  bool readBytes(uint8_t reg, uint8_t* buf, uint8_t len);
  bool writeByte(uint8_t reg, uint8_t val);
  bool readCalibration();
  bool probeAddress(uint8_t addr);

  uint8_t addr_ = 0;
  bool isBme280_ = false;
  bool initialized_ = false;

  // Bosch BMP280 calibration coefficients
  uint16_t dig_T1_ = 0;
  int16_t dig_T2_ = 0;
  int16_t dig_T3_ = 0;
  uint16_t dig_P1_ = 0;
  int16_t dig_P2_ = 0;
  int16_t dig_P3_ = 0;
  int16_t dig_P4_ = 0;
  int16_t dig_P5_ = 0;
  int16_t dig_P6_ = 0;
  int16_t dig_P7_ = 0;
  int16_t dig_P8_ = 0;
  int16_t dig_P9_ = 0;

  Bme280HumidityCalibration humCal_;
  bool humidityReady_ = false;
};

}  // namespace otn
