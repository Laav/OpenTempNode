#pragma once

#include <cstdint>

namespace otn {

// Fixed-grid interval scheduler on the 32-bit millis() counter (pure C++, host-testable).
//
// Deadlines stay on `start + n * interval`: a late run never moves later deadlines, so delays do not
// accumulate. Deadlines that passed while the loop was blocked are skipped and counted instead of
// being caught up in a burst. Rollover-safe as long as it is polled at least every 24 days.
class IntervalScheduler {
 public:
  void start(uint32_t nowMs, uint32_t firstDelayMs, uint32_t intervalMs) {
    intervalMs_ = intervalMs > 0 ? intervalMs : 1000UL;
    targetMs_ = nowMs + firstDelayMs;
    retryPending_ = false;
  }

  bool due(uint32_t nowMs) const {
    return reached(nowMs, targetMs_) || (retryPending_ && reached(nowMs, retryMs_));
  }

  // Marks the current run as done and moves to the next grid deadline after nowMs.
  void advance(uint32_t nowMs) {
    retryPending_ = false;
    if (!reached(nowMs, targetMs_)) return;  // Early retry: the grid deadline is still ahead.
    const uint32_t steps = (nowMs - targetMs_) / intervalMs_ + 1UL;
    targetMs_ += steps * intervalMs_;
    missed_ += steps - 1UL;
  }

  // Requests one extra run after delayMs, unless the grid is due earlier. The grid does not move.
  void retryIn(uint32_t nowMs, uint32_t delayMs) {
    retryPending_ = true;
    retryMs_ = nowMs + delayMs;
  }

  uint32_t msUntilDue(uint32_t nowMs) const {
    if (due(nowMs)) return 0;
    const uint32_t grid = targetMs_ - nowMs;
    const uint32_t retry = retryMs_ - nowMs;
    return (retryPending_ && retry < grid) ? retry : grid;
  }

  uint32_t missedCount() const { return missed_; }

 private:
  static bool reached(uint32_t nowMs, uint32_t deadlineMs) {
    return static_cast<int32_t>(nowMs - deadlineMs) >= 0;
  }

  uint32_t intervalMs_ = 1000UL;
  uint32_t targetMs_ = 0;
  uint32_t retryMs_ = 0;
  uint32_t missed_ = 0;
  bool retryPending_ = false;
};

}  // namespace otn
