#pragma once

#include <cstddef>
#include <cstdint>

namespace otn {
namespace security {

constexpr size_t kP256PointBytes = 65;      // SEC1 uncompressed point (0x04 || X || Y)
constexpr size_t kP256SignatureBytes = 64;  // r || s, 32 bytes big-endian each

enum class EcdsaResult : uint8_t {
  Invalid = 0,      // Malformed key/signature or signature mismatch
  Valid = 1,
  Unavailable = 2,  // Verification could not run (out of memory / crypto init); treat as rejected
};

// Verifies an ECDSA P-256 signature over a SHA-256 digest with the platform's crypto library:
// BearSSL on ESP8266, PSA Crypto (mbedTLS) on ESP32 / ESP32-S3 and in the native tests.
EcdsaResult verifyEcdsaP256(const uint8_t point[kP256PointBytes], const uint8_t digest[32],
                            const uint8_t signature[kP256SignatureBytes]);

}  // namespace security
}  // namespace otn
