#include <unity.h>

#include <string>

#include "ota/portal_update.h"

using otn::ota::PortalUpdate;
using State = otn::ota::PortalUpdate::State;

namespace {

const char* const kNow = "OTN-2.0.0-beta.3";
const char* const kAsk = "{\"ok\":true,\"update\":{\"version\":\"OTN-2.0.0-beta.4\",\"id\":\"17\"}}";

PortalUpdate asked(const std::string& body, bool verified = true) {
  PortalUpdate u;
  u.onAnswer(body, verified, kNow, 100);
  return u;
}

PortalUpdate afterRestart(const PortalUpdate& before, const char* version, bool pendingVerify = false) {
  PortalUpdate u;
  u.restore(before.serialize(), version, pendingVerify);
  return u;
}

#define ASSERT_STATE(expected, u) \
  TEST_ASSERT_EQUAL_STRING(portalUpdateStateName(State::expected), portalUpdateStateName((u).state()))

void test_answers_without_a_request_do_nothing() {
  for (const char* body : {"", "OK - meting verwerkt", "{\"ok\":true}", "{\"update\":null}", "{\"update\":{}}",
                           "{\"update\":\"OTN-9.0.0\"}", "{\"update\":{\"version\":9}}", "[\"update\"]",
                           "{\"update\":{\"version\":\"\"}}", "{\"update\":{\"version\":\"OTN-9.0.0\"",
                           "{\"update\":{\"version\":\"OTN-9.0.0<b>\"}}",
                           "{\"update\":{\"version\":\"OTN-9.0.0\",\"id\":\"a b\"}}",
                           "{\"update\":{\"version\":\"OTN-9.0.0-123456789012345678901234567890\"}}"}) {
    const PortalUpdate u = asked(body);
    TEST_ASSERT_FALSE_MESSAGE(u.due(), body);
    ASSERT_STATE(Ready, u);
    TEST_ASSERT_TRUE(u.version().empty());
  }
}

void test_request_is_accepted_and_can_be_withdrawn() {
  PortalUpdate u = asked(kAsk);
  TEST_ASSERT_TRUE(u.due());
  TEST_ASSERT_EQUAL_STRING("OTN-2.0.0-beta.4", u.version().c_str());
  TEST_ASSERT_EQUAL_STRING("17", u.id().c_str());
  u.onAnswer("{\"ok\":true}", true, kNow, 200);
  TEST_ASSERT_FALSE(u.due());
  // A number as id, and no id at all
  TEST_ASSERT_EQUAL_STRING("17", asked("{\"update\":{\"version\":\"OTN-9.0.0\",\"id\":17}}").id().c_str());
  TEST_ASSERT_TRUE(asked("{\"update\":{\"version\":\"OTN-9.0.0\"}}").due());
}

void test_refused_requests() {
  PortalUpdate u = asked(kAsk, false);
  TEST_ASSERT_FALSE(u.due());
  ASSERT_STATE(Failed, u);
  TEST_ASSERT_EQUAL_STRING("https_required", u.error().c_str());
  u.onAnswer(kAsk, true, kNow, 200);  // The server moved to HTTPS
  TEST_ASSERT_TRUE(u.due());

  for (const char* old : {"OTN-1.5.5", "OTN-2.0.0-beta.2", "nieuwste"}) {
    const PortalUpdate v = asked(std::string("{\"update\":{\"version\":\"") + old + "\"}}");
    TEST_ASSERT_FALSE(v.due());
    TEST_ASSERT_EQUAL_STRING("not_newer", v.error().c_str());
  }
  ASSERT_STATE(Installed, asked("{\"update\":{\"version\":\"OTN-2.0.0-beta.3\"}}"));
}

void test_three_attempts_an_hour_apart() {
  PortalUpdate u = asked(kAsk);
  uint32_t now = 100;
  for (int i = 1; i <= PortalUpdate::kMaxAttempts; ++i) {
    TEST_ASSERT_TRUE(u.due());
    u.begin();
    TEST_ASSERT_FALSE(u.due());
    u.failed("download_failed", "weg", now);
    u.onAnswer(kAsk, true, kNow, now + PortalUpdate::kRetrySec - 1);
    TEST_ASSERT_FALSE(u.due());
    now += PortalUpdate::kRetrySec;
    u.onAnswer(kAsk, true, kNow, now);
    if (i < PortalUpdate::kMaxAttempts) ASSERT_STATE(Retrying, u);
  }
  TEST_ASSERT_FALSE(u.due());
  ASSERT_STATE(Failed, u);
  TEST_ASSERT_EQUAL_STRING("download_failed", u.error().c_str());
  // Another id is another request
  u.onAnswer("{\"update\":{\"version\":\"OTN-2.0.0-beta.4\",\"id\":\"18\"}}", true, kNow, now);
  TEST_ASSERT_TRUE(u.due());
}

void test_successful_update_across_the_restart() {
  PortalUpdate u = asked(kAsk);
  u.begin();
  u.written();
  // ESP8266: no health check
  PortalUpdate done = afterRestart(u, "OTN-2.0.0-beta.4");
  ASSERT_STATE(Installed, done);
  TEST_ASSERT_EQUAL_STRING("17", done.id().c_str());
  // ESP32: first the health check
  PortalUpdate checking = afterRestart(u, "OTN-2.0.0-beta.4", true);
  ASSERT_STATE(Installing, checking);
  checking.onAnswer(kAsk, true, "OTN-2.0.0-beta.4", 60);
  ASSERT_STATE(Installing, checking);
  checking.confirmed();
  ASSERT_STATE(Installed, checking);
}

void test_rollback_is_final() {
  PortalUpdate u = asked(kAsk);
  u.begin();
  u.written();
  PortalUpdate back = afterRestart(u, kNow);
  ASSERT_STATE(RolledBack, back);
  TEST_ASSERT_EQUAL_STRING("not_started", back.error().c_str());
  back.onAnswer(kAsk, true, kNow, 90000);
  TEST_ASSERT_FALSE(back.due());
  back = afterRestart(back, kNow);
  ASSERT_STATE(RolledBack, back);
  // Installed by hand later on
  ASSERT_STATE(Installed, afterRestart(back, "OTN-2.0.0-beta.4"));
}

void test_crashes_during_the_download_are_counted() {
  PortalUpdate u = asked(kAsk);
  for (int i = 1; i <= PortalUpdate::kMaxAttempts; ++i) {
    TEST_ASSERT_TRUE(u.due());
    u.begin();
    u = afterRestart(u, kNow);
    TEST_ASSERT_EQUAL_STRING("interrupted", u.error().c_str());
    u.onAnswer(kAsk, true, kNow, 60);
    TEST_ASSERT_FALSE(u.due());
    u.onAnswer(kAsk, true, kNow, PortalUpdate::kRetrySec);
  }
  ASSERT_STATE(Failed, u);
  TEST_ASSERT_FALSE(u.due());
}

void test_damaged_state_is_ignored() {
  for (const char* json : {"", "x", "{}", "[]", "{\"version\":\"OTN-9.0.0\",\"state\":77}",
                           "{\"version\":\"OTN 9\",\"state\":3}", "{\"version\":5,\"state\":3}"}) {
    PortalUpdate u;
    u.restore(json, kNow, false);
    ASSERT_STATE(Ready, u);
    TEST_ASSERT_TRUE(u.version().empty());
  }
}

void test_detail_is_limited_without_broken_characters() {
  PortalUpdate u = asked(kAsk);
  u.begin();
  u.failed("check_failed", std::string(79, 'a') + "é en meer", 0);
  TEST_ASSERT_EQUAL_STRING(std::string(79, 'a').c_str(), u.detail().c_str());
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_answers_without_a_request_do_nothing);
  RUN_TEST(test_request_is_accepted_and_can_be_withdrawn);
  RUN_TEST(test_refused_requests);
  RUN_TEST(test_three_attempts_an_hour_apart);
  RUN_TEST(test_successful_update_across_the_restart);
  RUN_TEST(test_rollback_is_final);
  RUN_TEST(test_crashes_during_the_download_are_counted);
  RUN_TEST(test_damaged_state_is_ignored);
  RUN_TEST(test_detail_is_limited_without_broken_characters);
  return UNITY_END();
}
