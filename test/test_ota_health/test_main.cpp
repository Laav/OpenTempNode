#include <unity.h>

#include "ota/ota_health.h"

using namespace otn::ota;

namespace {
OtaHealthInput healthy(uint32_t elapsedMs) {
  OtaHealthInput in;
  in.elapsedMs = elapsedMs;
  in.storageOk = true;
  in.heapOk = true;
  in.wifiConfigured = true;
  in.wifiConnected = true;
  return in;
}
void expect(OtaHealthDecision expected, const OtaHealthInput& in) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(evaluateOtaHealth(in)));
}
}  // namespace

void test_confirm_only_after_stable_period() {
  expect(OtaHealthDecision::Wait, healthy(0));
  expect(OtaHealthDecision::Wait, healthy(59999));
  expect(OtaHealthDecision::Confirm, healthy(60000));
}

void test_unreachable_device_rolls_back_after_five_minutes() {
  OtaHealthInput in = healthy(299999);
  in.wifiConnected = false;
  expect(OtaHealthDecision::Wait, in);
  in.elapsedMs = 300000;
  expect(OtaHealthDecision::Reject, in);
}

void test_login_or_missing_wifi_config_counts_as_reachable() {
  OtaHealthInput in = healthy(60000);
  in.wifiConnected = false;
  in.adminSeen = true;
  expect(OtaHealthDecision::Confirm, in);
  in.adminSeen = false;
  in.wifiConfigured = false;
  expect(OtaHealthDecision::Confirm, in);
}

void test_storage_and_heap_are_required() {
  OtaHealthInput in = healthy(300000);
  in.storageOk = false;
  expect(OtaHealthDecision::Reject, in);
  in = healthy(300000);
  in.heapOk = false;
  expect(OtaHealthDecision::Reject, in);
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_confirm_only_after_stable_period);
  RUN_TEST(test_unreachable_device_rolls_back_after_five_minutes);
  RUN_TEST(test_login_or_missing_wifi_config_counts_as_reachable);
  RUN_TEST(test_storage_and_heap_are_required);
  return UNITY_END();
}
