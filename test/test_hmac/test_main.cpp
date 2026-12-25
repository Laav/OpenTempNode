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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sha256_abc_vector);
  RUN_TEST(test_hmac_sha256_rfc4231_tc2);
  RUN_TEST(test_constant_time_equals);
  return UNITY_END();
}
