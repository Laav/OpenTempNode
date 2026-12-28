#include "ota/semver.h"

#include <cctype>
#include <cstdlib>
#include <vector>

namespace otn {
namespace ota {

namespace {

std::vector<std::string> split(const std::string& s, char delim) {
  std::vector<std::string> parts;
  size_t start = 0;
  while (start <= s.size()) {
    size_t pos = s.find(delim, start);
    if (pos == std::string::npos) {
      parts.push_back(s.substr(start));
      break;
    }
    parts.push_back(s.substr(start, pos - start));
    start = pos + 1;
  }
  return parts;
}

bool isAllDigits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

int parseUint(const std::string& s, size_t& pos) {
  if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) return -1;
  long val = 0;
  while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
    val = val * 10 + (s[pos] - '0');
    if (val > 65535) return -1;
    ++pos;
  }
  return static_cast<int>(val);
}

int compareNumericStrings(const std::string& a, const std::string& b) {
  size_t ia = 0;
  while (ia + 1 < a.size() && a[ia] == '0') ++ia;
  size_t ib = 0;
  while (ib + 1 < b.size() && b[ib] == '0') ++ib;
  const size_t la = a.size() - ia;
  const size_t lb = b.size() - ib;
  if (la != lb) return (la < lb) ? -1 : 1;
  const int cmp = a.compare(ia, la, b, ib, lb);
  return (cmp < 0) ? -1 : (cmp > 0 ? 1 : 0);
}

int comparePrerelease(const std::string& a, const std::string& b) {
  if (a.empty() && b.empty()) return 0;
  if (a.empty()) return 1;   // Stable > prerelease
  if (b.empty()) return -1;  // Prerelease < stable

  const auto pa = split(a, '.');
  const auto pb = split(b, '.');
  const size_t n = pa.size() < pb.size() ? pa.size() : pb.size();
  for (size_t i = 0; i < n; ++i) {
    if (pa[i] == pb[i]) continue;
    const bool numA = isAllDigits(pa[i]);
    const bool numB = isAllDigits(pb[i]);
    if (numA && numB) {
      const int ncmp = compareNumericStrings(pa[i], pb[i]);
      if (ncmp != 0) return ncmp;
      continue;
    }
    if (numA != numB) return numA ? -1 : 1;  // Numeric < alphanumeric
    return (pa[i] < pb[i]) ? -1 : 1;
  }
  if (pa.size() == pb.size()) return 0;
  return (pa.size() < pb.size()) ? -1 : 1;
}

}  // namespace

SemVer parseSemVer(const std::string& raw) {
  SemVer out;
  std::string s = raw;

  // Strip optional build metadata (+...)
  const size_t plus = s.find('+');
  if (plus != std::string::npos) s.resize(plus);

  // Strip optional prefix ("OTN-", "v", "V")
  if (s.rfind("OTN-", 0) == 0 || s.rfind("otn-", 0) == 0) {
    s = s.substr(4);
  } else if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) {
    s = s.substr(1);
  }

  size_t pos = 0;
  const int maj = parseUint(s, pos);
  if (maj < 0 || pos >= s.size() || s[pos] != '.') return out;
  ++pos;
  const int min = parseUint(s, pos);
  if (min < 0 || pos >= s.size() || s[pos] != '.') return out;
  ++pos;
  const int pat = parseUint(s, pos);
  if (pat < 0) return out;

  out.major = static_cast<uint16_t>(maj);
  out.minor = static_cast<uint16_t>(min);
  out.patch = static_cast<uint16_t>(pat);

  if (pos < s.size()) {
    if (s[pos] != '-') return SemVer{};
    out.prerelease = s.substr(pos + 1);
    if (out.prerelease.empty()) return SemVer{};
  }

  out.valid = true;
  return out;
}

int compareSemVer(const SemVer& a, const SemVer& b) {
  if (a.major != b.major) return (a.major < b.major) ? -1 : 1;
  if (a.minor != b.minor) return (a.minor < b.minor) ? -1 : 1;
  if (a.patch != b.patch) return (a.patch < b.patch) ? -1 : 1;
  return comparePrerelease(a.prerelease, b.prerelease);
}

bool isNewerVersion(const std::string& current, const std::string& candidate) {
  const SemVer cur = parseSemVer(current);
  const SemVer cand = parseSemVer(candidate);
  if (!cur.valid || !cand.valid) return false;
  return compareSemVer(cand, cur) > 0;
}

std::string resolveManifestUrl(const std::string& configuredUrl, const std::string& channel) {
  if (configuredUrl.empty()) return "";
  std::string url = configuredUrl;
  while (!url.empty() && url.back() == '/') {
    url.pop_back();
  }
  const std::string channelName = (channel == "beta") ? "beta" : "stable";
  if (url.size() >= 5 && url.compare(url.size() - 5, 5, ".json") == 0) {
    // Explicit URLs to the unsigned pre-1.5.3 manifests move to their signed counterpart; any other
    // explicit .json URL is used as-is and must serve a signed v2 manifest.
    for (const char* legacy : {"/stable.json", "/beta.json"}) {
      const size_t len = std::char_traits<char>::length(legacy);
      if (url.size() > len && url.compare(url.size() - len, len, legacy) == 0) {
        return url.substr(0, url.size() - 5) + "-v2.json";
      }
    }
    return url;
  }
  return url + "/" + channelName + "-v2.json";
}

}  // namespace ota
}  // namespace otn
