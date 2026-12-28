#pragma once

#include <DNSServer.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "network/wifi_machine.h"
#include "network/wifi_util.h"

namespace otn {

// WifiRadio on top of the Arduino WiFi libraries of ESP8266 and ESP32. This is the only file that
// touches the WiFi library for connecting, the hotspot and scanning.
class ArduinoWifiRadio final : public WifiRadio {
 public:
  void begin(const std::string& apSsid, const std::string& apPassword);
  void setHostname(const std::string& hostname);
  void setTxPower(uint8_t dbm);
  void processDns();
  // Two IPv4 addresses replace the DNS servers of the router; nullptr clears all of them.
  void setDns(const uint32_t* servers);
  // Keeps the pointers: the names must stay valid until the next call.
  void startNtp(const char* server1, const char* server2);
  // Answers to http://<name>.local on the local network. Always false on ESP8266: the responder
  // would cost memory there that TLS needs.
  bool mdnsStart(const std::string& name);
  void mdnsStop();

  void staBegin(const std::string& ssid, const std::string& password, bool keepAp) override;
  void staStop() override;
  WifiLink staLink() override;
  bool apStart(bool keepSta) override;
  bool apStop(bool keepSta) override;
  bool apHealthy() override;
  uint8_t apClients() override;
  void reset() override;
  bool scanStart() override;
  WifiScan scanPoll() override;
  void scanStop() override;
  uint32_t random() override;

  // Results of the last successful scan; the caller takes them over.
  std::vector<WifiNetwork> takeScanResults() { return std::move(scanResults_); }

  bool staUp() const;
  std::string staIp() const;
  std::string staSsid() const;
  std::string apIp() const;
  int32_t rssi() const;
  uint8_t channel() const;
  const char* modeName() const;  // "off", "sta", "ap" or "ap_sta"
  uint8_t lastDisconnectReason() const;  // 802.11 / SDK reason code, 0 = none yet

 private:
  void applyTxPower();

  DNSServer dns_;
  std::string apSsid_;
  std::string apPassword_;
  std::vector<WifiNetwork> scanResults_;
  uint8_t txPower_ = 0;
};

}  // namespace otn
