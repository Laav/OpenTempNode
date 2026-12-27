#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace otn {
namespace ota {

static constexpr size_t kFwHeaderCheckBytes = 36;

// Validates the leading bytes of an uploaded OTA firmware image against the
// running hardware target ("esp8266-nodemcu", "esp8266-1m", "esp32", "esp32-s3").
// Returns true if the header matches; otherwise populates outError with a
// clear Dutch explanation so wrong-board or -merged.bin uploads are rejected
// before flash is erased or written.
bool validateFirmwareImageHeader(const uint8_t* data, size_t len,
                                 const std::string& targetHwName,
                                 std::string& outError);

// Validates that a SHA-256 hex digest string has exact length 64 and contains
// only ASCII hexadecimal characters ([0-9a-fA-F]).
bool isValidSha256Hex(const std::string& hex);

}  // namespace ota
}  // namespace otn
