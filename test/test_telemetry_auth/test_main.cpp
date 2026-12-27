#include <unity.h>

#include "config/config_schema.h"
#include "telemetry/telemetry_client.h"

using namespace otn;

void test_bearer_hmac_fails_closed_without_ntp_time() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.authMode = "bearer";
  cfg.apiUseHmac = true;
  cfg.apiKey = "api-key-value";

  // Regression guard: bearer + HMAC MUST fail closed when NTP time is unavailable.
  const TelemetryAuthDecision d = evaluateTelemetryAuthPolicy(cfg, false);
  TEST_ASSERT_FALSE(d.allowed);
  TEST_ASSERT_EQUAL_INT(-203, d.errorCode);
  TEST_ASSERT_FALSE(d.sendBearer);
  TEST_ASSERT_FALSE(d.sendHmac);
}

void test_bearer_hmac_fails_closed_without_key() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.authMode = "bearer";
  cfg.apiUseHmac = true;
  cfg.apiKey = "";
  cfg.hmacSecret = "";

  const TelemetryAuthDecision d = evaluateTelemetryAuthPolicy(cfg, true);
  TEST_ASSERT_FALSE(d.allowed);
  TEST_ASSERT_EQUAL_INT(-204, d.errorCode);
}

void test_bearer_hmac_succeeds_with_time_and_prefers_hmac_secret() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.authMode = "bearer";
  cfg.apiUseHmac = true;
  cfg.apiKey = "api-key-value";
  cfg.hmacSecret = "dedicated-hmac";

  const TelemetryAuthDecision d = evaluateTelemetryAuthPolicy(cfg, true);
  TEST_ASSERT_TRUE(d.allowed);
  TEST_ASSERT_TRUE(d.sendBearer);
  TEST_ASSERT_TRUE(d.sendHmac);
  TEST_ASSERT_FALSE(d.hmacOnly);
  TEST_ASSERT_EQUAL_STRING("dedicated-hmac", d.hmacKey.c_str());

  // Fallback to apiKey only when hmacSecret is empty and bearer mode is selected.
  cfg.hmacSecret = "";
  const TelemetryAuthDecision d2 = evaluateTelemetryAuthPolicy(cfg, true);
  TEST_ASSERT_TRUE(d2.allowed);
  TEST_ASSERT_EQUAL_STRING("api-key-value", d2.hmacKey.c_str());
}

void test_bearer_without_hmac_allowed_without_ntp() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.authMode = "bearer";
  cfg.apiUseHmac = false;
  cfg.apiKey = "api-key-value";

  const TelemetryAuthDecision d = evaluateTelemetryAuthPolicy(cfg, false);
  TEST_ASSERT_TRUE(d.allowed);
  TEST_ASSERT_TRUE(d.sendBearer);
  TEST_ASSERT_FALSE(d.sendHmac);
}

void test_hmac_only_requires_dedicated_secret_and_time() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "12345678");
  cfg.authMode = "hmac_only";
  cfg.apiKey = "plain-key";
  cfg.hmacSecret = "";

  const TelemetryAuthDecision noSecret = evaluateTelemetryAuthPolicy(cfg, true);
  TEST_ASSERT_FALSE(noSecret.allowed);
  TEST_ASSERT_EQUAL_INT(-202, noSecret.errorCode);

  cfg.hmacSecret = "only-secret";
  const TelemetryAuthDecision noTime = evaluateTelemetryAuthPolicy(cfg, false);
  TEST_ASSERT_FALSE(noTime.allowed);
  TEST_ASSERT_EQUAL_INT(-203, noTime.errorCode);

  const TelemetryAuthDecision ok = evaluateTelemetryAuthPolicy(cfg, true);
  TEST_ASSERT_TRUE(ok.allowed);
  TEST_ASSERT_TRUE(ok.hmacOnly);
  TEST_ASSERT_FALSE(ok.sendBearer);
  TEST_ASSERT_TRUE(ok.sendHmac);
  TEST_ASSERT_EQUAL_STRING("only-secret", ok.hmacKey.c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_bearer_hmac_fails_closed_without_ntp_time);
  RUN_TEST(test_bearer_hmac_fails_closed_without_key);
  RUN_TEST(test_bearer_hmac_succeeds_with_time_and_prefers_hmac_secret);
  RUN_TEST(test_bearer_without_hmac_allowed_without_ntp);
  RUN_TEST(test_hmac_only_requires_dedicated_secret_and_time);
  return UNITY_END();
}
