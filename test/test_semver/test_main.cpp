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
}

void test_resolve_manifest_url() {
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/ota/stable.json",
                           resolveManifestUrl("https://domein.nl/ota", "stable").c_str());
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/ota/beta.json",
                           resolveManifestUrl("https://domein.nl/ota/", "beta").c_str());
  TEST_ASSERT_EQUAL_STRING("https://domein.nl/custom.json",
                           resolveManifestUrl("https://domein.nl/custom.json", "beta").c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_semver_comparison_and_prerelease);
  RUN_TEST(test_resolve_manifest_url);
  return UNITY_END();
}
