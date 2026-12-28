#include "security/hmac_helper.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <memory>

namespace otn {
namespace security {

namespace {

constexpr uint32_t kRoundConstants[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

inline uint32_t rotr(uint32_t x, uint32_t n) {
  return (x >> n) | (x << (32u - n));
}

void secureWipe(void* ptr, size_t len) {
  volatile uint8_t* p = static_cast<volatile uint8_t*>(ptr);
  while (len--) {
    *p++ = 0;
  }
}

std::string bytesToHex(const uint8_t* data, size_t len) {
  std::string out;
  out.resize(len * 2);
  static const char* kHex = "0123456789abcdef";
  for (size_t i = 0; i < len; ++i) {
    out[i * 2] = kHex[(data[i] >> 4) & 0x0F];
    out[i * 2 + 1] = kHex[data[i] & 0x0F];
  }
  return out;
}

}  // namespace

Sha256::Sha256() {
  state_[0] = 0x6a09e667u;
  state_[1] = 0xbb67ae85u;
  state_[2] = 0x3c6ef372u;
  state_[3] = 0xa54ff53au;
  state_[4] = 0x510e527fu;
  state_[5] = 0x9b05688cu;
  state_[6] = 0x1f83d9abu;
  state_[7] = 0x5be0cd19u;
}

void Sha256::transform(const uint8_t block[64]) {
  // Rotating 16-word schedule reduces stack frame by 192 bytes on ESP8266 cont-stack.
  uint32_t w[16];
  uint32_t a = state_[0];
  uint32_t b = state_[1];
  uint32_t c = state_[2];
  uint32_t d = state_[3];
  uint32_t e = state_[4];
  uint32_t f = state_[5];
  uint32_t g = state_[6];
  uint32_t h = state_[7];

  for (size_t i = 0; i < 64; ++i) {
    uint32_t wi;
    if (i < 16) {
      wi = (static_cast<uint32_t>(block[i * 4]) << 24) |
           (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
           (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
           static_cast<uint32_t>(block[i * 4 + 3]);
    } else {
      const uint32_t w15 = w[(i - 15) & 15];
      const uint32_t w2 = w[(i - 2) & 15];
      const uint32_t s0 = rotr(w15, 7) ^ rotr(w15, 18) ^ (w15 >> 3);
      const uint32_t s1 = rotr(w2, 17) ^ rotr(w2, 19) ^ (w2 >> 10);
      wi = w[(i - 16) & 15] + s0 + w[(i - 7) & 15] + s1;
    }
    w[i & 15] = wi;

    const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
    const uint32_t ch = (e & f) ^ ((~e) & g);
    const uint32_t temp1 = h + S1 + ch + kRoundConstants[i] + wi;
    const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
    const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    const uint32_t temp2 = S0 + maj;

    h = g;
    g = f;
    f = e;
    e = d + temp1;
    d = c;
    c = b;
    b = a;
    a = temp1 + temp2;
  }

  state_[0] += a;
  state_[1] += b;
  state_[2] += c;
  state_[3] += d;
  state_[4] += e;
  state_[5] += f;
  state_[6] += g;
  state_[7] += h;
}

void Sha256::update(const uint8_t* data, size_t len) {
  bitLen_ += static_cast<uint64_t>(len) * 8ULL;
  while (len > 0) {
    size_t copyLen = 64 - bufferLen_;
    if (copyLen > len) copyLen = len;
    std::memcpy(buffer_ + bufferLen_, data, copyLen);
    bufferLen_ += copyLen;
    data += copyLen;
    len -= copyLen;
    if (bufferLen_ == 64) {
      transform(buffer_);
      bufferLen_ = 0;
    }
  }
}

void Sha256::update(const std::string& data) {
  update(reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

void Sha256::final(uint8_t outDigest[32]) {
  buffer_[bufferLen_++] = 0x80;
  if (bufferLen_ > 56) {
    while (bufferLen_ < 64) buffer_[bufferLen_++] = 0;
    transform(buffer_);
    bufferLen_ = 0;
  }
  while (bufferLen_ < 56) buffer_[bufferLen_++] = 0;

  for (int i = 7; i >= 0; --i) {
    buffer_[bufferLen_++] = static_cast<uint8_t>((bitLen_ >> (i * 8)) & 0xFF);
  }
  transform(buffer_);

  for (size_t i = 0; i < 8; ++i) {
    outDigest[i * 4] = static_cast<uint8_t>((state_[i] >> 24) & 0xFF);
    outDigest[i * 4 + 1] = static_cast<uint8_t>((state_[i] >> 16) & 0xFF);
    outDigest[i * 4 + 2] = static_cast<uint8_t>((state_[i] >> 8) & 0xFF);
    outDigest[i * 4 + 3] = static_cast<uint8_t>(state_[i] & 0xFF);
  }
}

std::string Sha256::finalHex() {
  uint8_t digest[32];
  final(digest);
  std::string hex = bytesToHex(digest, sizeof(digest));
  secureWipe(digest, sizeof(digest));
  return hex;
}

void Sha256::clear() {
  secureWipe(state_, sizeof(state_));
  secureWipe(buffer_, sizeof(buffer_));
  bitLen_ = 0;
  bufferLen_ = 0;
}

std::string sha256Hex(const std::string& input) {
  Sha256 h;
  h.update(input);
  std::string hex = h.finalHex();
  h.clear();
  return hex;
}

std::string hmacSha256Hex(const std::string& key, const std::string& message) {
  // Keep pad buffer and Sha256 state on the heap to spare ESP8266 4KB cont-stack.
  struct HmacScratch {
    uint8_t pad[64];
    uint8_t innerDigest[32];
    Sha256 hash;
  };
  std::unique_ptr<HmacScratch> s(new HmacScratch());
  std::memset(s->pad, 0, sizeof(s->pad));

  if (key.size() > 64) {
    s->hash.update(key);
    s->hash.final(s->pad);
    s->hash = Sha256();
  } else {
    std::memcpy(s->pad, key.data(), key.size());
  }

  for (size_t i = 0; i < 64; ++i) s->pad[i] ^= 0x36;
  s->hash.update(s->pad, sizeof(s->pad));
  s->hash.update(message);
  s->hash.final(s->innerDigest);

  for (size_t i = 0; i < 64; ++i) s->pad[i] ^= (0x36 ^ 0x5c);
  s->hash = Sha256();
  s->hash.update(s->pad, sizeof(s->pad));
  s->hash.update(s->innerDigest, sizeof(s->innerDigest));
  std::string result = s->hash.finalHex();
  s->hash.clear();
  secureWipe(s->pad, sizeof(s->pad));
  secureWipe(s->innerDigest, sizeof(s->innerDigest));
  return result;
}

std::string buildHmacSigningInput(const std::string& timestamp,
                                  const std::string& deviceId,
                                  const std::string& body) {
  std::string out;
  out.reserve(timestamp.size() + 1 + deviceId.size() + 1 + body.size());
  out += timestamp;
  out.push_back('.');
  out += deviceId;
  out.push_back('.');
  out += body;
  return out;
}

std::string buildHmacSigningInputForMode(const std::string& authMode,
                                         const std::string& timestamp,
                                         const std::string& deviceId,
                                         const std::string& body) {
  if (authMode == "hmac_only") {
    return buildHmacSigningInput(timestamp, deviceId, body);
  }
  // Legacy "bearer" mode keeps "<timestamp>.<body>" so existing servers keep working.
  std::string out;
  out.reserve(timestamp.size() + 1 + body.size());
  out += timestamp;
  out.push_back('.');
  out += body;
  return out;
}

std::string formatRandomApPassword(const uint8_t randomBytes[10]) {
  // Unambiguous alphabet (excludes 0/O/1/I/l) so the 10-char WPA2 password is easy to read.
  // 55 chars; modulo bias is < 1% and every character carries > 5.7 bits from the hardware RNG.
  static const char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz23456789";
  constexpr size_t kAlphaLen = sizeof(kAlphabet) - 1;
  std::string out;
  out.reserve(10);
  for (size_t i = 0; i < 10; ++i) {
    out.push_back(kAlphabet[randomBytes[i] % kAlphaLen]);
  }
  return out;
}

std::string toLowerAscii(const std::string& in) {
  std::string out = in;
  for (char& c : out) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return out;
}

void wipeString(std::string& secret) {
  if (!secret.empty()) secureWipe(&secret[0], secret.size());
  secret.clear();
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.size(); ++i) {
    diff |= static_cast<uint8_t>(a[i] ^ b[i]);
  }
  return diff == 0;
}

}  // namespace security
}  // namespace otn
