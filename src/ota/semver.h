#pragma once

#include <cstdint>
#include <string>

namespace otn {
namespace ota {

struct SemVer {
  uint16_t major = 0;
  uint16_t minor = 0;
  uint16_t patch = 0;
  std::string prerelease;  // Empty = stable release (ranks higher than prerelease)
  bool valid = false;
};

// Parses versions like "OTN-1.1.0", "v1.2.3-beta.1", "1.0.0-rc.2".
SemVer parseSemVer(const std::string& raw);

// Returns -1 if a < b, 0 if equal, +1 if a > b.
int compareSemVer(const SemVer& a, const SemVer& b);

// Returns true strictly when candidate represents a newer valid version than current.
bool isNewerVersion(const std::string& current, const std::string& candidate);

// Builds effective manifest URL from base URL or explicit .json URL and channel.
// Example: base "https://domein.nl/ota" + "beta" -> "https://domein.nl/ota/beta-v2.json"
// (signed v2 manifest; the unsigned stable.json/beta.json only serve firmware before OTN-1.5.3).
std::string resolveManifestUrl(const std::string& configuredUrl, const std::string& channel);

}  // namespace ota
}  // namespace otn
