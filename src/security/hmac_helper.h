#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace otn {
namespace security {

// Pure C++ SHA-256 (FIPS 180-4) — zero external dependencies, works on
// ESP8266, ESP32, ESP32-S3, and native host unit tests identically.
class Sha256 {
 public:
  Sha256();
  void update(const uint8_t* data, size_t len);
  void update(const std::string& data);
  void final(uint8_t outDigest[32]);
  std::string finalHex();
  void clear();

 private:
  void transform(const uint8_t block[64]);
  uint64_t bitLen_ = 0;
  uint32_t state_[8] = {};
  uint8_t buffer_[64] = {};
  size_t bufferLen_ = 0;
};

std::string sha256Hex(const std::string& input);
std::string hmacSha256Hex(const std::string& key, const std::string& message);
std::string buildHmacSigningInput(const std::string& timestamp,
                                  const std::string& deviceId,
                                  const std::string& body);
std::string buildHmacSigningInputForMode(const std::string& authMode,
                                         const std::string& timestamp,
                                         const std::string& deviceId,
                                         const std::string& body);
std::string formatRandomApPassword(const uint8_t randomBytes[10]);
std::string toLowerAscii(const std::string& in);
// Overwrites a secret before its memory is released.
void wipeString(std::string& secret);
bool constantTimeEquals(const std::string& a, const std::string& b);

}  // namespace security
}  // namespace otn
