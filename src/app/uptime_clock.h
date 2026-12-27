#pragma once

#include <cstdint>

namespace otn {

// Overflow-safe monotonic uptime tracker (pure C++, zero allocations, host-testable).
// Wrap-safe as long as update() is called at least once every ~49.7 days (UINT32_MAX ms).
class UptimeClock {
 public:
  UptimeClock() = default;
  explicit UptimeClock(uint32_t startMs) : lastMs_(startMs), initialized_(true) {}

  void reset(uint32_t startMs = 0) {
    totalMs_ = 0;
    lastMs_ = startMs;
    initialized_ = true;
  }

  uint64_t update(uint32_t nowMs) {
    if (!initialized_) {
      lastMs_ = nowMs;
      initialized_ = true;
      return totalMs_;
    }
    const uint32_t delta = static_cast<uint32_t>(nowMs - lastMs_);
    totalMs_ += delta;
    lastMs_ = nowMs;
    return totalMs_;
  }

  uint64_t millis64() const { return totalMs_; }
  uint64_t seconds64() const { return totalMs_ / 1000ULL; }
  uint32_t seconds32() const { return static_cast<uint32_t>(seconds64()); }

 private:
  uint64_t totalMs_ = 0;
  uint32_t lastMs_ = 0;
  bool initialized_ = false;
};

namespace uptime {

// Process-wide monotonic clock updated from AppController::loop() and sampled by
// DiagLog, NetworkManager, TempService, TelemetryClient, and WebServerApp.
inline UptimeClock& globalClock() {
  static UptimeClock g_clock;
  return g_clock;
}

inline uint64_t updateFromMillis(uint32_t nowMs) {
  return globalClock().update(nowMs);
}

inline uint64_t nowSeconds64() {
  return globalClock().seconds64();
}

inline uint32_t nowSeconds32() {
  return globalClock().seconds32();
}

}  // namespace uptime

}  // namespace otn
