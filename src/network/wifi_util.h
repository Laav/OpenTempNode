#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace otn {

constexpr size_t kMaxSsidBytes = 32;
constexpr size_t kMaxScanResults = 20;

// Empty (open network), a WPA passphrase of 8-63 bytes, or a PSK of 64 hex digits.
bool isValidWifiPassword(const std::string& password);
// The hotspot is never open: 8-63 printable ASCII characters.
bool isValidApPassword(const std::string& password);
// Turns a free-form device name into a host name that DHCP servers accept (letters, digits, '-').
std::string toHostname(const std::string& name, const std::string& fallback);

enum class WifiSecurity : uint8_t { Unknown = 0, Open, Wep, Wpa, Wpa2, WpaWpa2, Wpa3, Enterprise };

struct WifiNetwork {
  std::string ssid;
  int16_t rssi = 0;
  uint8_t channel = 0;
  WifiSecurity security = WifiSecurity::Unknown;
};

// Adds a scan result. Several access points of one network become one entry with the best signal;
// hidden networks have no name to choose and are left out.
void addScanResult(std::vector<WifiNetwork>& list, const WifiNetwork& found);
// Strongest first, at most kMaxScanResults.
void finishScanResults(std::vector<WifiNetwork>& list);

}  // namespace otn
