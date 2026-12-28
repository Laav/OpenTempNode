#include <unity.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "ota/ota_signature.h"
#include "vectors.h"

using namespace otn::ota;

namespace {

const TrustedPublicKey kKeys[] = {
    {"test-active", kActivePoint, false},
    {"test-standby", kStandbyPoint, false},
    {"test-revoked", kRevokedPoint, true},
};
constexpr size_t kKeyCount = 3;

// Minimal valid ASN.1 DER ECDSA signature structure:
// SEQUENCE (6 bytes) { INTEGER r=1 (1B), INTEGER s=2 (1B) }
const uint8_t kValidDerSig[] = {0x30, 0x06, 0x02, 0x01, 0x01, 0x02, 0x01, 0x02};

#define ASSERT_STATUS(expected, actual) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSigStatus::expected), static_cast<int>(actual))

OtaSigStatus verifyManifest(const std::string& json, const char* channel = "stable") {
  SignedManifestV2 m;
  if (!parseSignedManifestV2(json, m)) return OtaSigStatus::InvalidFormat;
  return verifySignedManifestV2(m, channel, kKeys, kKeyCount);
}

std::string replaced(std::string s, const std::string& from, const std::string& to) {
  const size_t pos = s.find(from);
  TEST_ASSERT_TRUE_MESSAGE(pos != std::string::npos, from.c_str());
  return s.replace(pos, from.size(), to);
}

std::vector<uint8_t> signedImage() {
  return std::vector<uint8_t>(kSignedImage, kSignedImage + sizeof(kSignedImage));
}

// Streams `file` through the splitter in fixed-size chunks and returns the verification result.
OtaSigStatus runSplitter(const std::vector<uint8_t>& file, size_t chunk, std::vector<uint8_t>& written,
                         const char* hw = "esp32", const TrustedPublicKey* keys = kKeys,
                         size_t keyCount = kKeyCount) {
  FirmwareTrailerSplitter splitter;
  splitter.reset();
  written.clear();
  for (size_t off = 0; off < file.size(); off += chunk) {
    const size_t n = std::min(chunk, file.size() - off);
    TEST_ASSERT_TRUE(splitter.feed(file.data() + off, n, [&](const uint8_t* d, size_t len) {
      written.insert(written.end(), d, d + len);
      return true;
    }));
  }
  FirmwareTrailerInfo info;
  return splitter.finish(hw, keys, keyCount, info);
}

OtaSigStatus withTrailer(const uint8_t* trailer) {
  std::vector<uint8_t> file = signedImage();
  std::copy(trailer, trailer + kFwTrailerBytes, file.end() - kFwTrailerBytes);
  std::vector<uint8_t> written;
  return runSplitter(file, 256, written);
}

}  // namespace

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

void test_der_to_raw_conversion() {
  uint8_t raw[64];
  TEST_ASSERT_TRUE(ecdsaDerToRaw(kValidDerSig, sizeof(kValidDerSig), raw));
  TEST_ASSERT_EQUAL_UINT8(1, raw[31]);
  TEST_ASSERT_EQUAL_UINT8(2, raw[63]);
  TEST_ASSERT_EQUAL_UINT8(0, raw[0]);

  // A 33-byte integer without a leading zero does not fit P-256.
  std::vector<uint8_t> der = {0x30, 38, 0x02, 33};
  der.insert(der.end(), 33, 0x11);
  der.insert(der.end(), {0x02, 0x01, 0x02});
  TEST_ASSERT_FALSE(ecdsaDerToRaw(der.data(), der.size(), raw));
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
  TEST_ASSERT_EQUAL_STRING(
      (std::string("{\"schema\":2,\"version\":\"OTN-1.6.0\",\"channel\":\"stable\",\"issued_at\":1798400000,"
                   "\"key_id\":\"k1\",\"builds\":{\"esp32\":{\"url\":\"https://example.test/32.bin\",\"sha256\":\"") +
       std::string(64, 'b') + "\",\"size\":2000},\"esp32-s3\":{\"url\":\"https://example.test/s3.bin\",\"sha256\":\"" +
       std::string(64, 'a') + "\",\"size\":1000}}}").c_str(),
      p1.c_str());
}

void test_trusted_key_lookup() {
  uint8_t point[65];
  ASSERT_STATUS(Valid, findTrustedKey("test-active", kKeys, kKeyCount, point));
  TEST_ASSERT_EQUAL_UINT8(0x04, point[0]);
  ASSERT_STATUS(RevokedKey, findTrustedKey("test-revoked", kKeys, kKeyCount, point));
  ASSERT_STATUS(UnknownKey, findTrustedKey("missing", kKeys, kKeyCount, point));
  ASSERT_STATUS(UnknownKey, findTrustedKey("", kKeys, kKeyCount, point));
  ASSERT_STATUS(UnknownKey, findTrustedKey("test-active", nullptr, 0, point));

  const TrustedPublicKey broken[] = {{"short", "04ab", false}, {"empty", "", false}};
  ASSERT_STATUS(InvalidFormat, findTrustedKey("short", broken, 2, point));
  ASSERT_STATUS(InvalidFormat, findTrustedKey("empty", broken, 2, point));
}

void test_manifest_accepts_valid_signatures() {
  ASSERT_STATUS(Valid, verifyManifest(kManifestStable));
  ASSERT_STATUS(Valid, verifyManifest(kManifestStandby));       // Key rotation
  ASSERT_STATUS(Valid, verifyManifest(kManifestStable, "beta"));  // Promoted stable release
  ASSERT_STATUS(Valid, verifyManifest(kManifestBeta, "beta"));

  SignedManifestV2 m;
  TEST_ASSERT_TRUE(parseSignedManifestV2(kManifestStable, m));
  TEST_ASSERT_NOT_NULL(m.findBuild("esp32"));
  TEST_ASSERT_EQUAL_STRING("https://example.test/32.bin", m.findBuild("esp32")->url.c_str());
  TEST_ASSERT_NULL(m.findBuild("esp8266-1m"));
}

void test_manifest_rejects_untrusted_signers() {
  ASSERT_STATUS(RevokedKey, verifyManifest(kManifestRevoked));
  ASSERT_STATUS(InvalidSignature, verifyManifest(kManifestImpostor));
  ASSERT_STATUS(UnknownKey, verifyManifest(replaced(kManifestStable, "test-active", "test-other")));
  // Re-labelling a signature to another trusted key must not work either.
  ASSERT_STATUS(InvalidSignature, verifyManifest(replaced(kManifestStable, "test-active", "test-standby")));
}

void test_manifest_rejects_any_tampering() {
  const std::string good = kManifestStable;
  ASSERT_STATUS(InvalidSignature, verifyManifest(replaced(good, "OTN-9.8.7", "OTN-9.8.8")));
  ASSERT_STATUS(InvalidSignature, verifyManifest(replaced(good, "1798400000", "1798400001")));
  ASSERT_STATUS(InvalidSignature, verifyManifest(replaced(good, "example.test/32.bin", "evil.test/32.bin")));
  ASSERT_STATUS(InvalidSignature, verifyManifest(replaced(good, "\"size\": 1500", "\"size\": 1501")));
  ASSERT_STATUS(InvalidSignature, verifyManifest(replaced(good, "\"esp32\"", "\"esp33\"")));
  const size_t sha = good.find("\"sha256\": \"") + 11;
  std::string flipped = good;
  flipped[sha] = flipped[sha] == 'a' ? 'b' : 'a';
  ASSERT_STATUS(InvalidSignature, verifyManifest(flipped));
}

void test_manifest_rejects_malformed_and_unsigned() {
  const std::string good = kManifestStable;
  ASSERT_STATUS(InvalidFormat, verifyManifest(""));
  ASSERT_STATUS(InvalidFormat, verifyManifest("[]"));
  // Unsigned v1 manifest as served to firmware before OTN-1.5.3.
  ASSERT_STATUS(InvalidFormat, verifyManifest("{\"version\":\"OTN-9.9.9\",\"channel\":\"stable\",\"esp32\":"
                                              "{\"url\":\"https://x.test/a.bin\",\"sha256\":\"00\"}}"));
  ASSERT_STATUS(InvalidFormat, verifyManifest(replaced(good, "\"schema\": 2", "\"schema\": 3")));
  ASSERT_STATUS(InvalidFormat, verifyManifest(replaced(good, "https://example", "http://example")));
  ASSERT_STATUS(InvalidFormat, verifyManifest(replaced(good, "\"size\": 1500", "\"size\": 0")));

  SignedManifestV2 m;
  TEST_ASSERT_TRUE(parseSignedManifestV2(good, m));
  m.signatureBase64.clear();
  ASSERT_STATUS(Missing, verifySignedManifestV2(m, "stable", kKeys, kKeyCount));
  m.signatureBase64 = "MAYCAQECAQI=";  // Structurally valid, cryptographically wrong
  ASSERT_STATUS(InvalidSignature, verifySignedManifestV2(m, "stable", kKeys, kKeyCount));
}

void test_stable_device_refuses_beta_manifest() {
  ASSERT_STATUS(WrongChannel, verifyManifest(kManifestBeta, "stable"));
}

void test_firmware_trailer_accepts_signed_image_for_every_chunk_size() {
  const std::vector<uint8_t> file = signedImage();
  std::vector<uint8_t> written;
  for (size_t chunk = 1; chunk <= file.size() + 1; chunk += (chunk < 400 ? 1 : 97)) {
    ASSERT_STATUS(Valid, runSplitter(file, chunk, written));
    TEST_ASSERT_EQUAL_UINT32(file.size() - kFwTrailerBytes, written.size());
    TEST_ASSERT_EQUAL_MEMORY(file.data(), written.data(), written.size());
  }
}

void test_firmware_trailer_checks_key_and_hardware() {
  ASSERT_STATUS(Valid, withTrailer(kTrailerStandby));
  ASSERT_STATUS(RevokedKey, withTrailer(kTrailerRevoked));
  ASSERT_STATUS(InvalidSignature, withTrailer(kTrailerImpostor));
  std::vector<uint8_t> written;
  ASSERT_STATUS(WrongHardware, runSplitter(signedImage(), 512, written, "esp32-s3"));
  ASSERT_STATUS(UnknownKey, runSplitter(signedImage(), 512, written, "esp32", kKeys + 1, 1));
  // Firmware built without keys refuses everything.
  ASSERT_STATUS(UnknownKey, runSplitter(signedImage(), 512, written, "esp32", nullptr, 0));
}

void test_firmware_trailer_rejects_every_single_byte_change() {
  const std::vector<uint8_t> good = signedImage();
  std::vector<uint8_t> written;
  for (size_t i = 0; i < good.size(); i += (i < good.size() - kFwTrailerBytes - 8 ? 61 : 1)) {
    std::vector<uint8_t> bad = good;
    bad[i] ^= 0x01;
    TEST_ASSERT_NOT_EQUAL(static_cast<int>(OtaSigStatus::Valid),
                          static_cast<int>(runSplitter(bad, 700, written)));
  }
}

void test_firmware_trailer_rejects_missing_truncated_and_extended() {
  const std::vector<uint8_t> good = signedImage();
  std::vector<uint8_t> written;
  const std::vector<uint8_t> unsignedImage(good.begin(), good.end() - kFwTrailerBytes);
  ASSERT_STATUS(Missing, runSplitter(unsignedImage, 512, written));
  ASSERT_STATUS(Missing, runSplitter({good.begin(), good.end() - 1}, 512, written));
  ASSERT_STATUS(Missing, runSplitter({good.end() - kFwTrailerBytes, good.end()}, 512, written));
  ASSERT_STATUS(Missing, runSplitter({}, 512, written));

  std::vector<uint8_t> extended = good;
  extended.push_back(0);
  ASSERT_STATUS(Missing, runSplitter(extended, 512, written));

  // Dropping image bytes keeps the trailer intact but breaks the signed size and hash.
  std::vector<uint8_t> shortened = good;
  shortened.erase(shortened.begin() + 10);
  ASSERT_STATUS(InvalidFormat, runSplitter(shortened, 512, written));
}

void test_splitter_stops_on_write_error() {
  const std::vector<uint8_t> file = signedImage();
  FirmwareTrailerSplitter splitter;
  splitter.reset();
  TEST_ASSERT_FALSE(splitter.feed(file.data(), file.size(), [](const uint8_t*, size_t) { return false; }));
}

void test_ecdsa_rejects_degenerate_inputs() {
  using otn::security::EcdsaResult;
  using otn::security::verifyEcdsaP256;
  uint8_t point[65];
  ASSERT_STATUS(Valid, findTrustedKey("test-active", kKeys, kKeyCount, point));
  uint8_t digest[32] = {1};
  uint8_t sig[64] = {};
  const int valid = static_cast<int>(EcdsaResult::Valid);
  TEST_ASSERT_NOT_EQUAL(valid, static_cast<int>(verifyEcdsaP256(point, digest, sig)));  // r = s = 0
  std::memset(sig, 0xFF, sizeof(sig));
  TEST_ASSERT_NOT_EQUAL(valid, static_cast<int>(verifyEcdsaP256(point, digest, sig)));  // r, s >= n
  std::memset(sig, 0x11, sizeof(sig));
  point[40] ^= 1;  // No longer on the curve
  TEST_ASSERT_NOT_EQUAL(valid, static_cast<int>(verifyEcdsaP256(point, digest, sig)));
  std::memset(point, 0, sizeof(point));
  TEST_ASSERT_NOT_EQUAL(valid, static_cast<int>(verifyEcdsaP256(point, digest, sig)));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_base64_strict_decoder);
  RUN_TEST(test_der_signature_structure_validation);
  RUN_TEST(test_der_to_raw_conversion);
  RUN_TEST(test_canonical_payload_is_sorted_and_deterministic);
  RUN_TEST(test_trusted_key_lookup);
  RUN_TEST(test_manifest_accepts_valid_signatures);
  RUN_TEST(test_manifest_rejects_untrusted_signers);
  RUN_TEST(test_manifest_rejects_any_tampering);
  RUN_TEST(test_manifest_rejects_malformed_and_unsigned);
  RUN_TEST(test_stable_device_refuses_beta_manifest);
  RUN_TEST(test_firmware_trailer_accepts_signed_image_for_every_chunk_size);
  RUN_TEST(test_firmware_trailer_checks_key_and_hardware);
  RUN_TEST(test_firmware_trailer_rejects_every_single_byte_change);
  RUN_TEST(test_firmware_trailer_rejects_missing_truncated_and_extended);
  RUN_TEST(test_splitter_stops_on_write_error);
  RUN_TEST(test_ecdsa_rejects_degenerate_inputs);
  return UNITY_END();
}
