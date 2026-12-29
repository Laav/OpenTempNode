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
  TEST_ASSERT_EQUAL_STRING("23", c.id().c_str());
  TEST_ASSERT_EQUAL_STRING("applied", c.status());
  // An id without fields is a valid request that changes nothing
  ASSERT_ACTION(Apply, c.onAnswer("{\"config\":{\"id\":\"24\"}}", true, 10 + PortalConfig::kMinGapSec, s));
  TEST_ASSERT_EQUAL_UINT32(600, s.intervalSec);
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
      {"\"limits_enabled\":true", "unknown_field", "limits_enabled"},
      {"\"wifi_ssid\":\"x\"", "unknown_field", "wifi_ssid"},
      {"\"<b>\":1", "unknown_field", ""},
  };
  for (const auto& t : cases) {
    PortalConfig c;
    PortalSettings s = current();
    const std::string body = std::string("{\"config\":{\"id\":\"9\",\"interval_s\":60,") + t.fields + "}}";
    ASSERT_ACTION(None, c.onAnswer(body, true, 1000, s));
    TEST_ASSERT_EQUAL_STRING("rejected", c.status());
    TEST_ASSERT_EQUAL_STRING(t.error, c.error().c_str());
    TEST_ASSERT_EQUAL_STRING(t.detail, c.detail().c_str());
    TEST_ASSERT_EQUAL_UINT32(900, s.intervalSec);
  }
}

void test_accepted_fields_are_learned_and_kept() {
  PortalConfig c;
  for (const char* body : {"", "OK - meting verwerkt", "{\"ok\":true}", "{\"accepts\":", "{\"accepts\":true}",
                           "{\"accepts\":\"health\"}", "{\"accepts\":[1,null,\"x\"]}", "{\"accepts\":{\"health\":1}}"}) {
    TEST_ASSERT_FALSE(c.learnAccepts(body));
  }
  TEST_ASSERT_EQUAL_UINT32(0, c.acceptBits());
  TEST_ASSERT_TRUE(c.learnAccepts("{\"ok\":true,\"accepts\":[\"health\"]}"));
  TEST_ASSERT_TRUE(c.accepts(PortalConfig::kHealth));
  TEST_ASSERT_FALSE(c.accepts(PortalConfig::kConfig));
  const char* both = "{\"accepts\":[\"health\",\"config\",\"later\"],\"config\":{\"id\":\"1\"}}";
  TEST_ASSERT_TRUE(c.learnAccepts(both));
  TEST_ASSERT_FALSE(c.learnAccepts(both));  // Nothing new to store
  TEST_ASSERT_FALSE(c.accepts(PortalConfig::kUpdate));
  TEST_ASSERT_TRUE(c.learnAccepts("{\"accepts\":[\"health\",\"config\",\"update\"]}"));  // Learned later
  TEST_ASSERT_TRUE(c.accepts(PortalConfig::kUpdate));
  PortalConfig after;
  after.restore(c.serialize());
  TEST_ASSERT_TRUE(after.accepts(PortalConfig::kHealth) && after.accepts(PortalConfig::kConfig));
  TEST_ASSERT_TRUE(after.forgetAccepts());
  TEST_ASSERT_FALSE(after.forgetAccepts());
  TEST_ASSERT_EQUAL_UINT32(0, after.acceptBits());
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
  RUN_TEST(test_accepted_fields_are_learned_and_kept);
  RUN_TEST(test_plain_http_is_refused);
  RUN_TEST(test_restart_once_and_not_right_after_a_start);
  RUN_TEST(test_settings_go_before_a_restart);
  RUN_TEST(test_damaged_state_is_ignored);
  return UNITY_END();
}
