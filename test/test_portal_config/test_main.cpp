#include <unity.h>

#include <string>

#include "app/portal_config.h"

using otn::PortalConfig;
using otn::PortalSettings;
using Action = otn::PortalConfig::Action;

namespace {

PortalSettings current() {
  PortalSettings s;
  s.intervalSec = 900;
  s.limitMinC = 5.0f;
  s.limitMaxC = 40.0f;
  return s;
}

#define ASSERT_ACTION(expected, actual) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Action::expected), static_cast<int>(actual))

void test_answers_without_a_usable_request_do_nothing() {
  PortalConfig c;
  PortalSettings s = current();
  for (const char* body : {"", "ok", "{\"ok\":true}", "{\"config\":", "{\"config\":5}", "{\"config\":{}}",
                           "{\"config\":{\"interval_s\":60}}", "{\"config\":{\"id\":\"a b\",\"interval_s\":60}}",
                           "{\"config\":{\"id\":-1,\"interval_s\":60}}", "{\"restart\":true}", "{\"restart\":{}}",
                           "{\"restart\":{\"id\":\"123456789012345678901234567890123\"}}"}) {
    ASSERT_ACTION(None, c.onAnswer(body, true, 1000, s));
    TEST_ASSERT_EQUAL_STRING("ready", c.status());
  }
  TEST_ASSERT_EQUAL_UINT32(900, s.intervalSec);
}

void test_only_named_fields_change() {
  PortalConfig c;
  PortalSettings s = current();
  ASSERT_ACTION(Apply, c.onAnswer("{\"config\":{\"id\":23,\"interval_s\":600}}", true, 10, s));
  c.applied(10);
  TEST_ASSERT_EQUAL_UINT32(600, s.intervalSec);
  TEST_ASSERT_EQUAL_FLOAT(5.0f, s.limitMinC);
  TEST_ASSERT_FALSE(s.limitsEnabled);
  TEST_ASSERT_EQUAL_STRING("23", c.id().c_str());
  TEST_ASSERT_EQUAL_STRING("applied", c.status());
  ASSERT_ACTION(Apply, c.onAnswer("{\"config\":{\"id\":\"24\",\"limits_enabled\":true,\"limit_min\":-2.04,\"limit_max\":30}}",
                                  true, 10 + PortalConfig::kMinGapSec, s));
  TEST_ASSERT_TRUE(s.limitsEnabled);
  TEST_ASSERT_EQUAL_FLOAT(-2.0f, s.limitMinC);
  TEST_ASSERT_EQUAL_FLOAT(30.0f, s.limitMaxC);
}

void test_a_request_is_applied_once_also_after_a_restart() {
  const char* ask = "{\"config\":{\"id\":\"23\",\"interval_s\":600}}";
  PortalConfig c;
  PortalSettings s = current();
  ASSERT_ACTION(Apply, c.onAnswer(ask, true, 10, s));
  c.applied(10);
  s.intervalSec = 1200;  // Changed on the device itself
  ASSERT_ACTION(None, c.onAnswer(ask, true, 5000, s));
  PortalConfig after;
  after.restore(c.serialize());
  ASSERT_ACTION(None, after.onAnswer(ask, true, 5000, s));
  TEST_ASSERT_EQUAL_UINT32(1200, s.intervalSec);
  TEST_ASSERT_EQUAL_STRING("applied", after.status());
}

void test_new_requests_have_to_wait() {
  PortalConfig c;
  PortalSettings s = current();
  ASSERT_ACTION(Apply, c.onAnswer("{\"config\":{\"id\":\"1\",\"interval_s\":60}}", true, 10, s));
  c.applied(10);
  ASSERT_ACTION(None, c.onAnswer("{\"config\":{\"id\":\"2\",\"interval_s\":90}}", true, 309, s));
  TEST_ASSERT_EQUAL_STRING("1", c.id().c_str());
  ASSERT_ACTION(Apply, c.onAnswer("{\"config\":{\"id\":\"2\",\"interval_s\":90}}", true, 310, s));
}

void test_all_or_nothing() {
  const struct {
    const char* fields;
    const char* error;
    const char* detail;
  } cases[] = {
      {"\"interval_s\":29", "invalid_value", "interval_s"},
      {"\"interval_s\":86401", "invalid_value", "interval_s"},
      {"\"interval_s\":\"60\"", "invalid_value", "interval_s"},
      {"\"interval_s\":60.5", "invalid_value", "interval_s"},
      {"\"interval_s\":-60", "invalid_value", "interval_s"},
      {"\"limits_enabled\":1", "invalid_value", "limits_enabled"},
      {"\"limit_min\":\"x\"", "invalid_value", "limit_min"},
      {"\"limit_max\":null", "invalid_value", "limit_max"},
      {"\"limit_max\":6", "invalid_value", "limit_min"},
      {"\"limit_min\":-41", "invalid_value", "limit_min"},
      {"\"limit_max\":86", "invalid_value", "limit_min"},
      {"\"wifi_ssid\":\"x\"", "unknown_field", "wifi_ssid"},
      {"\"<b>\":1", "unknown_field", ""},
  };
  for (const auto& t : cases) {
    PortalConfig c;
    PortalSettings s = current();
    const std::string body = std::string("{\"config\":{\"id\":\"9\",\"limits_enabled\":true,") + t.fields + "}}";
    ASSERT_ACTION(None, c.onAnswer(body, true, 1000, s));
    TEST_ASSERT_EQUAL_STRING("rejected", c.status());
    TEST_ASSERT_EQUAL_STRING(t.error, c.error().c_str());
    TEST_ASSERT_EQUAL_STRING(t.detail, c.detail().c_str());
    TEST_ASSERT_EQUAL_UINT32(900, s.intervalSec);
    TEST_ASSERT_FALSE(s.limitsEnabled);
  }
}

void test_plain_http_is_refused() {
  PortalConfig c;
  PortalSettings s = current();
  ASSERT_ACTION(None, c.onAnswer("{\"config\":{\"id\":\"1\",\"interval_s\":60},\"restart\":{\"id\":\"2\"}}", false, 1000, s));
  TEST_ASSERT_EQUAL_STRING("https_required", c.error().c_str());
  ASSERT_ACTION(None, c.onAnswer("{\"restart\":{\"id\":\"2\"}}", false, 1000, s));
}

void test_restart_once_and_not_right_after_a_start() {
  const char* ask = "{\"restart\":{\"id\":\"24\"}}";
  PortalConfig c;
  PortalSettings s = current();
  ASSERT_ACTION(None, c.onAnswer(ask, true, 299, s));
  ASSERT_ACTION(Restart, c.onAnswer(ask, true, 300, s));
  TEST_ASSERT_EQUAL_STRING("", c.restartId().c_str());
  c.restarting();
  PortalConfig after;
  after.restore(c.serialize());
  TEST_ASSERT_EQUAL_STRING("24", after.restartId().c_str());
  TEST_ASSERT_EQUAL_STRING("ready", after.status());
  ASSERT_ACTION(None, after.onAnswer(ask, true, 9999, s));
}

void test_settings_go_before_a_restart() {
  const char* ask = "{\"config\":{\"id\":\"1\",\"interval_s\":60},\"restart\":{\"id\":\"2\"}}";
  PortalConfig c;
  PortalSettings s = current();
  ASSERT_ACTION(Apply, c.onAnswer(ask, true, 1000, s));
  c.applied(1000);
  ASSERT_ACTION(Restart, c.onAnswer(ask, true, 1005, s));
}

void test_damaged_state_is_ignored() {
  for (const char* file : {"", "{", "[]", "{\"config\":[1],\"restart\":\"a b\"}"}) {
    PortalConfig c;
    c.restore(file);
    TEST_ASSERT_EQUAL_STRING("ready", c.status());
    TEST_ASSERT_EQUAL_STRING("", c.restartId().c_str());
  }
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_answers_without_a_usable_request_do_nothing);
  RUN_TEST(test_only_named_fields_change);
  RUN_TEST(test_a_request_is_applied_once_also_after_a_restart);
  RUN_TEST(test_new_requests_have_to_wait);
  RUN_TEST(test_all_or_nothing);
  RUN_TEST(test_plain_http_is_refused);
  RUN_TEST(test_restart_once_and_not_right_after_a_start);
  RUN_TEST(test_settings_go_before_a_restart);
  RUN_TEST(test_damaged_state_is_ignored);
  return UNITY_END();
}
