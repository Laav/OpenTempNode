#include <unity.h>

#include "app/interval_scheduler.h"

using otn::IntervalScheduler;

void test_deadlines_stay_on_the_grid_when_runs_are_late() {
  IntervalScheduler s;
  s.start(1000, 15000, 60000);
  TEST_ASSERT_FALSE(s.due(15999));
  TEST_ASSERT_TRUE(s.due(16000));
  s.advance(23000);  // 7 s late
  TEST_ASSERT_EQUAL_UINT32(53000, s.msUntilDue(23000));  // 76000: not shifted by the delay
  TEST_ASSERT_EQUAL_UINT32(0, s.missedCount());
}

void test_no_cumulative_drift_over_90_days() {
  // Every run is noticed up to 9.7 s late; the last deadline is still exactly on the grid.
  IntervalScheduler s;
  s.start(0, 0, 60000);
  uint32_t now = 0;
  uint32_t runs = 0;
  const uint32_t total = 90UL * 1440UL;  // Passes the 49.7 day rollover
  for (uint32_t i = 0; i < total; ++i) {
    now = i * 60000UL + (i * 7919UL) % 9700UL;
    TEST_ASSERT_TRUE(s.due(now));
    s.advance(now);
    ++runs;
    TEST_ASSERT_FALSE(s.due(now));
  }
  TEST_ASSERT_EQUAL_UINT32(total, runs);
  TEST_ASSERT_EQUAL_UINT32(0, s.missedCount());
  TEST_ASSERT_EQUAL_UINT32(total * 60000UL - now, s.msUntilDue(now));
}

void test_long_block_skips_without_burst() {
  IntervalScheduler s;
  s.start(0, 0, 30000);
  s.advance(0);
  s.advance(200000);  // Deadlines 30, 60, ... 180 s passed: one run, five skipped
  TEST_ASSERT_FALSE(s.due(200000));
  TEST_ASSERT_EQUAL_UINT32(5, s.missedCount());
  TEST_ASSERT_EQUAL_UINT32(10000, s.msUntilDue(200000));
}

void test_rollover() {
  IntervalScheduler s;
  const uint32_t start = 0xFFFFFFFFUL - 5000UL;
  s.start(start, 10000, 60000);
  TEST_ASSERT_FALSE(s.due(start));
  TEST_ASSERT_FALSE(s.due(0));
  TEST_ASSERT_TRUE(s.due(4999));
  s.advance(5000);
  TEST_ASSERT_EQUAL_UINT32(59999, s.msUntilDue(5000));
}

void test_retry_does_not_move_the_grid() {
  IntervalScheduler s;
  s.start(0, 0, 900000);
  s.advance(100);
  s.retryIn(100, 30000);
  TEST_ASSERT_EQUAL_UINT32(30000, s.msUntilDue(100));
  TEST_ASSERT_TRUE(s.due(30100));
  s.advance(30100);  // Retry succeeded
  TEST_ASSERT_FALSE(s.due(60000));
  TEST_ASSERT_EQUAL_UINT32(900000 - 30100, s.msUntilDue(30100));
  s.retryIn(890000, 30000);  // Grid comes first
  TEST_ASSERT_EQUAL_UINT32(10000, s.msUntilDue(890000));
}

void test_zero_interval_is_safe() {
  IntervalScheduler s;
  s.start(0, 0, 0);
  s.advance(500);
  TEST_ASSERT_EQUAL_UINT32(500, s.msUntilDue(500));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_deadlines_stay_on_the_grid_when_runs_are_late);
  RUN_TEST(test_no_cumulative_drift_over_90_days);
  RUN_TEST(test_long_block_skips_without_burst);
  RUN_TEST(test_rollover);
  RUN_TEST(test_retry_does_not_move_the_grid);
  RUN_TEST(test_zero_interval_is_safe);
  return UNITY_END();
}
