#pragma once

#include <cstdint>

namespace otn {

// Tells when the temperature leaves or re-enters the range the user has chosen (pure C++).
//
// The range is a little wider on the way back, so that a temperature that hovers around a limit
// does not keep crossing it.
class LimitGuard {
 public:
  enum class State : uint8_t { Ok, Low, High };

  static constexpr float kHysteresisC = 0.5f;

  void update(float celsius, float minC, float maxC) {
    if (state_ == State::Low && celsius < minC + kHysteresisC) return;
    if (state_ == State::High && celsius > maxC - kHysteresisC) return;
    state_ = celsius < minC ? State::Low : (celsius > maxC ? State::High : State::Ok);
  }

  // True while the server does not know the current state yet
  bool needsReport() const { return state_ != reported_; }
  void markReported() { reported_ = state_; }

  State state() const { return state_; }
  void reset() { state_ = reported_ = State::Ok; }

 private:
  State state_ = State::Ok;
  State reported_ = State::Ok;
};

inline const char* limitStateName(LimitGuard::State state) {
  return state == LimitGuard::State::Low ? "low" : (state == LimitGuard::State::High ? "high" : "ok");
}

}  // namespace otn
