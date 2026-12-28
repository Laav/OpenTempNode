#pragma once

#include <DNSServer.h>
#include <cstdint>
#include <string>

#include "config/config_schema.h"

namespace otn {

enum class NtpStatus : uint8_t {
  NotSynced = 0,
  Synced = 1,
  Failed = 2,
};

class NetworkManager {
 public:
  void begin(const DeviceConfig& cfg, const std::string& chipId);
  void loop();
  void applyConfig(const DeviceConfig& cfg);
  void setApPassword(const std::string& pwd) { apPassword_ = pwd; }
  void startApPortal();
  void stopApPortal();

  bool isConnected() const;
  bool hasValidIp() const;
  bool isApActive() const { return apActive_; }
  bool hasApClients() const;
  bool isTimeSynced() const;
  NtpStatus ntpStatus() const;
  const char* ntpStatusString() const;
  uint32_t disconnectCount() const { return disconnectCount_; }
  uint32_t currentRetryDelayMs() const { return currentRetryDelayMs_; }
  uint32_t lastConnectEpoch() const { return lastConnectEpoch_; }
  uint32_t lastConnectUptimeSec() const { return lastConnectUptimeSec_; }
  uint32_t lastDisconnectEpoch() const { return lastDisconnectEpoch_; }
  uint32_t lastDisconnectUptimeSec() const { return lastDisconnectUptimeSec_; }
  std::string localIp() const;
  std::string localIpOrEmpty() const;
  std::string connectedSsid() const;
  std::string apIp() const;
  std::string apSsid() const { return apSsid_; }
  std::string apPassword() const { return apPassword_; }
  std::string hostname() const { return hostname_; }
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
  uint8_t txPower_ = 0;

  bool initialized_ = false;
  bool apActive_ = false;
  bool staStarted_ = false;
  bool ntpConfigured_ = false;
  bool wasConnected_ = false;
  bool hasConnectedSince_ = false;
  bool ntpFailedLatched_ = false;
  bool apClientPauseActive_ = false;
  bool forceStaConnect_ = false;
  uint32_t apClientPauseStartMs_ = 0;
  uint32_t connectAttemptStartMs_ = 0;
  uint32_t nextRetryMs_ = 0;
  uint32_t currentRetryDelayMs_ = 10000;
  uint32_t connectedSinceMs_ = 0;
  uint32_t disconnectCount_ = 0;
  uint32_t lastConnectEpoch_ = 0;
  uint32_t lastConnectUptimeSec_ = 0;
  uint32_t lastDisconnectEpoch_ = 0;
  uint32_t lastDisconnectUptimeSec_ = 0;
  DNSServer dns_;
};

}  // namespace otn
