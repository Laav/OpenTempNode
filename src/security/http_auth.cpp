#include "security/http_auth.h"

#include <cctype>
#include <cstring>
#include <vector>

#include "security/base64.h"
#include "security/hmac_helper.h"

#if defined(OTN_NATIVE_TEST)
#include <psa/crypto.h>
#else
#include <MD5Builder.h>
#endif

namespace otn {
namespace security {

namespace {

constexpr size_t kMaxAuthorizationLen = 1024;

bool consumeScheme(const std::string& header, const char* scheme, std::string& rest) {
  const size_t n = std::strlen(scheme);
  if (header.size() <= n || header[n] != ' ') return false;
  for (size_t i = 0; i < n; ++i) {
    if (std::tolower(static_cast<unsigned char>(header[i])) != scheme[i]) return false;
  }
  rest = header.substr(n + 1);
  return true;
}

struct DigestParams {
  std::string username, realm, nonce, uri, response, qop, nc, cnonce, algorithm;

  std::string* field(const std::string& name) {
    if (name == "username") return &username;
    if (name == "realm") return &realm;
    if (name == "nonce") return &nonce;
    if (name == "uri") return &uri;
    if (name == "response") return &response;
    if (name == "qop") return &qop;
    if (name == "nc") return &nc;
    if (name == "cnonce") return &cnonce;
    if (name == "algorithm") return &algorithm;
    return nullptr;
  }
};

// Parses `name=token` and `name="quoted \" string"` pairs; rejects duplicates of known fields.
bool parseDigestParams(const std::string& s, DigestParams& out) {
  size_t i = 0;
  const auto skip = [&]() {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == ',')) ++i;
  };
  for (skip(); i < s.size(); skip()) {
    std::string name;
    while (i < s.size() && s[i] != '=') {
      name.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(s[i++]))));
    }
    if (name.empty() || i >= s.size()) return false;
    ++i;  // '='
    std::string value;
    if (i < s.size() && s[i] == '"') {
      ++i;
      while (i < s.size() && s[i] != '"') {
        if (s[i] == '\\' && ++i >= s.size()) return false;
        value.push_back(s[i++]);
      }
      if (i >= s.size()) return false;
      ++i;  // Closing quote
    } else {
      while (i < s.size() && s[i] != ',' && s[i] != ' ' && s[i] != '\t') value.push_back(s[i++]);
    }
    if (std::string* target = out.field(name)) {
      if (!target->empty()) return false;
      *target = value;
    }
  }
  return true;
}

bool parseNonceCount(const std::string& nc, uint32_t& out) {
  if (nc.size() != 8) return false;
  out = 0;
  for (char c : nc) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (!std::isxdigit(uc)) return false;
    out = (out << 4) | static_cast<uint32_t>(std::isdigit(uc) ? c - '0' : std::tolower(uc) - 'a' + 10);
  }
  return out != 0;
}

}  // namespace

#if defined(OTN_NATIVE_TEST)
std::string md5Hex(const std::string& input) {
  uint8_t digest[16] = {};
  size_t len = 0;
  psa_crypto_init();
  psa_hash_compute(PSA_ALG_MD5, reinterpret_cast<const uint8_t*>(input.data()), input.size(), digest,
                   sizeof(digest), &len);
  static const char* kHex = "0123456789abcdef";
  std::string out;
  for (uint8_t b : digest) {
    out.push_back(kHex[b >> 4]);
    out.push_back(kHex[b & 0x0F]);
  }
  return out;
}
#else
std::string md5Hex(const std::string& input) {
  MD5Builder md5;
  md5.begin();
  md5.add(reinterpret_cast<const uint8_t*>(input.data()), input.size());
  md5.calculate();
  return std::string(md5.toString().c_str());
}
#endif

HttpAuthResult HttpAuthenticator::check(const std::string& authorization, const char* method,
                                        const std::string& path, const std::string& user,
                                        const std::string& password) {
  if (authorization.empty()) return HttpAuthResult::Missing;
  if (authorization.size() > kMaxAuthorizationLen) return HttpAuthResult::Malformed;
  std::string rest;
  if (consumeScheme(authorization, "digest", rest)) {
    return checkDigest(rest, method, path, user, password);
  }
  if (consumeScheme(authorization, "basic", rest)) return checkBasic(rest, user, password);
  return HttpAuthResult::Malformed;
}

HttpAuthResult HttpAuthenticator::checkBasic(const std::string& encoded, const std::string& user,
                                             const std::string& password) const {
  std::vector<uint8_t> decoded;
  if (!decodeBase64Strict(encoded, decoded)) return HttpAuthResult::BadCredentials;
  const std::string provided(decoded.begin(), decoded.end());
  return constantTimeEquals(provided, user + ":" + password) ? HttpAuthResult::Ok
                                                             : HttpAuthResult::BadCredentials;
}

HttpAuthResult HttpAuthenticator::checkDigest(const std::string& params, const char* method,
                                              const std::string& path, const std::string& user,
                                              const std::string& password) {
  DigestParams p;
  uint32_t count = 0;
  if (!parseDigestParams(params, p) || p.nonce.empty() || p.cnonce.empty() || p.uri.empty() ||
      p.response.size() != 32 || p.qop != "auth" || !parseNonceCount(p.nc, count) ||
      (!p.algorithm.empty() && toLowerAscii(p.algorithm) != "md5")) {
    return HttpAuthResult::Malformed;
  }

  const std::string ha1 = md5Hex(user + ":" + realm_ + ":" + password);
  const std::string ha2 = md5Hex(std::string(method) + ":" + p.uri);
  const std::string expected =
      md5Hex(ha1 + ":" + p.nonce + ":" + p.nc + ":" + p.cnonce + ":" + p.qop + ":" + ha2);
  const bool userOk = constantTimeEquals(p.username, user) && p.realm == realm_;
  if (!constantTimeEquals(toLowerAscii(p.response), expected) || !userOk) {
    return HttpAuthResult::BadCredentials;
  }
  // The response covers the URI the client signed; it must be the one that is being requested.
  if (p.uri.substr(0, p.uri.find('?')) != path) return HttpAuthResult::Malformed;
  return acceptCount(p.nonce, count) ? HttpAuthResult::Ok : HttpAuthResult::Stale;
}

bool HttpAuthenticator::acceptCount(const std::string& nonce, uint32_t count) {
  for (Nonce& n : nonces_) {
    if (n.value[0] == '\0' || nonce != n.value) continue;
    if (count > n.highestCount) {
      const uint32_t shift = count - n.highestCount;
      n.window = shift >= 32 ? 1U : (n.window << shift) | 1U;
      n.highestCount = count;
    } else {
      // Parallel browser requests may arrive slightly out of order.
      const uint32_t behind = n.highestCount - count;
      if (behind >= 32 || (n.window & (1U << behind)) != 0) return false;
      n.window |= 1U << behind;
    }
    n.lastUse = ++useCounter_;
    return true;
  }
  return false;
}

std::string HttpAuthenticator::challenge(bool stale) {
  // Replace an empty slot, else the oldest unused nonce, else the least recently used one, so
  // unauthenticated requests cannot push out nonces of a logged-in browser while others remain.
  Nonce* slot = &nonces_[0];
  for (Nonce& n : nonces_) {
    if (n.value[0] == '\0') {
      slot = &n;
      break;
    }
    const bool nUnused = n.highestCount == 0;
    const bool slotUnused = slot->highestCount == 0;
    if ((nUnused && !slotUnused) || (nUnused == slotUnused && n.lastUse < slot->lastUse)) slot = &n;
  }
  *slot = Nonce{};
  uint8_t rnd[16] = {};
  random_(rnd, sizeof(rnd));
  static const char* kHex = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(rnd); ++i) {
    slot->value[i * 2] = kHex[rnd[i] >> 4];
    slot->value[i * 2 + 1] = kHex[rnd[i] & 0x0F];
  }
  slot->lastUse = ++useCounter_;
  return std::string("Digest realm=\"") + realm_ + "\", qop=\"auth\", algorithm=MD5, nonce=\"" +
         slot->value + "\", charset=UTF-8" + (stale ? ", stale=true" : "");
}

}  // namespace security
}  // namespace otn
