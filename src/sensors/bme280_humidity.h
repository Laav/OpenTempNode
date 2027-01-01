#pragma once

#include <cstdint>

namespace otn {

// Calibration of the humidity part of a BME280 (registers 0xA1 and 0xE1 to 0xE7)
struct Bme280HumidityCalibration {
  uint8_t h1 = 0;
  int16_t h2 = 0;
  uint8_t h3 = 0;
  int16_t h4 = 0;
  int16_t h5 = 0;
  int8_t h6 = 0;
};

inline Bme280HumidityCalibration parseBme280HumidityCalibration(uint8_t a1, const uint8_t (&e)[7]) {
  Bme280HumidityCalibration c;
  c.h1 = a1;
  c.h2 = static_cast<int16_t>(static_cast<uint16_t>(e[0] | (e[1] << 8)));
  c.h3 = e[2];
  // Two signed 12-bit values that share the register 0xE5
  c.h4 = static_cast<int16_t>(static_cast<int8_t>(e[3]) * 16 + (e[4] & 0x0F));
  c.h5 = static_cast<int16_t>(static_cast<int8_t>(e[5]) * 16 + (e[4] >> 4));
  c.h6 = static_cast<int8_t>(e[6]);
  return c;
}

// Bosch BME280 datasheet humidity compensation (section 8.1), in % relative humidity
inline float compensateBme280Humidity(const Bme280HumidityCalibration& c, int32_t adcH, int32_t tFine) {
  const float t = static_cast<float>(tFine) - 76800.0f;
  float h = (static_cast<float>(adcH) - (c.h4 * 64.0f + c.h5 / 16384.0f * t)) *
            (c.h2 / 65536.0f * (1.0f + c.h6 / 67108864.0f * t * (1.0f + c.h3 / 67108864.0f * t)));
  h *= 1.0f - c.h1 * h / 524288.0f;
  return h < 0.0f ? 0.0f : h > 100.0f ? 100.0f : h;
}

}  // namespace otn
