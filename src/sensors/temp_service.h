#pragma once

#include <cstdint>
#include <string>

#include "sensors/temp_filter.h"

namespace otn {

class TempService {
 public:
  void begin(uint8_t pin);
  // Blocking conversion (~750 ms at 12-bit resolution) with watchdog feeding.
  // Returns true when a valid DS18B20 measurement was recorded.
  bool readNow();

  const TempStats& stats() const { return stats_; }
  const std::string& sensorAddressHex() const { return sensorAddrHex_; }
  uint8_t pin() const { return pin_; }

 private:
  uint8_t pin_ = 0;
  bool initialized_ = false;
  TempStats stats_;
  std::string sensorAddrHex_;
};

}  // namespace otn
