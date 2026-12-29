#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "sensors/temp_filter.h"

namespace otn {

// Compact measurement (calibrated values) that waits for delivery.
struct TelemetrySample {
  uint32_t epoch = 0;      // Unix time of the measurement; 0 = clock not synchronized yet
  uint32_t uptimeSec = 0;  // Uptime at the measurement; 0 = taken before the last restart
  uint32_t pressurePa = 0;       // 0 = none
  int16_t temperatureCenti = 0;  // 0.01 degree C
  uint16_t humidityDeci = kNoHumidity;  // 0.1 %
  int16_t temperature2Centi = kNoTemperature;  // Second DS18B20
  SensorType sensorType = SensorType::Ds18b20;

  static constexpr uint16_t kNoHumidity = 0xFFFF;
  static constexpr int16_t kNoTemperature = INT16_MIN;
};

TelemetrySample makeTelemetrySample(const TempStats& stats, SensorType type);

// Bounded RAM ring buffer for measurements that could not be sent (optional, off by default).
//  - Memory is allocated once when enabled; nothing is allocated per measurement.
//  - When full, the oldest measurement is dropped and counted: recent data matters most.
//  - Flash is only written on a planned restart, see serialize().
class TelemetryBuffer {
 public:
  bool enable(size_t capacity);  // False when the memory is not available; keeps existing content
  void disable();
  bool enabled() const { return samples_ != nullptr; }

  void push(const TelemetrySample& sample);
  size_t size() const { return count_; }
  size_t capacity() const { return capacity_; }
  uint32_t droppedCount() const { return dropped_; }
  void countDropped() { ++dropped_; }
  size_t countWithoutTime() const;

  // Oldest measurement and its sequence number; pop(seq) is a no-op when that measurement was
  // pushed out in the meantime, so a slow transfer never removes the wrong one.
  bool front(TelemetrySample& out, uint32_t& outSeq) const;
  void pop(uint32_t seq);
  void clear();

  // Fills in the time of measurements from this boot once the clock is synchronized. A time is set
  // only once, so retries of a measurement always carry the same timestamp.
  void resolveEpochs(uint32_t nowEpoch, uint32_t nowUptimeSec);
  static void resolveEpoch(TelemetrySample& sample, uint32_t nowEpoch, uint32_t nowUptimeSec);

  // Snapshot for a planned restart, bound to the device id and protected by a checksum.
  // Measurements without a known time cannot be kept: their uptime means nothing after a restart.
  // Their number is stored, so that droppedCount() shows the loss after the restart.
  std::string serialize(const std::string& deviceId) const;
  bool restore(const std::string& data, const std::string& deviceId);

 private:
  TelemetrySample& at(size_t i) const { return samples_[(head_ + i) % capacity_]; }

  std::unique_ptr<TelemetrySample[]> samples_;
  size_t capacity_ = 0;
  size_t head_ = 0;
  size_t count_ = 0;
  uint32_t frontSeq_ = 0;
  uint32_t dropped_ = 0;
};

}  // namespace otn
