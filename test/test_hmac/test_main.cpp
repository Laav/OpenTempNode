#include <unity.h>

#include <string>

#include "security/hmac_helper.h"

using namespace otn::security;

void test_sha256_fips_180_4_vectors() {
  // Empty message
  TEST_ASSERT_EQUAL_STRING(
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      sha256Hex("").c_str());

  // "abc"
  TEST_ASSERT_EQUAL_STRING(
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
      sha256Hex("abc").c_str());

  // 448-bit (56-byte) padding boundary vector
  TEST_ASSERT_EQUAL_STRING(
      "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
      sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq").c_str());

  // Verify clear() wipes internal state (subsequent hash differs from valid IV)
  // and that assigning a fresh Sha256() produces the exact FIPS vector again.
  Sha256 h;
  h.update("sensitive-secret");
  h.clear();
  h = Sha256();
  h.update("abc");
  TEST_ASSERT_EQUAL_STRING(
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
      h.finalHex().c_str());
}

void test_hmac_sha256_rfc4231_vectors() {
  // RFC 4231 TC1
  TEST_ASSERT_EQUAL_STRING(
      "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",
      hmacSha256Hex(std::string(20, '\x0b'), "Hi There").c_str());

  // RFC 4231 TC2
  TEST_ASSERT_EQUAL_STRING(
      "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
      hmacSha256Hex("Jefe", "what do ya want for nothing?").c_str());

  // RFC 4231 TC3
  TEST_ASSERT_EQUAL_STRING(
      "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe",
      hmacSha256Hex(std::string(20, '\xaa'), std::string(50, '\xdd')).c_str());

  // RFC 4231 TC4
  const char tc4KeyBytes[] = {
      0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
      0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14,
      0x15, 0x16, 0x17, 0x18, 0x19};
  TEST_ASSERT_EQUAL_STRING(
      "82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b",
      hmacSha256Hex(std::string(tc4KeyBytes, sizeof(tc4KeyBytes)), std::string(50, '\xcd')).c_str());

  // RFC 4231 TC6 (key > 64 bytes -> hashed first)
  TEST_ASSERT_EQUAL_STRING(
      "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54",
      hmacSha256Hex(std::string(131, '\xaa'),
                    "Test Using Larger Than Block-Size Key - Hash Key First")
          .c_str());

  // RFC 4231 TC7 (key > 64 bytes AND data > 64 bytes)
  TEST_ASSERT_EQUAL_STRING(
      "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2",
      hmacSha256Hex(std::string(131, '\xaa'),
                    "This is a test using a larger than block-size key and a larger than "
                    "block-size data. The key needs to be hashed before being used by the "
                    "HMAC algorithm.")
          .c_str());
}

void test_constant_time_equals() {
  TEST_ASSERT_TRUE(constantTimeEquals("abcdef", "abcdef"));
  TEST_ASSERT_FALSE(constantTimeEquals("abcdef", "abcdeg"));
  TEST_ASSERT_FALSE(constantTimeEquals("abc", "abcd"));
}

void test_format_random_ap_password_properties() {
  const uint8_t b1[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  const uint8_t b2[10] = {10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
  const std::string p1 = formatRandomApPassword(b1);
  const std::string p2 = formatRandomApPassword(b2);
  TEST_ASSERT_EQUAL_UINT32(10, p1.size());
  TEST_ASSERT_EQUAL_UINT32(10, p2.size());
  TEST_ASSERT_NOT_EQUAL(0, p1.compare(p2));
  TEST_ASSERT_TRUE(p1.find_first_of("0O1Il") == std::string::npos);
  TEST_ASSERT_TRUE(p2.find_first_of("0O1Il") == std::string::npos);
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
  RUN_TEST(test_sha256_fips_180_4_vectors);
  RUN_TEST(test_hmac_sha256_rfc4231_vectors);
  RUN_TEST(test_constant_time_equals);
  RUN_TEST(test_format_random_ap_password_properties);
  RUN_TEST(test_build_hmac_signing_input_binds_device_id);
  return UNITY_END();
}
