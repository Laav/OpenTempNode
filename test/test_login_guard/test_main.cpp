#include <unity.h>

#include <initializer_list>

#include "security/login_guard.h"

using otn::security::LoginGuard;

namespace {
constexpr uint32_t kAdmin = 0x0201A8C0;
constexpr uint32_t kAttacker = 0x6301A8C0;
constexpr uint32_t kMinute = 60000;
}  // namespace

void test_waiting_time_grows_per_client() {
  LoginGuard g;
  uint32_t now = 0xFFFFFFFFu - 2 * kMinute;  // Crosses the millis() rollover
  for (int i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_UINT32(0, g.fail(kAttacker, now));
  for (uint32_t expected : {15, 30, 60, 300, 300}) {
    TEST_ASSERT_EQUAL_UINT32(expected, g.fail(kAttacker, now));
    TEST_ASSERT_EQUAL_UINT32(expected, g.retryAfterSec(kAttacker, now));
    now += expected * 1000;
    TEST_ASSERT_EQUAL_UINT32(0, g.retryAfterSec(kAttacker, now));
  }
}

void test_one_client_never_locks_out_another() {
  LoginGuard g;
  uint32_t now = 1000;
  for (int minute = 0; minute < 24 * 60; ++minute, now += kMinute) {
    for (int i = 0; i < 20; ++i) {
      if (g.retryAfterSec(kAttacker, now) == 0) g.fail(kAttacker, now);
    }
    TEST_ASSERT_EQUAL_UINT32(0, g.retryAfterSec(kAdmin, now));
  }
}

void test_success_clears_the_count() {
  LoginGuard g;
  for (int i = 0; i < 4; ++i) g.fail(kAdmin, 1000);
  g.success(kAdmin, 2000);
  for (int i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_UINT32(0, g.fail(kAdmin, 3000));
}

void test_old_failures_are_forgotten() {
  LoginGuard g;
  for (int i = 0; i < 4; ++i) g.fail(kAdmin, 1000);
  TEST_ASSERT_EQUAL_UINT32(0, g.fail(kAdmin, 1000 + 61 * kMinute));
}

void test_many_addresses_together_are_limited_but_a_known_admin_is_not() {
  LoginGuard g;
  g.success(kAdmin, 1000);
  uint32_t guesses = 0;
  uint32_t now = 2000;
  for (uint32_t i = 0; i < 10000; ++i, now += 100) {
    const uint32_t ip = 0x0A000000u + i;
    if (g.retryAfterSec(ip, now) == 0) {
      g.fail(ip, now);
      ++guesses;
    }
    TEST_ASSERT_EQUAL_UINT32(0, g.retryAfterSec(kAdmin, now));
  }
  TEST_ASSERT_LESS_THAN(400, guesses);  // Of 10000 in 17 minutes
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_waiting_time_grows_per_client);
  RUN_TEST(test_one_client_never_locks_out_another);
  RUN_TEST(test_success_clears_the_count);
  RUN_TEST(test_old_failures_are_forgotten);
  RUN_TEST(test_many_addresses_together_are_limited_but_a_known_admin_is_not);
  return UNITY_END();
}
