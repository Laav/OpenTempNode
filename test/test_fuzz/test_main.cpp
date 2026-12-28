// Deterministic fuzz tests for everything that parses input from the network, a file or USB.
// The same inputs are generated on every run, so a failure can always be reproduced. The
// native_san environment runs them with AddressSanitizer and UndefinedBehaviorSanitizer.
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include <unity.h>

#include "../test_ota_signature/vectors.h"
#include "app/serial_cmd.h"
#include "config/config_schema.h"
#include "ota/fw_image_check.h"
#include "ota/ota_signature.h"
#include "ota/semver.h"
#include "security/http_auth.h"
#include "telemetry/api_response.h"
#include "telemetry/telemetry_buffer.h"

using namespace otn;

namespace {

class Random {
 public:
  explicit Random(uint32_t seed) : state_(seed) {}
  uint32_t next() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return state_;
  }
  uint32_t below(uint32_t limit) { return next() % limit; }

 private:
  uint32_t state_;
};

std::string randomBytes(Random& rnd, size_t maxLen) {
  std::string s(rnd.below(static_cast<uint32_t>(maxLen) + 1), '\0');
  for (char& c : s) c = static_cast<char>(rnd.next());
  return s;
}

// Applies 1-4 random edits: flip, insert, delete, truncate, duplicate or splice in a nasty token.
std::string mutate(Random& rnd, std::string s) {
  static const char* kTokens[] = {"\"", "{", "}", "[[[[", "null", "-1", "1e999", "4294967296",
                                  "\\u0000", "\\", ",", ":", "=", "true", "0.1", "\xff\xfe",
                                  "99999999999999999999", "\"\"", "\r\n"};
  const uint32_t edits = 1 + rnd.below(4);
  for (uint32_t i = 0; i < edits; ++i) {
    if (s.empty()) return randomBytes(rnd, 32);
    const size_t pos = rnd.below(static_cast<uint32_t>(s.size()));
    switch (rnd.below(6)) {
      case 0: s[pos] = static_cast<char>(s[pos] ^ (1U << rnd.below(8))); break;
      case 1: s.insert(pos, 1, static_cast<char>(rnd.next())); break;
      case 2: s.erase(pos, 1 + rnd.below(8)); break;
      case 3: s.resize(pos); break;
      case 4: s.insert(pos, s.substr(pos, rnd.below(64))); break;
      default: s.insert(pos, kTokens[rnd.below(sizeof(kTokens) / sizeof(kTokens[0]))]); break;
    }
  }
  return s;
}

std::string toJson(const DeviceConfig& cfg) {
  std::string out;
  serializeConfigJson(cfg, out, true);
  return out;
}

DeviceConfig sampleConfig() {
  DeviceConfig cfg;
  initDefaultConfig(cfg, "123456");
  cfg.apiHost = "meting.example.org";
  cfg.wifiSsid = "Thuis";
  cfg.wifiPassword = "geheim-wifi";
  cfg.adminPassword = "geheim123";
  cfg.apiKey = "sleutel";
  cfg.bufferEnabled = true;
  return cfg;
}

void fakeRandom(uint8_t* out, size_t len) { std::memset(out, 0x5A, len); }

const ota::TrustedPublicKey kKeys[] = {
    {"test-active", kActivePoint, false},
    {"test-standby", kStandbyPoint, false},
    {"test-revoked", kRevokedPoint, true},
};

}  // namespace

void test_config_input() {
  Random rnd(1);
  const DeviceConfig base = sampleConfig();
  const std::string baseJson = toJson(base);
  std::string exported;
  serializeConfigExportJson(base, exported);
  uint32_t accepted = 0;
  for (int i = 0; i < 20000; ++i) {
    const bool import = (i % 2) == 0;
    const std::string input =
        i % 50 == 0 ? randomBytes(rnd, 512) : mutate(rnd, import ? exported : baseJson);
    DeviceConfig cfg = base;
    std::string err;
    const bool ok = import ? deserializeConfigImportJson(input, cfg, err)
                           : deserializeConfigJson(input, cfg, true, err);
    if (!ok) {
      // A refused configuration changes nothing and gives a reason.
      TEST_ASSERT_FALSE(err.empty());
      TEST_ASSERT_EQUAL_STRING(baseJson.c_str(), toJson(cfg).c_str());
      continue;
    }
    ++accepted;
    if (import) {
      TEST_ASSERT_EQUAL_STRING("geheim123", cfg.adminPassword.c_str());
      // A WiFi password only belongs to its own network.
      TEST_ASSERT_EQUAL_STRING(cfg.wifiSsid == "Thuis" ? "geheim-wifi" : "",
                               cfg.wifiPassword.c_str());
    }
    TEST_ASSERT_TRUE(cfg.intervalSec >= 30 && cfg.intervalSec <= 86400);
    TEST_ASSERT_TRUE(cfg.timeoutSec >= 3 && cfg.timeoutSec <= 60);
    TEST_ASSERT_TRUE(cfg.otaCheckDays >= 1 && cfg.otaCheckDays <= 93);
    TEST_ASSERT_TRUE(cfg.otaChannel == "stable" || cfg.otaChannel == "beta");
    // What was accepted can be stored and read back after a restart.
    DeviceConfig reloaded;
    initDefaultConfig(reloaded, "123456");
    TEST_ASSERT_TRUE_MESSAGE(deserializeConfigJson(toJson(cfg), reloaded, false, err, false),
                             err.c_str());
  }
  TEST_ASSERT_GREATER_THAN(100, accepted);
}

void test_damaged_config_file_never_crashes_boot() {
  Random rnd(2);
  const std::string stored = toJson(sampleConfig());
  for (int i = 0; i < 10000; ++i) {
    DeviceConfig cfg;
    initDefaultConfig(cfg, "123456");
    std::string err;
    deserializeConfigJson(mutate(rnd, stored), cfg, false, err, false);
    sanitizeConfig(cfg);
    TEST_ASSERT_TRUE(cfg.intervalSec >= 30 && cfg.intervalSec <= 86400);
  }
}

void test_manifest() {
  Random rnd(3);
  const std::string original = kManifestStable;
  ota::SignedManifestV2 m;
  TEST_ASSERT_TRUE(ota::parseSignedManifestV2(original, m));
  const std::string signedPayload = ota::buildCanonicalManifestV2Payload(m);
  uint32_t parsed = 0;
  for (int i = 0; i < 3000; ++i) {
    ota::SignedManifestV2 candidate;
    if (!ota::parseSignedManifestV2(mutate(rnd, original), candidate)) continue;
    ++parsed;
    const ota::OtaSigStatus st = ota::verifySignedManifestV2(candidate, "stable", kKeys, 3);
    // Only whitespace and unsigned fields may differ from what was signed.
    if (st == ota::OtaSigStatus::Valid) {
      TEST_ASSERT_EQUAL_STRING(signedPayload.c_str(),
                               ota::buildCanonicalManifestV2Payload(candidate).c_str());
    }
  }
  TEST_ASSERT_GREATER_THAN(100, parsed);
}

void test_signed_firmware() {
  Random rnd(4);
  const std::string original(reinterpret_cast<const char*>(kSignedImage), sizeof(kSignedImage));
  for (int i = 0; i < 1500; ++i) {
    const bool unchanged = i % 10 == 0;
    const std::string file = unchanged ? original : mutate(rnd, original);
    ota::FirmwareTrailerSplitter splitter;
    splitter.reset();
    std::string written;
    const auto sink = [&](const uint8_t* d, size_t len) {
      written.append(reinterpret_cast<const char*>(d), len);
      return true;
    };
    for (size_t off = 0; off < file.size();) {
      const size_t n = std::min<size_t>(1 + rnd.below(700), file.size() - off);
      TEST_ASSERT_TRUE(splitter.feed(reinterpret_cast<const uint8_t*>(file.data()) + off, n, sink));
      off += n;
    }
    ota::FirmwareTrailerInfo info;
    const bool valid = splitter.finish("esp32", kKeys, 3, info) == ota::OtaSigStatus::Valid;
    TEST_ASSERT_EQUAL(file == original, valid);
    if (valid) {
      TEST_ASSERT_TRUE(written == original.substr(0, original.size() - ota::kFwTrailerBytes));
    }
  }
}

void test_firmware_header() {
  Random rnd(5);
  static const char* kTargets[] = {"esp8266-nodemcu", "esp8266-1m", "esp32", "esp32-s3", "", "x"};
  for (int i = 0; i < 50000; ++i) {
    std::string data = randomBytes(rnd, 48);
    if (!data.empty() && rnd.below(2)) data[0] = static_cast<char>(0xE9);
    std::string err;
    const bool ok = ota::validateFirmwareImageHeader(
        reinterpret_cast<const uint8_t*>(data.data()), data.size(), kTargets[i % 6], err);
    TEST_ASSERT_TRUE(ok || !err.empty());
    if (data.size() < ota::kFwHeaderCheckBytes) TEST_ASSERT_FALSE(ok);
  }
}

void test_authorization_header() {
  Random rnd(6);
  security::HttpAuthenticator auth("OpenTempNode Admin", fakeRandom);
  auth.challenge(false);
  const std::string digest =
      "Digest username=\"admin\", realm=\"OpenTempNode Admin\", "
      "nonce=\"5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a\", uri=\"/api/status\", algorithm=MD5, "
      "response=\"00000000000000000000000000000000\", qop=auth, nc=00000001, cnonce=\"abc\"";
  const std::string basic = "Basic YWRtaW46Zm91dA==";  // admin:fout
  for (int i = 0; i < 20000; ++i) {
    const std::string header =
        i % 20 == 0 ? randomBytes(rnd, 300) : mutate(rnd, i % 4 == 0 ? basic : digest);
    TEST_ASSERT_NOT_EQUAL(static_cast<int>(security::HttpAuthResult::Ok),
                          static_cast<int>(auth.check(header, "GET", "/api/status", "admin",
                                                      "geheim123")));
  }
}

void test_buffer_snapshot() {
  Random rnd(7);
  TelemetryBuffer source;
  source.enable(16);
  for (uint32_t i = 0; i < 16; ++i) {
    TelemetrySample s;
    s.epoch = 1800000000UL + i;
    source.push(s);
  }
  const std::string snapshot = source.serialize("node");
  for (int i = 0; i < 5000; ++i) {
    TelemetryBuffer b;
    b.enable(8);
    const std::string data = mutate(rnd, snapshot);
    TEST_ASSERT_EQUAL(data == snapshot, b.restore(data, "node"));
    TEST_ASSERT_LESS_OR_EQUAL(8, b.size());
  }
}

void test_small_parsers() {
  Random rnd(8);
  SerialCommandReader serial;
  for (int i = 0; i < 20000; ++i) {
    const std::string text = i % 2 ? randomBytes(rnd, 200) : mutate(rnd, "OTN-1.5.3-beta.1");
    for (char c : text) serial.feedByte(c);
    ota::isNewerVersion("OTN-1.5.3", text);
    ota::resolveManifestUrl(text, "stable");
    ota::isValidSha256Hex(text);
    classifyApiResponse(static_cast<int>(rnd.below(1200)) - 300, i % 3 == 0, text);
    isValidHost(text);
    std::vector<uint8_t> decoded;
    ota::decodeBase64Strict(text, decoded);
    uint8_t raw[security::kP256SignatureBytes];
    ota::ecdsaDerToRaw(reinterpret_cast<const uint8_t*>(text.data()), text.size(), raw);
  }
  // The reader still works after garbage.
  serial.feedByte('\n');
  bool matched = false;
  for (char c : std::string("OTN?AP\n")) matched = serial.feedByte(c) || matched;
  TEST_ASSERT_TRUE(matched);
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_config_input);
  RUN_TEST(test_damaged_config_file_never_crashes_boot);
  RUN_TEST(test_manifest);
  RUN_TEST(test_signed_firmware);
  RUN_TEST(test_firmware_header);
  RUN_TEST(test_authorization_header);
  RUN_TEST(test_buffer_snapshot);
  RUN_TEST(test_small_parsers);
  return UNITY_END();
}
