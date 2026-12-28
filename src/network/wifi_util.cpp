#include "network/wifi_util.h"

#include <algorithm>
#include <cctype>

namespace otn {

bool isValidWifiPassword(const std::string& password) {
  if (password.empty()) return true;
  if (password.size() == 64) {
    return std::all_of(password.begin(), password.end(),
                       [](unsigned char c) { return std::isxdigit(c) != 0; });
  }
  return password.size() >= 8 && password.size() <= 63;
}

bool isValidApPassword(const std::string& password) {
  return password.size() >= 8 && password.size() <= 63 &&
         std::all_of(password.begin(), password.end(),
                     [](unsigned char c) { return c >= 0x20 && c <= 0x7E; });
}

std::string toHostname(const std::string& name, const std::string& fallback) {
  constexpr size_t kMaxHostname = 32;
  std::string out;
  for (const char c : name) {
    if (out.size() >= kMaxHostname) break;
    if (std::isalnum(static_cast<unsigned char>(c))) {
      out.push_back(c);
    } else if (!out.empty() && out.back() != '-') {
      out.push_back('-');
    }
  }
  while (!out.empty() && out.back() == '-') out.pop_back();
  return out.empty() ? fallback : out;
}

void addScanResult(std::vector<WifiNetwork>& list, const WifiNetwork& found) {
  if (found.ssid.empty()) return;
  for (WifiNetwork& n : list) {
    if (n.ssid != found.ssid) continue;
    if (found.rssi > n.rssi) n = found;
    return;
  }
  list.push_back(found);
}

void finishScanResults(std::vector<WifiNetwork>& list) {
  std::stable_sort(list.begin(), list.end(),
                   [](const WifiNetwork& a, const WifiNetwork& b) { return a.rssi > b.rssi; });
  if (list.size() > kMaxScanResults) list.resize(kMaxScanResults);
}

}  // namespace otn
