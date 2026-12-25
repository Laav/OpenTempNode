#pragma once

#include <cstdint>
#include <string>

#include "sensors/temp_filter.h"

namespace otn {

class TempService {
 public:
  void begin(SensorType type, uint8_t pin);
  // Reads the active sensor (DS18B20 or DHT22) with watchdog feeding.
  // Returns true when a valid measurement was recorded.
  bool readNow();

  const TempStats& stats() const { return stats_; }
  const std::string& sensorAddressHex() const { return sensorAddrHex_; }
  SensorType sensorType() const { return type_; }
  uint8_t pin() const { return pin_; }

 private:
  bool readDs18b20();
  bool readDht22();

  SensorType type_ = SensorType::Ds18b20;
  uint8_t pin_ = 0;
  bool initialized_ = false;
  TempStats stats_;
  std::string sensorAddrHex_;
  uint32_t lastDhtReadMs_ = 0;
};

}  // namespace otn
