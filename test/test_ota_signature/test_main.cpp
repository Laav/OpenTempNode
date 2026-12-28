#include <unity.h>

#include <string>
#include <vector>

#include "ota/ota_signature.h"

using namespace otn::ota;

namespace {

// Minimal valid ASN.1 DER ECDSA signature structure:
// SEQUENCE (8 bytes) { INTEGER r=1 (1B), INTEGER s=2 (1B) }
const uint8_t kValidDerSig[] = {0x30, 0x06, 0x02, 0x01, 0x01, 0x02, 0x01, 0x02};

}  // namespace

void test_enforcement_disabled_in_151() {
  TEST_ASSERT_FALSE(isSignatureEnforcementEnabled());
}

void test_base64_strict_decoder() {
  std::vector<uint8_t> out;
  TEST_ASSERT_TRUE(decodeBase64Strict("YWJj", out));
  TEST_ASSERT_EQUAL_UINT32(3, out.size());
  TEST_ASSERT_EQUAL_UINT8('a', out[0]);
  TEST_ASSERT_EQUAL_UINT8('b', out[1]);
  TEST_ASSERT_EQUAL_UINT8('c', out[2]);

  // Padding cases
  TEST_ASSERT_TRUE(decodeBase64Strict("YQ==", out));
  TEST_ASSERT_EQUAL_UINT32(1, out.size());
  TEST_ASSERT_EQUAL_UINT8('a', out[0]);

  // Invalid inputs (whitespace, bad char, bad padding, non-zero pad bits)
  TEST_ASSERT_FALSE(decodeBase64Strict("", out));
  TEST_ASSERT_FALSE(decodeBase64Strict("abc", out));
  TEST_ASSERT_FALSE(decodeBase64Strict("YWJj\n", out));
  TEST_ASSERT_FALSE(decodeBase64Strict("YR==", out));  // non-canonical trailing pad bit
  TEST_ASSERT_FALSE(decodeBase64Strict("YQ=A", out));
}

void test_der_signature_structure_validation() {
  TEST_ASSERT_TRUE(validateEcdsaDerSignatureStructure(kValidDerSig, sizeof(kValidDerSig)));

  // Reject wrong outer tag, trailing bytes, negative integer (MSB set), leading zero pad.
  const uint8_t wrongTag[] = {0x31, 0x06, 0x02, 0x01, 0x01, 0x02, 0x01, 0x02};
  TEST_ASSERT_FALSE(validateEcdsaDerSignatureStructure(wrongTag, sizeof(wrongTag)));

  const uint8_t trailing[] = {0x30, 0x06, 0x02, 0x01, 0x01, 0x02, 0x01, 0x02, 0x00};
  TEST_ASSERT_FALSE(validateEcdsaDerSignatureStructure(trailing, sizeof(trailing)));

  const uint8_t negInt[] = {0x30, 0x06, 0x02, 0x01, 0x80, 0x02, 0x01, 0x02};
  TEST_ASSERT_FALSE(validateEcdsaDerSignatureStructure(negInt, sizeof(negInt)));

  const uint8_t badPad[] = {0x30, 0x07, 0x02, 0x02, 0x00, 0x01, 0x02, 0x01, 0x02};
  TEST_ASSERT_FALSE(validateEcdsaDerSignatureStructure(badPad, sizeof(badPad)));

  TEST_ASSERT_FALSE(validateEcdsaDerSignatureStructure(nullptr, 0));
}

void test_canonical_payload_is_sorted_and_deterministic() {
  SignedManifestV2 m1;
  m1.version = "OTN-1.6.0";
  m1.channel = "stable";
  m1.issuedAtEpoch = 1798400000;
  m1.keyId = "k1";
  m1.builds.push_back({"esp32-s3", "https://example.test/s3.bin", std::string(64, 'a'), 1000});
  m1.builds.push_back({"esp32", "https://example.test/32.bin", std::string(64, 'b'), 2000});

  SignedManifestV2 m2 = m1;
  std::swap(m2.builds[0], m2.builds[1]);

  const std::string p1 = buildCanonicalManifestV2Payload(m1);
  const std::string p2 = buildCanonicalManifestV2Payload(m2);
  TEST_ASSERT_EQUAL_STRING(p1.c_str(), p2.c_str());
  TEST_ASSERT_TRUE(p1.find("signature") == std::string::npos);
}

void test_trusted_key_lookup_and_envelope_check() {
  TrustedPublicKey keys[2];
  keys[0].keyId = "active-key";
  keys[0].uncompressedPoint[0] = 0x04;
  keys[0].notBeforeEpoch = 1700000000;
  keys[0].revoked = false;

  keys[1].keyId = "revoked-key";
  keys[1].uncompressedPoint[0] = 0x04;
  keys[1].revoked = true;

  const TrustedPublicKey* found = nullptr;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::Valid),
                        static_cast<int>(findTrustedKey("active-key", 1750000000, keys, 2, found)));
  TEST_ASSERT_NOT_NULL(found);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::RevokedKey),
                        static_cast<int>(findTrustedKey("revoked-key", 1750000000, keys, 2, found)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::UnknownKey),
                        static_cast<int>(findTrustedKey("active-key", 1600000000, keys, 2, found)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::UnknownKey),
                        static_cast<int>(findTrustedKey("missing", 1750000000, keys, 2, found)));

  // Envelope check: base64 of kValidDerSig ("MAYCAQECAQE=")
  SignedManifestV2 m;
  m.version = "OTN-1.6.0";
  m.channel = "stable";
  m.keyId = "active-key";
  m.signatureBase64 = "MAYCAQECAQE=";
  m.builds.push_back({"esp32", "https://example.test/fw.bin", std::string(64, 'a'), 1000});

  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::NotImplemented),
                        static_cast<int>(checkManifestV2Envelope(m, 1750000000, keys, 2)));

  m.keyId = "revoked-key";
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::RevokedKey),
                        static_cast<int>(checkManifestV2Envelope(m, 1750000000, keys, 2)));

  m.keyId = "active-key";
  m.builds[0].url = "http://insecure.test/fw.bin";
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::InvalidFormat),
                        static_cast<int>(checkManifestV2Envelope(m, 1750000000, keys, 2)));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_enforcement_disabled_in_151);
  RUN_TEST(test_base64_strict_decoder);
  RUN_TEST(test_der_signature_structure_validation);
  RUN_TEST(test_canonical_payload_is_sorted_and_deterministic);
  RUN_TEST(test_trusted_key_lookup_and_envelope_check);
  return UNITY_END();
}
