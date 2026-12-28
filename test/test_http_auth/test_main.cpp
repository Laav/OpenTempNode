#include <cstdio>
#include <cstring>
#include <string>

#include <unity.h>

#include "security/http_auth.h"

using otn::security::HttpAuthenticator;
using otn::security::HttpAuthResult;
using otn::security::md5Hex;

namespace {

uint8_t g_seed = 0;
void fakeRandom(uint8_t* out, size_t len) {
  ++g_seed;
  for (size_t i = 0; i < len; ++i) out[i] = static_cast<uint8_t>(g_seed * 31 + i);
}

const char* kRealm = "OpenTempNode Admin";

std::string nonceOf(const std::string& challenge) {
  const size_t start = challenge.find("nonce=\"") + 7;
  return challenge.substr(start, challenge.find('"', start) - start);
}

// Acts as the browser.
std::string digest(const std::string& nonce, uint32_t count, const std::string& uri = "/api/status",
                   const std::string& method = "GET", const std::string& user = "admin",
                   const std::string& password = "geheim123") {
  char nc[9];
  std::snprintf(nc, sizeof(nc), "%08x", static_cast<unsigned>(count));
  const std::string ha1 = md5Hex(user + ":" + kRealm + ":" + password);
  const std::string ha2 = md5Hex(method + ":" + uri);
  const std::string response = md5Hex(ha1 + ":" + nonce + ":" + nc + ":abc:auth:" + ha2);
  return "Digest username=\"" + user + "\", realm=\"" + kRealm + "\", nonce=\"" + nonce +
         "\", uri=\"" + uri + "\", algorithm=MD5, response=\"" + response + "\", qop=auth, nc=" +
         nc + ", cnonce=\"abc\"";
}

HttpAuthResult get(HttpAuthenticator& a, const std::string& header) {
  return a.check(header, "GET", "/api/status", "admin", "geheim123");
}

void expect(HttpAuthResult expected, HttpAuthResult actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

}  // namespace

void test_rfc7616_md5_example() {
  // The example nonce was not issued by this device: valid credentials, unknown nonce.
  HttpAuthenticator a("http-auth@example.org", fakeRandom);
  const std::string header =
      "Digest username=\"Mufasa\", realm=\"http-auth@example.org\", uri=\"/dir/index.html\", "
      "algorithm=MD5, nonce=\"7ypf/xlj9XXwfDPEoM4URrv/xwf94BcCAzFZH4GiTo0v\", nc=00000001, "
      "cnonce=\"f2/wE4q74E6zIJEtWaHKaf5wv/H5QzzpXusqGemxURZJ\", qop=auth, "
      "response=\"8ca523f5e9506fed4657c9700eebdbec\", "
      "opaque=\"FQhe/qaU925kfnzjCev0ciny7QMkPqMAFRtzCUYo5tdS\"";
  expect(HttpAuthResult::Stale, a.check(header, "GET", "/dir/index.html", "Mufasa", "Circle of Life"));
  expect(HttpAuthResult::BadCredentials,
         a.check(header, "GET", "/dir/index.html", "Mufasa", "Circle of life"));
}

void test_digest_login_and_replay() {
  HttpAuthenticator a(kRealm, fakeRandom);
  const std::string nonce = nonceOf(a.challenge(false));
  const std::string first = digest(nonce, 1);
  expect(HttpAuthResult::Ok, get(a, first));
  expect(HttpAuthResult::Stale, get(a, first));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 2)));
}

void test_digest_accepts_out_of_order_counters_once() {
  HttpAuthenticator a(kRealm, fakeRandom);
  const std::string nonce = nonceOf(a.challenge(false));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 1)));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 4)));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 3)));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 2)));
  expect(HttpAuthResult::Stale, get(a, digest(nonce, 3)));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 100)));
  expect(HttpAuthResult::Stale, get(a, digest(nonce, 4)));   // Outside the window
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 69)));     // Just inside
  expect(HttpAuthResult::Stale, get(a, digest(nonce, 68)));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 0xFFFFFFFFU)));
}

void test_digest_rejects_wrong_credentials_and_other_request() {
  HttpAuthenticator a(kRealm, fakeRandom);
  const std::string nonce = nonceOf(a.challenge(false));
  expect(HttpAuthResult::BadCredentials, get(a, digest(nonce, 1, "/api/status", "GET", "admin", "fout")));
  expect(HttpAuthResult::BadCredentials, get(a, digest(nonce, 1, "/api/status", "GET", "root")));
  // Captured GET cannot be turned into a POST or used for another path.
  expect(HttpAuthResult::BadCredentials,
         a.check(digest(nonce, 1), "POST", "/api/status", "admin", "geheim123"));
  expect(HttpAuthResult::Malformed,
         a.check(digest(nonce, 1), "GET", "/api/config", "admin", "geheim123"));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 1, "/api/status?x=1")));
}

void test_malformed_headers() {
  HttpAuthenticator a(kRealm, fakeRandom);
  const std::string nonce = nonceOf(a.challenge(false));
  expect(HttpAuthResult::Missing, get(a, ""));
  expect(HttpAuthResult::Malformed, get(a, "Bearer abc"));
  expect(HttpAuthResult::Malformed, get(a, "Digest"));
  expect(HttpAuthResult::Malformed, get(a, "Digest username=\"admin"));
  expect(HttpAuthResult::Malformed, get(a, "Digest " + std::string(5000, 'a')));
  expect(HttpAuthResult::Malformed, get(a, digest(nonce, 1) + ", nonce=\"" + nonce + "\""));
  expect(HttpAuthResult::Malformed, get(a, digest(nonce, 0)));
  std::string noQop = digest(nonce, 1);
  noQop.replace(noQop.find("qop=auth"), 8, "qop=none");
  expect(HttpAuthResult::Malformed, get(a, noQop));
  std::string sha = digest(nonce, 1);
  sha.replace(sha.find("algorithm=MD5"), 13, "algorithm=SHA");
  expect(HttpAuthResult::Malformed, get(a, sha));
}

void test_basic_still_works_but_is_not_offered() {
  HttpAuthenticator a(kRealm, fakeRandom);
  expect(HttpAuthResult::Ok, get(a, "Basic YWRtaW46Z2VoZWltMTIz"));  // admin:geheim123
  expect(HttpAuthResult::Ok, get(a, "basic YWRtaW46Z2VoZWltMTIz"));
  expect(HttpAuthResult::BadCredentials, get(a, "Basic YWRtaW46Zm91dA=="));
  expect(HttpAuthResult::BadCredentials, get(a, "Basic !!!"));
  const std::string challenge = a.challenge(true);
  TEST_ASSERT_EQUAL_INT(0, challenge.compare(0, 7, "Digest "));
  TEST_ASSERT_TRUE(challenge.find("stale=true") != std::string::npos);
  TEST_ASSERT_TRUE(challenge.find("Basic") == std::string::npos);
}

void test_challenge_flood_keeps_active_login() {
  HttpAuthenticator a(kRealm, fakeRandom);
  const std::string nonce = nonceOf(a.challenge(false));
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 1)));
  for (int i = 0; i < 100; ++i) a.challenge(false);
  expect(HttpAuthResult::Ok, get(a, digest(nonce, 2)));
  // The newest challenge is usable as well.
  const std::string fresh = nonceOf(a.challenge(false));
  expect(HttpAuthResult::Ok, get(a, digest(fresh, 1)));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rfc7616_md5_example);
  RUN_TEST(test_digest_login_and_replay);
  RUN_TEST(test_digest_accepts_out_of_order_counters_once);
  RUN_TEST(test_digest_rejects_wrong_credentials_and_other_request);
  RUN_TEST(test_malformed_headers);
  RUN_TEST(test_basic_still_works_but_is_not_offered);
  RUN_TEST(test_challenge_flood_keeps_active_login);
  return UNITY_END();
}
