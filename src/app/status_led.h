#pragma once

#include <cstdint>

namespace otn {

// Decides when the LED on the board is lit (pure C++). One colour is enough: the state is told by
// counting short flashes.
//   Ok       one very short flash every 5 seconds
//   Setup    evenly on and off, one second each
//   problem  2 flashes = WiFi, 3 = server, 4 = sensor, then a pause
// A measurement lights the LED for a second. "Find this board" flashes fast for a while.
class StatusLed {
 public:
  enum class State : uint8_t { Ok, Setup, NoWifi, NoServer, SensorError };

  static constexpr uint32_t kMeasureMs = 1000;

  void find(uint32_t nowMs, uint32_t durationMs) {
    findUntilMs_ = nowMs + durationMs;
    finding_ = true;
  }
  bool finding(uint32_t nowMs) {
    if (finding_ && static_cast<int32_t>(nowMs - findUntilMs_) >= 0) finding_ = false;
    return finding_;
  }
  void measured(uint32_t nowMs) {
    measuredMs_ = nowMs;
    measuring_ = true;
  }

  bool lit(uint32_t nowMs, State state) {
    if (finding(nowMs)) return nowMs % 200UL < 100UL;
    if (measuring_ && static_cast<uint32_t>(nowMs - measuredMs_) < kMeasureMs) return true;
    measuring_ = false;
    if (state == State::Ok) return nowMs % 5000UL < 40UL;
    if (state == State::Setup) return nowMs % 2000UL < 1000UL;
    const uint32_t at = nowMs % 4000UL;
    const uint32_t flashes = static_cast<uint32_t>(state);  // 2, 3 or 4
    return at / 400UL < flashes && at % 400UL < 150UL;
  }

 private:
  uint32_t findUntilMs_ = 0;
  uint32_t measuredMs_ = 0;
  bool finding_ = false;
  bool measuring_ = false;
};

}  // namespace otn
