#include "network/network_manager.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <algorithm>
#include <time.h>

#if defined(OTN_TARGET_ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

#include "app/uptime_clock.h"
#include "default_config.h"
#include "hal/hal_interfaces.h"
#include "security/hmac_helper.h"

namespace otn {

#if defined(OTN_TARGET_ESP32)
namespace {
void applyEsp32TxPower(uint8_t dbm) {
  wifi_power_t pwr = WIFI_POWER_19_5dBm;
  switch (dbm) {
    case 8: pwr = WIFI_POWER_8_5dBm; break;
    case 11: pwr = WIFI_POWER_11dBm; break;
    case 13: pwr = WIFI_POWER_13dBm; break;
    case 15: pwr = WIFI_POWER_15dBm; break;
    case 17: pwr = WIFI_POWER_17dBm; break;
    case 19:
    default: pwr = WIFI_POWER_19_5dBm; break;
  }
  WiFi.setTxPower(pwr);
}
}  // namespace
#endif

void NetworkManager::begin(const DeviceConfig& cfg, const std::string& chipId) {
  chipId_ = chipId;
  apSsid_ = std::string(defaults::kDefaultApPrefix) + chipId_;
  apPassword_ = cfg.apPassword;
  initialized_ = false;
  applyConfig(cfg);
}

void NetworkManager::applyConfig(const DeviceConfig& cfg) {
  const std::string newHostname = cfg.deviceName.empty() ? apSsid_ : cfg.deviceName;
  const bool wifiChanged = !initialized_ || (cfg.wifiSsid != ssid_) ||
                           (cfg.wifiPassword != password_) || (newHostname != hostname_);
  const bool ntpChanged = !initialized_ || (cfg.ntpServer1 != ntp1_) || (cfg.ntpServer2 != ntp2_);
  const bool txPowerChanged = !initialized_ || (cfg.wifiTxPower != txPower_);

  ssid_ = cfg.wifiSsid;
  password_ = cfg.wifiPassword;
  hostname_ = newHostname;
  ntp1_ = cfg.ntpServer1;
  ntp2_ = cfg.ntpServer2;
  txPower_ = cfg.wifiTxPower;
  initialized_ = true;

  if (ntpChanged) {
    ntpConfigured_ = false;
    if (isConnected()) {
      syncNtp();
    }
  }

  if (!wifiChanged) {
#if defined(OTN_TARGET_ESP32)
    if (txPowerChanged) {
      applyEsp32TxPower(txPower_);
    }
#else
    (void)txPowerChanged;
#endif
    return;
  }

  currentRetryDelayMs_ = defaults::kWifiRetryBaseMs;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);

#if defined(OTN_TARGET_ESP8266)
  WiFi.hostname(hostname_.c_str());
#else
  WiFi.setHostname(hostname_.c_str());
#endif

  if (ssid_.empty()) {
    staStarted_ = false;
    wasConnected_ = false;
    forceStaConnect_ = false;
    apClientPauseActive_ = false;
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false);
    startApPortal();
  } else {
    wasConnected_ = false;
    forceStaConnect_ = true;
    apClientPauseActive_ = false;
    startStaConnect();
  }
}

void NetworkManager::startStaConnect() {
  if (ssid_.empty()) return;
  WiFi.mode(apActive_ ? WIFI_AP_STA : WIFI_STA);
  // Only keep SDK background auto-reconnect enabled when no fallback AP is active;
  // otherwise failed retries continuously channel-hop and break SoftAP HTTP transfers.
  WiFi.setAutoReconnect(!apActive_);
#if defined(OTN_TARGET_ESP32)
  applyEsp32TxPower(txPower_);
#endif
  WiFi.begin(ssid_.c_str(), password_.c_str());
  staStarted_ = true;
  connectAttemptStartMs_ = millis();
}

void NetworkManager::startApPortal() {
  if (apActive_) return;
  if (apPassword_.size() < 8) {
    // Fallback safety: should already be initialized by AppController after RF enable.
    uint8_t rnd[10] = {};
    hal::fillRandomBytes(rnd, sizeof(rnd));
    apPassword_ = security::formatRandomApPassword(rnd);
  }
  WiFi.mode(ssid_.empty() ? WIFI_AP : WIFI_AP_STA);
#if defined(OTN_TARGET_ESP32)
  applyEsp32TxPower(txPower_);
#endif
  WiFi.softAP(apSsid_.c_str(), apPassword_.c_str(), 1);
  delay(50);
  dns_.setErrorReplyCode(DNSReplyCode::NoError);
  dns_.start(53, "*", WiFi.softAPIP());
  apActive_ = true;
  apClientPauseActive_ = false;
  Serial.printf("[AP] Beveiligd setup-netwerk gestart: SSID=%s  WPA2-wachtwoord=%s  URL=http://%s/\n",
                apSsid_.c_str(), apPassword_.c_str(), WiFi.softAPIP().toString().c_str());
}

void NetworkManager::stopApPortal() {
  if (!apActive_) return;
  dns_.stop();
  WiFi.softAPdisconnect(true);
  apActive_ = false;
  apClientPauseActive_ = false;
  if (!ssid_.empty()) {
    WiFi.mode(WIFI_STA);
  }
}

void NetworkManager::syncNtp() {
  if (ntpConfigured_) return;
  configTime(0, 0, ntp1_.c_str(), ntp2_.c_str());
  ntpConfigured_ = true;
}

void NetworkManager::loop() {
  hal::feedWatchdog();
  if (apActive_) {
    dns_.processNextRequest();
  }

  const bool connected = isConnected();
  if (connected) {
    if (!wasConnected_) {
      wasConnected_ = true;
      staStarted_ = false;
      forceStaConnect_ = false;
      apClientPauseActive_ = false;
      connectedSinceMs_ = millis();
      hasConnectedSince_ = true;
      ntpFailedLatched_ = false;
      lastConnectUptimeSec_ = uptime::nowSeconds32();
      const uint32_t nowEp = static_cast<uint32_t>(time(nullptr));
      if (nowEp >= defaults::kMinValidEpoch) lastConnectEpoch_ = nowEp;
      currentRetryDelayMs_ = defaults::kWifiRetryBaseMs;
      WiFi.setAutoReconnect(true);
      syncNtp();
      // Close AP automatically once valid WiFi connection is established.
      if (apActive_ && !ssid_.empty()) {
        stopApPortal();
      }
    } else {
      if (isTimeSynced()) {
        ntpFailedLatched_ = false;
        if (lastConnectEpoch_ == 0) {
          lastConnectEpoch_ = static_cast<uint32_t>(time(nullptr));
        }
      } else if (hasConnectedSince_ &&
                 static_cast<uint32_t>(millis() - connectedSinceMs_) >= 120000UL) {
        ntpFailedLatched_ = true;
      }
    }
    return;
  }

  if (wasConnected_) {
    wasConnected_ = false;
    staStarted_ = false;
    hasConnectedSince_ = false;
    ntpFailedLatched_ = false;
    ++disconnectCount_;
    lastDisconnectUptimeSec_ = uptime::nowSeconds32();
    const uint32_t nowEp = static_cast<uint32_t>(time(nullptr));
    if (nowEp >= defaults::kMinValidEpoch) lastDisconnectEpoch_ = nowEp;
    connectAttemptStartMs_ = millis();
    const uint32_t maxJitter = std::min<uint32_t>(defaults::kWifiRetryBaseMs / 4UL, 15000UL);
    const uint32_t jitter = (millis() ^ hal::getFreeHeap()) % (maxJitter + 1UL);
    nextRetryMs_ = millis() + defaults::kWifiRetryBaseMs + jitter;
  }

  if (ssid_.empty()) {
    if (!apActive_) startApPortal();
    return;
  }

  const uint32_t now = millis();
  const bool apHasClients = hasApClients();
  if (apHasClients) {
    if (!apClientPauseActive_) {
      apClientPauseActive_ = true;
      apClientPauseStartMs_ = now;
    }
  } else if (apClientPauseActive_) {
    apClientPauseActive_ = false;
    if (!staStarted_ &&
        static_cast<int32_t>(nextRetryMs_ - now) > static_cast<int32_t>(defaults::kWifiRetryBaseMs)) {
      nextRetryMs_ = now + defaults::kWifiRetryBaseMs;
    }
  }
  const bool pauseStaForApClient =
      apHasClients && !forceStaConnect_ &&
      (static_cast<uint32_t>(now - apClientPauseStartMs_) < defaults::kApClientRetryPauseCapMs);

  if (staStarted_ && (now - connectAttemptStartMs_ >= defaults::kWifiConnectTimeoutMs)) {
    staStarted_ = false;
    forceStaConnect_ = false;
    // Stop background STA scanning between retries so the SoftAP channel stays stable.
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false);
    if (!apActive_) {
      startApPortal();
    }
    const uint32_t maxJitter = std::min<uint32_t>(currentRetryDelayMs_ / 4UL, 15000UL);
    const uint32_t jitter = (now ^ (hal::getFreeHeap() * 2654435761UL)) % (maxJitter + 1UL);
    nextRetryMs_ = now + currentRetryDelayMs_ + jitter;
    currentRetryDelayMs_ = std::min<uint32_t>(currentRetryDelayMs_ * 2, defaults::kWifiRetryMaxMs);
  } else if (staStarted_ && apActive_ && pauseStaForApClient) {
    // A user connected to the fallback hotspot during an active STA scan; abort the scan
    // immediately so the login response and web UI load without dropped packets.
    staStarted_ = false;
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false);
    nextRetryMs_ = now + defaults::kWifiRetryBaseMs;
  }

  if (!staStarted_ && !pauseStaForApClient && static_cast<int32_t>(now - nextRetryMs_) >= 0) {
    startStaConnect();
  }
}

bool NetworkManager::hasApClients() const {
  return apActive_ && (WiFi.softAPgetStationNum() > 0);
}

bool NetworkManager::isConnected() const {
  return WiFi.status() == WL_CONNECTED;
}

bool NetworkManager::hasValidIp() const {
  return isConnected() && (static_cast<uint32_t>(WiFi.localIP()) != 0UL);
}

bool NetworkManager::isTimeSynced() const {
  return static_cast<uint32_t>(time(nullptr)) >= defaults::kMinValidEpoch;
}

NtpStatus NetworkManager::ntpStatus() const {
  if (isTimeSynced()) return NtpStatus::Synced;
  if (ntpFailedLatched_) return NtpStatus::Failed;
  if (isConnected() && hasConnectedSince_ &&
      static_cast<uint32_t>(millis() - connectedSinceMs_) >= 120000UL) {
    return NtpStatus::Failed;
  }
  return NtpStatus::NotSynced;
}

const char* NetworkManager::ntpStatusString() const {
  switch (ntpStatus()) {
    case NtpStatus::Synced: return "synced";
    case NtpStatus::Failed: return "failed";
    default: return "not_synced";
  }
}

std::string NetworkManager::localIp() const {
  return isConnected() ? std::string(WiFi.localIP().toString().c_str()) : std::string("-");
}

std::string NetworkManager::localIpOrEmpty() const {
  return isConnected() ? std::string(WiFi.localIP().toString().c_str()) : std::string();
}

std::string NetworkManager::connectedSsid() const {
  return isConnected() ? std::string(WiFi.SSID().c_str()) : std::string();
}

std::string NetworkManager::apIp() const {
  return apActive_ ? std::string(WiFi.softAPIP().toString().c_str()) : std::string("-");
}

int32_t NetworkManager::rssi() const {
  return isConnected() ? static_cast<int32_t>(WiFi.RSSI()) : 0;
}

std::string NetworkManager::statusText() const {
  if (isConnected()) return "Verbonden";
  if (apActive_ && ssid_.empty()) return "Configuratiemodus (AP actief)";
  if (apActive_) return "Niet verbonden (AP fallback actief)";
  return "Verbinden...";
}

std::string NetworkManager::scanNetworksJson() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  int n = WiFi.scanNetworks(false, false);
  for (int i = 0; i < n && i < 20; ++i) {
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
#if defined(OTN_TARGET_ESP8266)
    o["encrypted"] = (WiFi.encryptionType(i) != ENC_TYPE_NONE);
#else
    o["encrypted"] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
#endif
  }
  WiFi.scanDelete();
  std::string out;
  serializeJson(doc, out);
  return out;
}

}  // namespace otn
