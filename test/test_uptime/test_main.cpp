#include <cstdint>
#include <unity.h>

#include "app/uptime_clock.h"

using namespace otn;

namespace {

// Advances clock in realistic 1-hour increments up to totalSeconds.
void advanceSeconds(UptimeClock& clk, uint32_t& fakeMillis, uint64_t totalSeconds) {
  const uint64_t stepSec = 3600ULL;
  uint64_t done = 0;
  while (done < totalSeconds) {
    const uint64_t chunk = (totalSeconds - done > stepSec) ? stepSec : (totalSeconds - done);
    fakeMillis += static_cast<uint32_t>(chunk * 1000ULL);
    clk.update(fakeMillis);
    done += chunk;
  }
}

}  // namespace

void test_uptime_1_day() {
  uint32_t ms = 0;
  UptimeClock clk(ms);
  advanceSeconds(clk, ms, 86400ULL);
  TEST_ASSERT_EQUAL_UINT64(86400ULL, clk.seconds64());
  TEST_ASSERT_EQUAL_UINT32(86400UL, clk.seconds32());
}

void test_uptime_across_49_7_day_rollover() {
  uint32_t ms = 0xFFFFF000UL;
  UptimeClock clk(ms);
  // Step across UINT32_MAX rollover (+10 s).
  ms = static_cast<uint32_t>(ms + 10000UL);
  clk.update(ms);
  TEST_ASSERT_EQUAL_UINT64(10ULL, clk.seconds64());

  // Advance to 50 days (4,320,000 s > UINT32_MAX / 1000 = 4,294,967 s).
  advanceSeconds(clk, ms, 4320000ULL - 10ULL);
  TEST_ASSERT_EQUAL_UINT64(4320000ULL, clk.seconds64());
  TEST_ASSERT_EQUAL_UINT32(4320000UL, clk.seconds32());
}

void test_uptime_100_days_and_365_days_multiple_rollovers() {
  uint32_t ms = 12345UL;
  UptimeClock clk(ms);
  // 100 days = 8,640,000 s (~2 rollovers).
  advanceSeconds(clk, ms, 100ULL * 86400ULL);
  TEST_ASSERT_EQUAL_UINT64(100ULL * 86400ULL, clk.seconds64());

  // Advance another 265 days -> 365 days total (31,536,000 s, > 7 rollovers).
  advanceSeconds(clk, ms, 265ULL * 86400ULL);
  TEST_ASSERT_EQUAL_UINT64(365ULL * 86400ULL, clk.seconds64());
  TEST_ASSERT_EQUAL_UINT32(365UL * 86400UL, clk.seconds32());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_uptime_1_day);
  RUN_TEST(test_uptime_across_49_7_day_rollover);
  RUN_TEST(test_uptime_100_days_and_365_days_multiple_rollovers);
  return UNITY_END();
}
