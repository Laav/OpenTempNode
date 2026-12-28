#include <unity.h>

#include "ota/semver.h"

using namespace otn::ota;

void test_semver_comparison_and_prerelease() {
  TEST_ASSERT_TRUE(isNewerVersion("OTN-1.0.0", "OTN-1.1.0"));
  TEST_ASSERT_TRUE(isNewerVersion("OTN-1.0.0", "OTN-1.1.0-beta.1"));
  TEST_ASSERT_TRUE(isNewerVersion("OTN-1.1.0-beta.1", "OTN-1.1.0-beta.2"));
  TEST_ASSERT_TRUE(isNewerVersion("OTN-1.1.0-beta.2", "OTN-1.1.0"));
  TEST_ASSERT_FALSE(isNewerVersion("OTN-1.1.0", "OTN-1.1.0-beta.9"));
  TEST_ASSERT_FALSE(isNewerVersion("OTN-1.1.0", "OTN-1.1.0"));
  TEST_ASSERT_FALSE(isNewerVersion("OTN-1.1.0", "OTN-1.0.9"));
  TEST_ASSERT_FALSE(isNewerVersion("OTN-1.1.0", "invalid"));
  // Overflow-safe numeric prerelease comparison (far beyond LONG_MAX).
  TEST_ASSERT_TRUE(isNewerVersion("OTN-1.0.0-9999999999999999999999999",
                                  "OTN-1.0.0-10000000000000000000000000"));
  TEST_ASSERT_FALSE(isNewerVersion("OTN-1.0.0-0010", "OTN-1.0.0-9"));
  TEST_ASSERT_TRUE(isNewerVersion("OTN-1.0.0-009", "OTN-1.0.0-10"));
}

void test_resolve_manifest_url() {
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/ota/stable-v2.json",
                           resolveManifestUrl("https://domein.nl/ota", "stable").c_str());
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/ota/beta-v2.json",
                           resolveManifestUrl("https://domein.nl/ota/", "beta").c_str());
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/custom.json",
                           resolveManifestUrl("https://domein.nl/custom.json", "beta").c_str());
  // Explicit legacy manifest URLs move to the signed manifest next to them.
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/ota/stable-v2.json",
                           resolveManifestUrl("https://domein.nl/ota/stable.json", "stable").c_str());
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/ota/beta-v2.json",
                           resolveManifestUrl("https://domein.nl/ota/beta-v2.json", "beta").c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_semver_comparison_and_prerelease);
  RUN_TEST(test_resolve_manifest_url);
  return UNITY_END();
}
