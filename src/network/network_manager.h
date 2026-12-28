#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "config/config_schema.h"
#include "diagnostics/diag_log.h"
#include "network/arduino_wifi_radio.h"
#include "network/wifi_machine.h"
#include "network/wifi_util.h"

namespace otn {

enum class NtpStatus : uint8_t {
  NotSynced = 0,
  Synced = 1,
  Failed = 2,
};

// Connects the WiFi state machine to the radio, the clock and the configuration, and keeps the
// history shown on the status page.
class NetworkManager final : private WifiListener {
 public:
  using LogCallback = std::function<void(LogLevel, const std::string&)>;
  // Changed WiFi settings were tried and work; they still have to be stored.
  using WifiAcceptedCallback = std::function<void(const std::string& ssid, const std::string& password)>;

  NetworkManager() : wifi_(radio_, *this) {}

  void setLogger(LogCallback cb) { log_ = std::move(cb); }
  void setOnWifiAccepted(WifiAcceptedCallback cb) { onWifiAccepted_ = std::move(cb); }

  void begin(const DeviceConfig& cfg, const std::string& chipId);
  void loop();
  void applyConfig(const DeviceConfig& cfg);
  // Tries new settings and returns to the current network when they do not work.
  void testWifi(const std::string& ssid, const std::string& password);
  // Uses new settings without a way back. An empty name opens the setup hotspot.
  void replaceWifi(const std::string& ssid, const std::string& password);

  // A user is working through the hotspot: no connection attempts that would interrupt this.
  void noteApActivity();
  // An HTTP request is running beside the main loop.
  void setHttpBusy(bool busy) { wifi_.setRadioBusy(busy); }
  // DNS servers from the router return with every DHCP renewal; call right before a request.
  void enforceDns();

  // False while changed settings are being tried
  bool requestScan();
  // The latest results, or none when they are older than kScanCacheSec
  const std::vector<WifiNetwork>& scanResults() const { return scanResults_; }
  bool hasScanResults() const { return scanValid_; }
  uint32_t scanAgeSec() const;

  const WifiMachine& wifi() const { return wifi_; }
  bool isConnected() const { return wifi_.up() && radio_.staUp(); }
  bool isApActive() const { return wifi_.apActive(); }
  bool isTimeSynced() const;
  NtpStatus ntpStatus() const;
  const char* ntpStatusString() const;
  uint32_t lastConnectEpoch() const { return lastConnectEpoch_; }
  uint32_t lastConnectUptimeSec() const { return lastConnectUptimeSec_; }
  uint32_t lastDisconnectEpoch() const { return lastDisconnectEpoch_; }
  uint32_t lastDisconnectUptimeSec() const { return lastDisconnectUptimeSec_; }
  uint32_t outageSec() const;    // 0 while connected
  uint32_t apUptimeSec() const;  // 0 while the hotspot is off
  uint8_t lastDisconnectReason() const { return radio_.lastDisconnectReason(); }
  uint8_t channel() const { return radio_.channel(); }
  const char* modeName() const { return radio_.modeName(); }
  std::string localIp() const;  // "-" when not connected
  std::string localIpOrEmpty() const;
  std::string connectedSsid() const;
  std::string apIp() const;     // "-" while the hotspot is off
  const std::string& apSsid() const { return apSsid_; }
  // The password the hotspot really uses, also when it could not be stored
  const std::string& apPassword() const { return apPassword_; }
  const std::string& hostname() const { return hostname_; }
  // Name.local under which the device answers on the network; empty while it does not
  std::string mdnsName() const { return mdnsName_.empty() ? std::string() : mdnsName_ + ".local"; }
  int32_t rssi() const;
  std::string statusText() const;

 private:
  static constexpr uint32_t kScanCacheSec = 120;
  static constexpr uint32_t kNtpFailedAfterSec = 120;
  static constexpr uint32_t kDnsCheckMs = 1000;

  void onWifiEvent(WifiEvent event, uint32_t arg) override;
  void log(LogLevel level, const std::string& message) const {
    if (log_) log_(level, message);
  }
  void startNtp();
  void updateMdns();

  ArduinoWifiRadio radio_;
  WifiMachine wifi_;
  LogCallback log_;
  WifiAcceptedCallback onWifiAccepted_;

  std::string hostname_;
  std::string mdnsName_;  // Name in use by the mDNS responder
  bool mdnsEnabled_ = false;
  std::string ntp1_;
  std::string ntp2_;
  std::string apSsid_;
  std::string apPassword_;
  // Names in use by the SNTP client, which only keeps pointers to them
  std::unique_ptr<std::string[]> ntpInUse_;
  uint32_t dns_[2] = {0, 0};  // External DNS servers; 0 = use the router's
  uint32_t dnsCheckMs_ = 0;
  uint8_t txPower_ = 0;
  bool initialized_ = false;

  std::vector<WifiNetwork> scanResults_;
  bool scanValid_ = false;
  WifiScan lastScan_ = WifiScan::Idle;
  uint32_t scanUptimeSec_ = 0;

  uint32_t apStartUptimeSec_ = 0;
  uint32_t lastConnectEpoch_ = 0;
  uint32_t lastConnectUptimeSec_ = 0;
  uint32_t lastDisconnectEpoch_ = 0;
  uint32_t lastDisconnectUptimeSec_ = 0;
};

}  // namespace otn
