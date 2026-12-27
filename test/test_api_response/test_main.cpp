#include <unity.h>

#include "telemetry/api_response.h"

using namespace otn;

void test_http_success_codes() {
  for (int code : {200, 201, 204}) {
    ApiClassification c = classifyApiResponse(code, true, "");
    TEST_ASSERT_TRUE(c.ok);
    TEST_ASSERT_FALSE(c.permanent);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::None), static_cast<int>(c.kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::Reachable), static_cast<int>(c.reachability));
  }
}

void test_http_client_and_auth_errors() {
  ApiClassification c400 = classifyApiResponse(400, true, "");
  TEST_ASSERT_FALSE(c400.ok);
  TEST_ASSERT_TRUE(c400.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::EndpointError), static_cast<int>(c400.reachability));

  ApiClassification c401 = classifyApiResponse(401, true, "");
  TEST_ASSERT_FALSE(c401.ok);
  TEST_ASSERT_TRUE(c401.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Auth), static_cast<int>(c401.kind));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::AuthError), static_cast<int>(c401.reachability));

  ApiClassification c403 = classifyApiResponse(403, true, "");
  TEST_ASSERT_TRUE(c403.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::AuthError), static_cast<int>(c403.reachability));

  ApiClassification c404 = classifyApiResponse(404, true, "");
  TEST_ASSERT_TRUE(c404.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::EndpointError), static_cast<int>(c404.reachability));

  ApiClassification c422 = classifyApiResponse(422, true, "");
  TEST_ASSERT_FALSE(c422.ok);
  TEST_ASSERT_TRUE(c422.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Endpoint), static_cast<int>(c422.kind));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::EndpointError), static_cast<int>(c422.reachability));
}

void test_http_temporary_and_rate_limit_errors() {
  ApiClassification c408 = classifyApiResponse(408, true, "");
  TEST_ASSERT_FALSE(c408.ok);
  TEST_ASSERT_FALSE(c408.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Timeout), static_cast<int>(c408.kind));

  ApiClassification c429 = classifyApiResponse(429, true, "");
  TEST_ASSERT_FALSE(c429.ok);
  TEST_ASSERT_FALSE(c429.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::RateLimit), static_cast<int>(c429.kind));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::Reachable), static_cast<int>(c429.reachability));

  for (int code : {500, 502, 503}) {
    ApiClassification c = classifyApiResponse(code, true, "");
    TEST_ASSERT_FALSE(c.ok);
    TEST_ASSERT_FALSE(c.permanent);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Server), static_cast<int>(c.kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::Reachable), static_cast<int>(c.reachability));
  }

  ApiClassification c504 = classifyApiResponse(504, true, "");
  TEST_ASSERT_FALSE(c504.ok);
  TEST_ASSERT_FALSE(c504.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Timeout), static_cast<int>(c504.kind));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::Reachable), static_cast<int>(c504.reachability));
}

void test_transport_dns_timeout_tls_errors() {
  ApiClassification tls = classifyApiResponse(-100, true, "");
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Tls), static_cast<int>(tls.kind));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::Unreachable), static_cast<int>(tls.reachability));

  ApiClassification tlsMsg = classifyApiResponse(-1, true, "TLS fout -100: certificate expired");
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Tls), static_cast<int>(tlsMsg.kind));

  ApiClassification to = classifyApiResponse(-11, true, "read Timeout");
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Timeout), static_cast<int>(to.kind));

  ApiClassification dns = classifyApiResponse(-1, false, "DNS resolve failed");
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Dns), static_cast<int>(dns.kind));

  ApiClassification conn = classifyApiResponse(-1, false, "connection refused");
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Connect), static_cast<int>(conn.kind));

  ApiClassification cfg = classifyApiResponse(-200, false, "API disabled");
  TEST_ASSERT_TRUE(cfg.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Config), static_cast<int>(cfg.kind));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiReachability::Unknown), static_cast<int>(cfg.reachability));

  ApiClassification noKey = classifyApiResponse(-204, false, "");
  TEST_ASSERT_TRUE(noKey.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::Config), static_cast<int>(noKey.kind));

  ApiClassification noNtp = classifyApiResponse(-203, false, "");
  TEST_ASSERT_FALSE(noNtp.permanent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ApiErrorKind::TimeNotSynced), static_cast<int>(noNtp.kind));
  TEST_ASSERT_EQUAL_UINT32(30000, computeRetryDelayMs(ApiErrorKind::TimeNotSynced, 1, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(60000, computeRetryDelayMs(ApiErrorKind::TimeNotSynced, 2, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(120000, computeRetryDelayMs(ApiErrorKind::TimeNotSynced, 3, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(300000, computeRetryDelayMs(ApiErrorKind::TimeNotSynced, 4, 900, 0));
}

void test_retry_backoff_schedule_and_jitter() {
  // With jitterSeed=0, verify exact base schedule: 5s -> 15s -> 30s -> 60s -> 300s
  TEST_ASSERT_EQUAL_UINT32(0, computeRetryDelayMs(ApiErrorKind::None, 1, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(5000, computeRetryDelayMs(ApiErrorKind::Server, 1, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(15000, computeRetryDelayMs(ApiErrorKind::Server, 2, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(30000, computeRetryDelayMs(ApiErrorKind::Server, 3, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(60000, computeRetryDelayMs(ApiErrorKind::Server, 4, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(300000, computeRetryDelayMs(ApiErrorKind::Server, 5, 900, 0));
  TEST_ASSERT_EQUAL_UINT32(300000, computeRetryDelayMs(ApiErrorKind::Server, 10, 900, 0));

  // Bounded jitter adds 0..25% (capped at +15s)
  const uint32_t j = computeRetryDelayMs(ApiErrorKind::Connect, 1, 900, 999999);
  TEST_ASSERT_TRUE(j >= 5000 && j <= 6250);

  // Rate limit starts at 60s
  TEST_ASSERT_EQUAL_UINT32(60000, computeRetryDelayMs(ApiErrorKind::RateLimit, 1, 60, 0));
  TEST_ASSERT_EQUAL_UINT32(120000, computeRetryDelayMs(ApiErrorKind::RateLimit, 2, 60, 0));
  TEST_ASSERT_EQUAL_UINT32(300000, computeRetryDelayMs(ApiErrorKind::RateLimit, 3, 60, 0));

  // Permanent errors NEVER hammer every 5s (wait >= 300s or regular interval)
  TEST_ASSERT_EQUAL_UINT32(300000, computeRetryDelayMs(ApiErrorKind::Auth, 1, 60, 0));
  TEST_ASSERT_EQUAL_UINT32(900000, computeRetryDelayMs(ApiErrorKind::Endpoint, 1, 900, 0));
}

void test_advance_schedule_target_ms() {
  // Normal drift compensation: slot at 15000 finished at 22300 (7.3s TLS),
  // next target must remain anchored at 75000 instead of 82300.
  TEST_ASSERT_EQUAL_UINT32(75000UL, advanceScheduleTargetMs(15000UL, 22300UL, 60000UL));
  TEST_ASSERT_EQUAL_UINT32(135000UL, advanceScheduleTargetMs(75000UL, 81900UL, 60000UL));

  // Catch-up guard: if we fell behind by >= 1 full interval, reset relative to nowMs.
  TEST_ASSERT_EQUAL_UINT32(140000UL, advanceScheduleTargetMs(15000UL, 80000UL, 60000UL));
  TEST_ASSERT_EQUAL_UINT32(135000UL, advanceScheduleTargetMs(15000UL, 75000UL, 60000UL));

  // millis() wraparound (UINT32_MAX rollover):
  const uint32_t prev = 0xFFFFFF00U;
  const uint32_t now = static_cast<uint32_t>(prev + 7000U);  // wrapped past 0
  const uint32_t expected = static_cast<uint32_t>(prev + 60000U);
  TEST_ASSERT_EQUAL_UINT32(expected, advanceScheduleTargetMs(prev, now, 60000UL));

  // Zero interval safety fallback (1000 ms).
  TEST_ASSERT_EQUAL_UINT32(11000UL, advanceScheduleTargetMs(10000UL, 10200UL, 0UL));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_http_success_codes);
  RUN_TEST(test_http_client_and_auth_errors);
  RUN_TEST(test_http_temporary_and_rate_limit_errors);
  RUN_TEST(test_transport_dns_timeout_tls_errors);
  RUN_TEST(test_retry_backoff_schedule_and_jitter);
  RUN_TEST(test_advance_schedule_target_ms);
  return UNITY_END();
}
