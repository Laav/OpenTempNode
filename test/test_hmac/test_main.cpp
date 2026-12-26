#include <unity.h>

#include "security/hmac_helper.h"

using namespace otn::security;

void test_sha256_abc_vector() {
  // Standard FIPS 180-4 test vector for "abc"
  TEST_ASSERT_EQUAL_STRING(
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
      sha256Hex("abc").c_str());
}

void test_hmac_sha256_rfc4231_tc2() {
  // RFC 4231 Test Case 2: Key = "Jefe", Data = "what do ya want for nothing?"
  TEST_ASSERT_EQUAL_STRING(
      "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
      hmacSha256Hex("Jefe", "what do ya want for nothing?").c_str());
}

void test_constant_time_equals() {
  TEST_ASSERT_TRUE(constantTimeEquals("abcdef", "abcdef"));
  TEST_ASSERT_FALSE(constantTimeEquals("abcdef", "abcdeg"));
  TEST_ASSERT_FALSE(constantTimeEquals("abc", "abcd"));
}

void test_derive_ap_password_properties() {
  const std::string p1 = deriveApPassword("12345678", "AA:BB:CC:DD:EE:FF");
  const std::string p2 = deriveApPassword("12345678", "aa:bb:cc:dd:ee:ff");
  const std::string p3 = deriveApPassword("87654321", "AA:BB:CC:DD:EE:FF");
  TEST_ASSERT_EQUAL_UINT32(10, p1.size());
  TEST_ASSERT_EQUAL_STRING(p1.c_str(), p2.c_str());  // Case-insensitive MAC
  TEST_ASSERT_NOT_EQUAL(0, p1.compare(p3));          // Unique per device
  TEST_ASSERT_TRUE(p1.find_first_of("0O1Il") == std::string::npos);
}

void test_build_hmac_signing_input_binds_device_id() {
  const std::string s = buildHmacSigningInput("1735689600", "12345678", R"({"temp":10})");
  TEST_ASSERT_EQUAL_STRING(R"(1735689600.12345678.{"temp":10})", s.c_str());
  const std::string other = buildHmacSigningInput("1735689600", "99999999", R"({"temp":10})");
  TEST_ASSERT_NOT_EQUAL(0, hmacSha256Hex("secret", s).compare(hmacSha256Hex("secret", other)));

  // Mode-specific helper: bearer keeps legacy "ts.body", hmac_only binds device_id.
  TEST_ASSERT_EQUAL_STRING(
      R"(1735689600.{"temp":10})",
      buildHmacSigningInputForMode("bearer", "1735689600", "12345678", R"({"temp":10})").c_str());
  TEST_ASSERT_EQUAL_STRING(
      R"(1735689600.12345678.{"temp":10})",
      buildHmacSigningInputForMode("hmac_only", "1735689600", "12345678", R"({"temp":10})").c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sha256_abc_vector);
  RUN_TEST(test_hmac_sha256_rfc4231_tc2);
  RUN_TEST(test_constant_time_equals);
  RUN_TEST(test_derive_ap_password_properties);
  RUN_TEST(test_build_hmac_signing_input_binds_device_id);
  return UNITY_END();
}
