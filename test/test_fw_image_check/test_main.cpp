#include <unity.h>

#include <cstdint>
#include <string>

#include "ota/fw_image_check.h"

using namespace otn::ota;

namespace {

// Real leading 40 bytes captured from OTN-1.3.1 release binaries.
const uint8_t kEsp8266NodeMcuHdr[40] = {
    0xE9, 0x02, 0x02, 0x40, 0x80, 0xF4, 0x10, 0x40, 0x00, 0xF0,
    0x10, 0x40, 0x60, 0x0D, 0x00, 0x00, 0x00, 0x80, 0xFE, 0x3F,
    0x00, 0x90, 0xFE, 0x3F, 0x1C, 0x4B, 0x00, 0x40, 0xB8, 0x20,
    0xFF, 0x3F, 0xCC, 0x24, 0x00, 0x40, 0xFF, 0xBF, 0x00, 0x00};

const uint8_t kEsp8266OneMHdr[40] = {
    0xE9, 0x02, 0x00, 0x20, 0x80, 0xF4, 0x10, 0x40, 0x00, 0xF0,
    0x10, 0x40, 0x60, 0x0D, 0x00, 0x00, 0x00, 0x80, 0xFE, 0x3F,
    0x00, 0x90, 0xFE, 0x3F, 0x1C, 0x4B, 0x00, 0x40, 0xB8, 0x20,
    0xFF, 0x3F, 0xCC, 0x24, 0x00, 0x40, 0xFF, 0xBF, 0x00, 0x00};

const uint8_t kEsp32DevHdr[40] = {
    0xE9, 0x06, 0x02, 0x20, 0x10, 0x1F, 0x08, 0x40, 0xEE, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x20, 0x00, 0x40, 0x3F, 0x08, 0x3A,
    0x04, 0x00, 0x32, 0x54, 0xCD, 0xAB, 0x00, 0x00, 0x00, 0x00};

const uint8_t kEsp32DevMergedHdr[40] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

const uint8_t kEsp32S3Hdr[40] = {
    0xE9, 0x06, 0x02, 0x3F, 0x5C, 0x5E, 0x37, 0x40, 0xEE, 0x00,
    0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x20, 0x00, 0x10, 0x3C, 0x64, 0x5C,
    0x04, 0x00, 0x32, 0x54, 0xCD, 0xAB, 0x00, 0x00, 0x00, 0x00};

const uint8_t kEsp32S3MergedHdr[40] = {
    0xE9, 0x03, 0x02, 0x3F, 0x9C, 0x88, 0x3C, 0x40, 0xEE, 0x00,
    0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x20, 0x28, 0xCE, 0x3F, 0x50, 0x10,
    0x00, 0x00, 0x50, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};

}  // namespace

void test_matching_targets_pass() {
  std::string err;
  TEST_ASSERT_TRUE(validateFirmwareImageHeader(kEsp8266NodeMcuHdr, sizeof(kEsp8266NodeMcuHdr), "esp8266-nodemcu", err));
  TEST_ASSERT_TRUE(err.empty());
  TEST_ASSERT_TRUE(validateFirmwareImageHeader(kEsp8266OneMHdr, sizeof(kEsp8266OneMHdr), "esp8266-1m", err));
  TEST_ASSERT_TRUE(validateFirmwareImageHeader(kEsp32DevHdr, sizeof(kEsp32DevHdr), "esp32", err));
  TEST_ASSERT_TRUE(validateFirmwareImageHeader(kEsp32S3Hdr, sizeof(kEsp32S3Hdr), "esp32-s3", err));
}

void test_cross_target_mismatches_rejected() {
  std::string err;
  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp8266NodeMcuHdr, sizeof(kEsp8266NodeMcuHdr), "esp32", err));
  TEST_ASSERT_TRUE(err.find("ESP8266") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp8266NodeMcuHdr, sizeof(kEsp8266NodeMcuHdr), "esp32-s3", err));
  TEST_ASSERT_TRUE(err.find("ESP8266") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32DevHdr, sizeof(kEsp32DevHdr), "esp8266-nodemcu", err));
  TEST_ASSERT_TRUE(err.find("ESP32") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32DevHdr, sizeof(kEsp32DevHdr), "esp32-s3", err));
  TEST_ASSERT_TRUE(err.find("esp32dev") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32S3Hdr, sizeof(kEsp32S3Hdr), "esp32", err));
  TEST_ASSERT_TRUE(err.find("ESP32-S3") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32S3Hdr, sizeof(kEsp32S3Hdr), "esp8266-nodemcu", err));
  TEST_ASSERT_TRUE(err.find("ESP32-S3") != std::string::npos);

  // Same CPU (ESP8266) but wrong flash size layout MUST be rejected.
  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp8266OneMHdr, sizeof(kEsp8266OneMHdr), "esp8266-nodemcu", err));
  TEST_ASSERT_TRUE(err.find("1 MB") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp8266NodeMcuHdr, sizeof(kEsp8266NodeMcuHdr), "esp8266-1m", err));
  TEST_ASSERT_TRUE(err.find("4 MB") != std::string::npos);
}

void test_sha256_hex_validation() {
  TEST_ASSERT_TRUE(isValidSha256Hex("0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789abcdef"));
  TEST_ASSERT_FALSE(isValidSha256Hex("0123456789abcdef"));
  TEST_ASSERT_FALSE(isValidSha256Hex("z123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
}

void test_merged_and_invalid_files_rejected() {
  std::string err;
  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32DevMergedHdr, sizeof(kEsp32DevMergedHdr), "esp32", err));
  TEST_ASSERT_TRUE(err.find("-merged.bin") != std::string::npos);

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32S3MergedHdr, sizeof(kEsp32S3MergedHdr), "esp32-s3", err));
  TEST_ASSERT_TRUE(err.find("bootloader") != std::string::npos);

  const uint8_t gzHdr[36] = {0x1F, 0x8B, 0x08};
  TEST_ASSERT_FALSE(validateFirmwareImageHeader(gzHdr, sizeof(gzHdr), "esp8266-nodemcu", err));
  TEST_ASSERT_TRUE(err.find(".gz") != std::string::npos);

  const uint8_t junk[36] = {0x00, 0x11, 0x22, 0x33};
  TEST_ASSERT_FALSE(validateFirmwareImageHeader(junk, sizeof(junk), "esp32", err));

  TEST_ASSERT_FALSE(validateFirmwareImageHeader(kEsp32DevHdr, 10, "esp32", err));
  TEST_ASSERT_FALSE(validateFirmwareImageHeader(nullptr, 0, "esp32", err));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_matching_targets_pass);
  RUN_TEST(test_cross_target_mismatches_rejected);
  RUN_TEST(test_merged_and_invalid_files_rejected);
  RUN_TEST(test_sha256_hex_validation);
  return UNITY_END();
}
