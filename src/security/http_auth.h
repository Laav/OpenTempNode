#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace otn {
namespace security {

// Platform MD5 (ESP cores: MD5Builder, native tests: PSA). Only used for HTTP Digest.
std::string md5Hex(const std::string& input);

enum class HttpAuthResult : uint8_t {
  Missing = 0,         // No Authorization header
  Ok = 1,
  BadCredentials = 2,  // Counts towards the brute-force lockout
  Stale = 3,           // Correct credentials with an unknown or already used nonce: client retries
  Malformed = 4,
};

// Server side of HTTP Digest authentication (RFC 7616, MD5 with qop=auth).
//
// The browser proves that it knows the password without sending it, and every accepted
// nonce/counter pair works once, so a captured request cannot be replayed. Clients that send
// `Basic` on their own (existing scripts, curl) still work, but the device never asks for it.
class HttpAuthenticator {
 public:
  using RandomFn = void (*)(uint8_t* out, size_t len);

  HttpAuthenticator(const char* realm, RandomFn random) : realm_(realm), random_(random) {}

  // `path` is the request path without query string.
  HttpAuthResult check(const std::string& authorization, const char* method, const std::string& path,
                       const std::string& user, const std::string& password);

  // Issues a new nonce and returns the WWW-Authenticate header value.
  std::string challenge(bool stale);

 private:
  static constexpr size_t kMaxNonces = 6;
  struct Nonce {
    char value[33] = {};
    uint32_t highestCount = 0;  // Highest accepted nc; 0 = issued but not used yet
    uint32_t window = 0;        // Bit i set: nc (highestCount - i) was already accepted
    uint32_t lastUse = 0;
  };

  HttpAuthResult checkBasic(const std::string& encoded, const std::string& user,
                            const std::string& password) const;
  HttpAuthResult checkDigest(const std::string& params, const char* method, const std::string& path,
                             const std::string& user, const std::string& password);
  bool acceptCount(const std::string& nonce, uint32_t count);

  const char* realm_;
  RandomFn random_;
  Nonce nonces_[kMaxNonces];
  uint32_t useCounter_ = 0;
};

}  // namespace security
}  // namespace otn
