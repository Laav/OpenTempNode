#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "sensors/temp_filter.h"

namespace otn {

// Course of the measurements for the graph on the status page: one average per quarter of an hour,
// in a RAM ring that is allocated once (4 bytes per quarter).
//  - Quarters are counted from the uptime, so no clock is needed and clock corrections cannot
//    disturb the order. The page turns the age of a quarter into a time.
//  - A quarter without a valid measurement stays empty: outages show as a gap, never as a guess.
//  - Flash is only written on a planned restart, see serialize().
class ReadingHistory {
 public:
  static constexpr uint32_t kSlotSec = 900;
  static constexpr int16_t kNoTemperature = INT16_MIN;
  static constexpr uint16_t kNoSecond = 0xFFFF;
  static constexpr int32_t kSecondOffset = 10000;

  // Second quantity of the sensor: humidity in 0.1 % (DHT22), pressure in 0.1 hPa (BMP280) or the
  // temperature of a second DS18B20 in 0.1 degree, raised by kSecondOffset to stay positive
  struct Point {
    int16_t temperatureCenti = kNoTemperature;
    uint16_t second = kNoSecond;
    bool empty() const { return temperatureCenti == kNoTemperature; }
  };

  bool begin(size_t capacity);  // False when the memory is not available
  size_t capacity() const { return capacity_; }

  // Another type of sensor starts a new history.
  void setSensorType(SensorType type);
  void add(uint32_t uptimeSec, const TempStats& stats);
  void clear();

  // The quarter `back` quarters before the current one
  Point at(uint32_t uptimeSec, size_t back) const;
  // Number of quarters up to and including the oldest one with a measurement
  size_t length(uint32_t uptimeSec) const;

  // Compact JSON for the page: oldest quarter first, null for an empty one
  std::string toJson(uint32_t uptimeSec, uint32_t intervalSec) const;

  // Snapshot for a planned restart, with a checksum. Empty when there is nothing to keep.
  std::string serialize(uint32_t nowEpoch, uint32_t uptimeSec) const;
  // Puts a snapshot back at the right distance in time. Quarters measured since the restart win.
  bool restore(const std::string& data, uint32_t nowEpoch, uint32_t uptimeSec);

 private:
  // Slots of before the start get a number too, so the first one is not 0.
  uint32_t slotOf(uint32_t uptimeSec) const {
    return static_cast<uint32_t>(capacity_) + uptimeSec / kSlotSec;
  }
  void advance(uint32_t slot);

  std::unique_ptr<Point[]> points_;
  size_t capacity_ = 0;
  uint32_t newest_ = 0;  // Slot number of the most recent slot in points_
  SensorType type_ = SensorType::Ds18b20;
  // Running average of the newest slot
  int32_t temperatureSum_ = 0;
  uint32_t secondSum_ = 0;
  uint16_t samples_ = 0;
  uint16_t secondSamples_ = 0;
};

}  // namespace otn
