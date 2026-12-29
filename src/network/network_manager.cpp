#include "network/network_manager.h"

#include <Arduino.h>
#include <cctype>
#include <time.h>

#include "app/uptime_clock.h"
#include "default_config.h"
#include "flash_string.h"
#include "hal/hal_interfaces.h"
#include "security/hmac_helper.h"

namespace otn {

namespace {

uint32_t epochOrZero() {
  const uint32_t now = static_cast<uint32_t>(time(nullptr));
  return now >= defaults::kMinValidEpoch ? now : 0;
}

}  // namespace

void NetworkManager::begin(const DeviceConfig& cfg, const std::string& chipId) {
  apSsid_ = std::string(defaults::kDefaultApPrefix) + chipId;
  apPassword_ = cfg.apPassword;
  if (!isValidApPassword(apPassword_)) {
    // AppController normally provides one. The hotspot is never open, whatever went wrong before.
    hal::enableEntropySource();
    uint8_t rnd[10] = {};
    hal::fillRandomBytes(rnd, sizeof(rnd));
    apPassword_ = security::formatRandomApPassword(rnd);
  }
  radio_.begin(apSsid_, apPassword_);
  initialized_ = false;
  applyConfig(cfg);
}

void NetworkManager::applyConfig(const DeviceConfig& cfg) {
  const std::string hostname = toHostname(cfg.deviceName, apSsid_);
  const bool hostnameChanged = !initialized_ || hostname != hostname_;
  const bool ntpChanged = !initialized_ || cfg.ntpServer1 != ntp1_ || cfg.ntpServer2 != ntp2_;
  const bool wasExternalDns = dns_[0] != 0;
  hostname_ = hostname;
  mdnsEnabled_ = cfg.mdnsEnabled;
  ntp1_ = cfg.ntpServer1;
  ntp2_ = cfg.ntpServer2;
  dns_[0] = cfg.dnsExternal ? parseIpv4(cfg.dnsServer1) : 0;
  dns_[1] = cfg.dnsExternal ? parseIpv4(cfg.dnsServer2) : 0;
  const bool routerDnsNeeded = wasExternalDns && dns_[0] == 0;

  if (hostnameChanged) radio_.setHostname(hostname_);
  if (!initialized_ || cfg.wifiTxPower != txPower_) radio_.setTxPower(cfg.wifiTxPower);
  txPower_ = cfg.wifiTxPower;

  // During a test, the machine holds the new settings and the configuration still the old ones.
  wifi_.setSpare(cfg.wifi2Enabled ? cfg.wifi2Ssid : std::string(),
                 cfg.wifi2Enabled ? cfg.wifi2Password : std::string(), millis());
  const bool testing = wifi_.test() == WifiTest::Running;
  if (!initialized_ || (!testing && (cfg.wifiSsid != wifi_.ssid() || cfg.wifiPassword != wifi_.password()))) {
    wifi_.configure(cfg.wifiSsid, cfg.wifiPassword, millis());
  } else if (!testing && (hostnameChanged || routerDnsNeeded)) {
    // The router learns the host name, and gives its DNS servers, when the device joins.
    if (routerDnsNeeded) radio_.setDns(nullptr);
    wifi_.reconnect(millis());
  } else if (isConnected()) {
    enforceDns();
    if (ntpChanged) startNtp();
  }
  if (initialized_ && isConnected()) updateMdns();
  initialized_ = true;
}

void NetworkManager::testWifi(const std::string& ssid, const std::string& password) {
  wifi_.startTest(ssid, password, millis());
}

void NetworkManager::replaceWifi(const std::string& ssid, const std::string& password) {
  wifi_.configure(ssid, password, millis());
}

void NetworkManager::noteApActivity() { wifi_.noteApActivity(millis()); }

void NetworkManager::enforceDns() {
  if (dns_[0] != 0) radio_.setDns(dns_);
}

// The SNTP client keeps the pointers it gets, so the names live in memory of their own and the
// previous ones are only freed after the switch.
void NetworkManager::startNtp() {
  std::unique_ptr<std::string[]> names(new std::string[2]);
  names[0] = ntp1_;
  names[1] = ntp2_;
  radio_.startNtp(names[0].c_str(), names[1].c_str());
  ntpInUse_ = std::move(names);
}

void NetworkManager::updateMdns() {
#if defined(OTN_TARGET_ESP32)
  std::string want = mdnsEnabled_ ? hostname_ : std::string();
  for (char& c : want) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (want == mdnsName_) return;
  if (!mdnsName_.empty()) radio_.mdnsStop();
  mdnsName_.clear();
  if (want.empty()) return;
  if (radio_.mdnsStart(want)) {
    mdnsName_ = want;
    // Without the name: the log is part of the diagnostics that people share
    log(LogLevel::Info, OTN_STR("Naam op het netwerk (mDNS) actief"));
  } else {
    log(LogLevel::Warn, OTN_STR("Naam op het netwerk melden (mDNS) mislukt; het IP-adres werkt wel"));
  }
#endif
}

void NetworkManager::loop() {
  hal::feedWatchdog();
  const uint32_t now = millis();
  if (wifi_.apActive()) radio_.processDns();
  wifi_.step(now);

  if (wifi_.scan() != lastScan_) {
    lastScan_ = wifi_.scan();
    if (lastScan_ == WifiScan::Done) {
      scanResults_ = radio_.takeScanResults();
      scanValid_ = true;
      scanUptimeSec_ = uptime::nowSeconds32();
    }
  }
  if (scanValid_ && scanAgeSec() > kScanCacheSec) {
    scanValid_ = false;
    scanResults_ = std::vector<WifiNetwork>();  // Gives the memory back
  }

  if (dns_[0] != 0 && now - dnsCheckMs_ >= kDnsCheckMs) {
    dnsCheckMs_ = now;
    if (isConnected()) enforceDns();
  }
  if (lastConnectEpoch_ == 0 && wifi_.up()) lastConnectEpoch_ = epochOrZero();
}

void NetworkManager::onWifiEvent(WifiEvent event, uint32_t arg) {
  switch (event) {
    case WifiEvent::Connected:
      lastConnectUptimeSec_ = uptime::nowSeconds32();
      lastConnectEpoch_ = epochOrZero();
      log(LogLevel::Info, (wifi_.onSpare() ? OTN_STR("Reserve-WiFi verbonden: ") : OTN_STR("WiFi verbonden: ")) + radio_.staIp() + " (" +
                              std::to_string(radio_.rssi()) + " dBm)" +
                              (arg ? OTN_STR("; hotspot sluit zo") : std::string()));
      enforceDns();
      // Asks for the time right away instead of at the end of the SNTP client's own retry delay
      if (!isTimeSynced() || !ntpInUse_) startNtp();
      updateMdns();
      break;
    case WifiEvent::Lost:
      lastDisconnectUptimeSec_ = uptime::nowSeconds32();
      lastDisconnectEpoch_ = epochOrZero();
      log(LogLevel::Warn, OTN_STR("WiFi-verbinding verbroken (reden ") +
                              std::to_string(radio_.lastDisconnectReason()) + ")");
      break;
    case WifiEvent::TryPrimary:
      lastDisconnectUptimeSec_ = uptime::nowSeconds32();
      lastDisconnectEpoch_ = epochOrZero();
      log(LogLevel::Info, OTN_STR("Kijken of het gewone WiFi-netwerk terug is"));
      break;
    case WifiEvent::ApStarted:
      apStartUptimeSec_ = uptime::nowSeconds32();
      log(arg ? LogLevel::Info : LogLevel::Warn,
          arg ? OTN_STR("Setup-hotspot gestart") : OTN_STR("Nood-hotspot gestart; WiFi blijft proberen"));
      // USB only: the password never goes to the log that the web interface shows.
      Serial.printf("[AP] Beveiligd setup-netwerk gestart: SSID=%s  WPA2-wachtwoord=%s  URL=http://%s/\n",
                    apSsid_.c_str(), apPassword_.c_str(), radio_.apIp().c_str());
      break;
    case WifiEvent::ApStartFailed:
      log(LogLevel::Error, OTN_STR("Hotspot starten mislukt; nieuwe poging volgt"));
      break;
    case WifiEvent::ApStopped:
      log(LogLevel::Info, OTN_STR("Hotspot gesloten; WiFi is stabiel"));
      break;
    case WifiEvent::ApVanished:
      log(LogLevel::Warn, OTN_STR("Hotspot was gestopt en wordt opnieuw gestart"));
      break;
    case WifiEvent::TestOk:
      log(LogLevel::Info, OTN_STR("Nieuwe WiFi-instellingen werken"));
      if (onWifiAccepted_) onWifiAccepted_(wifi_.ssid(), wifi_.password());
      break;
    case WifiEvent::TestFailed:
      log(LogLevel::Warn, arg ? OTN_STR("Nieuwe WiFi-instellingen werken niet; vorige worden hersteld")
                              : OTN_STR("WiFi-instellingen werken niet; hotspot blijft beschikbaar"));
      break;
  }
}

bool NetworkManager::requestScan() { return wifi_.requestScan(millis()); }

uint32_t NetworkManager::scanAgeSec() const {
  return scanValid_ ? uptime::nowSeconds32() - scanUptimeSec_ : 0;
}

uint32_t NetworkManager::outageSec() const {
  return isConnected() ? 0 : uptime::nowSeconds32() - lastDisconnectUptimeSec_;
}

uint32_t NetworkManager::apUptimeSec() const {
  return wifi_.apActive() ? uptime::nowSeconds32() - apStartUptimeSec_ : 0;
}

bool NetworkManager::isTimeSynced() const { return epochOrZero() != 0; }

NtpStatus NetworkManager::ntpStatus() const {
  if (isTimeSynced()) return NtpStatus::Synced;
  return isConnected() && uptime::nowSeconds32() - lastConnectUptimeSec_ >= kNtpFailedAfterSec
             ? NtpStatus::Failed
             : NtpStatus::NotSynced;
}

const char* NetworkManager::ntpStatusString() const {
  switch (ntpStatus()) {
    case NtpStatus::Synced: return "synced";
    case NtpStatus::Failed: return "failed";
    default: return "not_synced";
  }
}

std::string NetworkManager::localIp() const { return isConnected() ? radio_.staIp() : "-"; }

std::string NetworkManager::localIpOrEmpty() const {
  return isConnected() ? radio_.staIp() : std::string();
}

std::string NetworkManager::connectedSsid() const {
  return isConnected() ? radio_.staSsid() : std::string();
}

std::string NetworkManager::apIp() const { return wifi_.apActive() ? radio_.apIp() : "-"; }

int32_t NetworkManager::rssi() const { return isConnected() ? radio_.rssi() : 0; }

std::string NetworkManager::statusText() const {
  if (isConnected()) return "Verbonden";
  if (wifi_.apActive() && wifi_.ssid().empty()) return OTN_STR("Configuratiemodus (AP actief)");
  if (wifi_.apActive()) return OTN_STR("Niet verbonden (AP fallback actief)");
  if (wifi_.associatedWithoutIp()) return OTN_STR("Wacht op IP-adres...");
  return "Verbinden...";
}

}  // namespace otn
