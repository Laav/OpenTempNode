#pragma once

#include <cstdint>
#include <string>

#include "sensors/bmp280_driver.h"
#include "sensors/temp_filter.h"

namespace otn {

class TempService {
 public:
  void begin(SensorType type, uint8_t pin, uint8_t sdaPin, uint8_t sclPin);
  void setCalibration(float tempOffsetC, float humOffsetPct, float presOffsetHpa);
  // 1-Wire address of the second DS18B20; empty for none. Call before begin() or between readings.
  void setSecondSensor(const std::string& addressHex);
  bool readNow();

  const TempStats& stats() const { return stats_; }
  const std::string& sensorAddressHex() const { return sensorAddrHex_; }
  const std::string& lastDiag() const { return lastDiag_; }
  const std::string& secondAddressHex() const { return secondAddrHex_; }
  // Addresses of all DS18B20 sensors on the wire at the last reading, separated by spaces
  const std::string& foundAddresses() const { return foundAddrs_; }
  bool usingInternalPullUp() const { return usingInternalPullUp_; }
  SensorType sensorType() const { return type_; }
  uint8_t pin() const { return pin_; }
  uint8_t sdaPin() const { return sdaPin_; }
  uint8_t sclPin() const { return sclPin_; }
  float tempOffsetC() const { return tempOffsetC_; }
  float humOffsetPct() const { return humOffsetPct_; }
  float presOffsetHpa() const { return presOffsetHpa_; }

 private:
  bool readDs18b20();
  bool readDht22();
  bool readBmp280();
  void initOneWire(bool internalPullUp);

  SensorType type_ = SensorType::Ds18b20;
  uint8_t pin_ = 0;
  uint8_t sdaPin_ = 0;
  uint8_t sclPin_ = 0;
  float tempOffsetC_ = 0.0f;
  float humOffsetPct_ = 0.0f;
  float presOffsetHpa_ = 0.0f;
  bool initialized_ = false;
  bool usingInternalPullUp_ = false;
  TempStats stats_;
  std::string sensorAddrHex_;
  std::string secondAddrHex_;
  std::string foundAddrs_;
  std::string lastDiag_;
  uint32_t lastDhtReadMs_ = 0;
  Bmp280Driver bmp280_;
};

}  // namespace otn
