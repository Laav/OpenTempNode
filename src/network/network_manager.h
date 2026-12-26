#pragma once

#include <DNSServer.h>
#include <cstdint>
#include <string>

#include "config/config_schema.h"

namespace otn {

class NetworkManager {
 public:
  void begin(const DeviceConfig& cfg, const std::string& chipId);
  void loop();
  void applyConfig(const DeviceConfig& cfg);
  void setApPassword(const std::string& pwd) { apPassword_ = pwd; }
  void startApPortal();
  void stopApPortal();

  bool isConnected() const;
  bool isApActive() const { return apActive_; }
  bool isTimeSynced() const;
  std::string localIp() const;
  std::string apIp() const;
  std::string apSsid() const { return apSsid_; }
  std::string apPassword() const { return apPassword_; }
  int32_t rssi() const;
  std::string statusText() const;
  std::string scanNetworksJson();

 private:
  void startStaConnect();
  void syncNtp();

  std::string chipId_;
  std::string ssid_;
  std::string password_;
  std::string hostname_;
  std::string ntp1_;
  std::string ntp2_;
  std::string apSsid_;
  std::string apPassword_;

  bool initialized_ = false;
  bool apActive_ = false;
  bool staStarted_ = false;
  bool ntpConfigured_ = false;
  bool wasConnected_ = false;
  uint32_t connectAttemptStartMs_ = 0;
  uint32_t nextRetryMs_ = 0;
  uint32_t currentRetryDelayMs_ = 10000;
  DNSServer dns_;
};

}  // namespace otn
