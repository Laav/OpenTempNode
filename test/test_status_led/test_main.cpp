#include <unity.h>

#include "app/status_led.h"

using otn::StatusLed;
using State = otn::StatusLed::State;

namespace {

int flashes(StatusLed& led, State state, uint32_t from, uint32_t ms) {
  int n = 0;
  bool was = false;
  for (uint32_t t = 0; t < ms; t += 10) {
    const bool lit = led.lit(from + t, state);
    if (lit && !was) ++n;
    was = lit;
  }
  return n;
}

void test_problems_can_be_counted() {
  StatusLed led;
  TEST_ASSERT_EQUAL_INT(1, flashes(led, State::Ok, 0, 5000));
  TEST_ASSERT_EQUAL_INT(2, flashes(led, State::NoWifi, 0, 4000));
  TEST_ASSERT_EQUAL_INT(3, flashes(led, State::NoServer, 0, 4000));
  TEST_ASSERT_EQUAL_INT(4, flashes(led, State::SensorError, 0, 4000));
  TEST_ASSERT_EQUAL_INT(5, flashes(led, State::Setup, 0, 10000));
}

void test_measurement_lights_for_a_second() {
  StatusLed led;
  led.measured(100);
  for (uint32_t t = 100; t < 1100; t += 50) TEST_ASSERT_TRUE(led.lit(t, State::Ok));
  TEST_ASSERT_FALSE(led.lit(1100, State::Ok));
}

void test_find_goes_first_and_ends_also_when_millis_wraps() {
  StatusLed led;
  const uint32_t start = 0xFFFFFF00UL;
  led.find(start, 60000);
  led.measured(start);
  TEST_ASSERT_GREATER_THAN(20, flashes(led, State::Ok, start, 5000));
  TEST_ASSERT_TRUE(led.finding(start + 59999));
  TEST_ASSERT_FALSE(led.finding(start + 60000));
  TEST_ASSERT_FALSE(led.finding(start + 70000));
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_problems_can_be_counted);
  RUN_TEST(test_measurement_lights_for_a_second);
  RUN_TEST(test_find_goes_first_and_ends_also_when_millis_wraps);
  return UNITY_END();
}
