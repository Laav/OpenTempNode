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

uint32_t parseIpv4(const std::string& text) {
  uint32_t out = 0;
  size_t pos = 0;
  for (int part = 0; part < 4; ++part) {
    if (part > 0 && (pos >= text.size() || text[pos++] != '.')) return 0;
    uint32_t value = 0;
    size_t digits = 0;
    while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos])) && digits < 4) {
      value = value * 10 + static_cast<uint32_t>(text[pos++] - '0');
      ++digits;
    }
    if (digits == 0 || digits > 3 || value > 255) return 0;
    out |= value << (8 * part);
  }
  return pos == text.size() ? out : 0;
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

const char* wifiPhaseName(WifiPhase phase) {
  switch (phase) {
    case WifiPhase::NotConfigured: return "not_configured";
    case WifiPhase::Connecting: return "connecting";
    case WifiPhase::WaitingForIp: return "waiting_ip";
    case WifiPhase::Connected: return "connected";
    case WifiPhase::ConnectionLost: return "lost";
    case WifiPhase::SetupAp: return "setup_ap";
    case WifiPhase::FallbackAp: return "fallback_ap";
    case WifiPhase::ApSession: return "ap_session";
    case WifiPhase::Reconnecting: return "reconnecting";
    case WifiPhase::TestingConfig: return "testing";
    case WifiPhase::RestoringConfig: return "restoring";
  }
  return "";
}

const char* wifiFailName(WifiFail fail) {
  switch (fail) {
    case WifiFail::None: return "none";
    case WifiFail::NoSsid: return "not_found";
    case WifiFail::AuthFailed: return "auth_failed";
    case WifiFail::NoIp: return "no_ip";
    case WifiFail::Timeout: return "timeout";
    case WifiFail::Lost: return "lost";
  }
  return "";
}

const char* wifiTestName(WifiTest test) {
  switch (test) {
    case WifiTest::None: return "none";
    case WifiTest::Running: return "running";
    case WifiTest::Ok: return "ok";
    case WifiTest::Failed: return "failed";
  }
  return "";
}

const char* wifiSecurityName(WifiSecurity security) {
  switch (security) {
    case WifiSecurity::Unknown: return "?";
    case WifiSecurity::Open: return "open";
    case WifiSecurity::Wep: return "WEP";
    case WifiSecurity::Wpa: return "WPA";
    case WifiSecurity::Wpa2: return "WPA2";
    case WifiSecurity::WpaWpa2: return "WPA/WPA2";
    case WifiSecurity::Wpa3: return "WPA3";
    case WifiSecurity::Enterprise: return "Enterprise";
  }
  return "";
}

}  // namespace otn
