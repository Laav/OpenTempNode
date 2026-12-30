#include "network/arduino_wifi_radio.h"

#include <Arduino.h>
#include <atomic>

#if defined(OTN_TARGET_ESP8266)
#include <ESP8266WiFi.h>
#else
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#endif
#include <lwip/dns.h>

#include "hal/hal_interfaces.h"

namespace otn {

namespace {

// Written by WiFi events. ESP32 delivers those on another task.
std::atomic<bool> g_associated{false};
std::atomic<uint8_t> g_lastReason{0};
std::atomic<uint8_t> g_attemptReason{0};  // Same, cleared at the start of every attempt

constexpr uint8_t kReasonAssocLeave = 8;  // We disconnected ourselves

void onDisconnected(uint8_t reason) {
  g_associated = false;
  if (reason == kReasonAssocLeave) return;
  g_lastReason = reason;
  g_attemptReason = reason;
}

#if defined(OTN_TARGET_ESP8266)
WiFiEventHandler g_onConnected;
WiFiEventHandler g_onDisconnected;

void registerEvents() {
  g_onConnected = WiFi.onStationModeConnected(
      [](const WiFiEventStationModeConnected&) { g_associated = true; });
  g_onDisconnected = WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected& e) {
    onDisconnected(static_cast<uint8_t>(e.reason));
  });
}

WifiSecurity securityOf(uint8_t type) {
  switch (type) {
    case ENC_TYPE_NONE: return WifiSecurity::Open;
    case ENC_TYPE_WEP: return WifiSecurity::Wep;
    case ENC_TYPE_TKIP: return WifiSecurity::Wpa;
    case ENC_TYPE_CCMP: return WifiSecurity::Wpa2;
    case ENC_TYPE_AUTO: return WifiSecurity::WpaWpa2;
    default: return WifiSecurity::Unknown;
  }
}
#else
void registerEvents() {
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { g_associated = true; },
               ARDUINO_EVENT_WIFI_STA_CONNECTED);
  WiFi.onEvent(
      [](arduino_event_id_t, arduino_event_info_t info) {
        onDisconnected(static_cast<uint8_t>(info.wifi_sta_disconnected.reason));
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
}

WifiSecurity securityOf(wifi_auth_mode_t type) {
  switch (type) {
    case WIFI_AUTH_OPEN: return WifiSecurity::Open;
    case WIFI_AUTH_WEP: return WifiSecurity::Wep;
    case WIFI_AUTH_WPA_PSK: return WifiSecurity::Wpa;
    case WIFI_AUTH_WPA2_PSK: return WifiSecurity::Wpa2;
    case WIFI_AUTH_WPA_WPA2_PSK: return WifiSecurity::WpaWpa2;
    case WIFI_AUTH_WPA3_PSK:
    case WIFI_AUTH_WPA2_WPA3_PSK: return WifiSecurity::Wpa3;
    case WIFI_AUTH_WPA2_ENTERPRISE: return WifiSecurity::Enterprise;
    default: return WifiSecurity::Unknown;
  }
}
#endif

// Runs where lwIP may be used: the main loop on ESP8266, the TCP/IP task on ESP32. Every slot is
// filled, so that no address from DHCP remains as a silent fallback.
void writeDnsServers(const uint32_t* servers) {
  for (uint8_t i = 0; i < DNS_MAX_SERVERS; ++i) {
    ip_addr_t want;
    ip_addr_set_zero_ip4(&want);
    if (servers) {
      const uint32_t address = i % 2 == 1 && servers[1] != 0 ? servers[1] : servers[0];
      ip_addr_set_ip4_u32(&want, address);
    }
    const ip_addr_t* have = dns_getserver(i);
    if (!have || !ip_addr_cmp(have, &want)) dns_setserver(i, &want);
  }
}

bool isSet(const IPAddress& ip) { return static_cast<uint32_t>(ip) != 0UL; }

}  // namespace

void ArduinoWifiRadio::begin(const std::string& apSsid, const std::string& apPassword) {
  apSsid_ = apSsid;
  apPassword_ = apPassword;
#if defined(OTN_TARGET_ESP32)
  // Without stored WiFi nothing has switched the radio on yet. The web server opens its socket
  // before the hotspot starts, and lwIP asserts when that happens before it is initialized.
  if (!Network.begin()) Serial.println(F("Netwerk starten mislukt"));
#endif
  WiFi.persistent(false);
  // WifiMachine decides when to reconnect; two owners would fight over the radio.
  WiFi.setAutoReconnect(false);
  registerEvents();
}

void ArduinoWifiRadio::setHostname(const std::string& hostname) {
#if defined(OTN_TARGET_ESP8266)
  WiFi.hostname(hostname.c_str());
#else
  WiFi.setHostname(hostname.c_str());
  // The core only passes the name on when the interface is enabled. Without this the router would
  // hear about a new name after the next restart.
  esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (sta) esp_netif_set_hostname(sta, WiFi.getHostname());
#endif
}

void ArduinoWifiRadio::setTxPower(uint8_t dbm) {
  txPower_ = dbm;
  applyTxPower();
}

void ArduinoWifiRadio::applyTxPower() {
#if defined(OTN_TARGET_ESP32)
  if (WiFi.getMode() == WIFI_MODE_NULL) return;
  wifi_power_t pwr = WIFI_POWER_19_5dBm;
  switch (txPower_) {
    case 8: pwr = WIFI_POWER_8_5dBm; break;
    case 11: pwr = WIFI_POWER_11dBm; break;
    case 13: pwr = WIFI_POWER_13dBm; break;
    case 15: pwr = WIFI_POWER_15dBm; break;
    case 17: pwr = WIFI_POWER_17dBm; break;
    default: break;
  }
  WiFi.setTxPower(pwr);
#endif
}

void ArduinoWifiRadio::processDns() { dns_.processNextRequest(); }

void ArduinoWifiRadio::setDns(const uint32_t* servers) {
#if defined(OTN_TARGET_ESP8266)
  writeDnsServers(servers);
#else
  esp_netif_tcpip_exec(
      [](void* arg) -> esp_err_t {
        writeDnsServers(static_cast<const uint32_t*>(arg));
        return ESP_OK;
      },
      const_cast<uint32_t*>(servers));
#endif
}

void ArduinoWifiRadio::startNtp(const char* server1, const char* server2) {
  configTime(0, 0, server1, server2);
}

bool ArduinoWifiRadio::mdnsStart(const std::string& name) {
#if defined(OTN_TARGET_ESP32)
  // The responder follows the network interfaces by itself, also after a reconnect
  if (MDNS.begin(name.c_str()) && MDNS.addService("http", "tcp", 80)) return true;
  MDNS.end();
#else
  (void)name;
#endif
  return false;
}

void ArduinoWifiRadio::mdnsStop() {
#if defined(OTN_TARGET_ESP32)
  MDNS.end();
#endif
}

void ArduinoWifiRadio::staBegin(const std::string& ssid, const std::string& password, bool keepAp) {
  WiFi.mode(keepAp ? WIFI_AP_STA : WIFI_STA);
  WiFi.setAutoReconnect(false);
  applyTxPower();
  g_associated = false;
  g_attemptReason = 0;
  WiFi.begin(ssid.c_str(), password.c_str());
}

void ArduinoWifiRadio::staStop() {
  g_associated = false;
  WiFi.disconnect(false);
}

bool ArduinoWifiRadio::staUp() const {
  return WiFi.status() == WL_CONNECTED && isSet(WiFi.localIP());
}

WifiLink ArduinoWifiRadio::staLink() {
  const auto status = WiFi.status();
  if (status == WL_CONNECTED) return isSet(WiFi.localIP()) ? WifiLink::Up : WifiLink::Associated;
  if (g_associated) return WifiLink::Associated;
  switch (g_attemptReason.load()) {
    case 201:  // NO_AP_FOUND, and the ESP32 variants with an unsuitable security mode or signal
    case 210:
    case 211:
    case 212: return WifiLink::NoSsid;
    case 15:   // 4WAY_HANDSHAKE_TIMEOUT
    case 202:  // AUTH_FAIL
    case 204:  // HANDSHAKE_TIMEOUT
      return WifiLink::AuthFailed;
    default: break;
  }
#if defined(OTN_TARGET_ESP8266)
  if (status == WL_NO_SSID_AVAIL) return WifiLink::NoSsid;
  if (status == WL_WRONG_PASSWORD) return WifiLink::AuthFailed;
#endif
  return WifiLink::Down;
}

bool ArduinoWifiRadio::apStart(bool keepSta) {
  if (!isValidApPassword(apPassword_)) return false;  // Never fall back to an open hotspot
  bool ok = WiFi.mode(keepSta ? WIFI_AP_STA : WIFI_AP) &&
            WiFi.softAP(apSsid_.c_str(), apPassword_.c_str(), 1);
  for (uint8_t i = 0; ok && i < 10 && !isSet(WiFi.softAPIP()); ++i) delay(20);
  ok = ok && apHealthy();
  if (ok) {
    applyTxPower();
    dns_.setErrorReplyCode(DNSReplyCode::NoError);
    ok = dns_.start(53, "*", WiFi.softAPIP());
  }
  if (!ok) apStop(keepSta);
  return ok;
}

bool ArduinoWifiRadio::apStop(bool keepSta) {
  dns_.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(keepSta ? WIFI_STA : WIFI_OFF);
  return (WiFi.getMode() & WIFI_AP) == 0;
}

bool ArduinoWifiRadio::apHealthy() {
  return (WiFi.getMode() & WIFI_AP) != 0 && isSet(WiFi.softAPIP()) &&
         apSsid_ == WiFi.softAPSSID().c_str();
}

uint8_t ArduinoWifiRadio::apClients() { return WiFi.softAPgetStationNum(); }

void ArduinoWifiRadio::reset() {
  dns_.stop();
  WiFi.mode(WIFI_OFF);
  delay(50);
}

bool ArduinoWifiRadio::scanStart() {
  scanResults_.clear();
  return WiFi.scanNetworks(true, false) != WIFI_SCAN_FAILED;
}

WifiScan ArduinoWifiRadio::scanPoll() {
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return WifiScan::Running;
  if (n < 0) return WifiScan::Failed;
  for (int i = 0; i < n; ++i) {
    WifiNetwork net;
    net.ssid = WiFi.SSID(i).c_str();
    net.rssi = static_cast<int16_t>(WiFi.RSSI(i));
    net.channel = static_cast<uint8_t>(WiFi.channel(i));
    net.security = securityOf(WiFi.encryptionType(i));
    addScanResult(scanResults_, net);
  }
  finishScanResults(scanResults_);
  WiFi.scanDelete();
  return WifiScan::Done;
}

void ArduinoWifiRadio::scanStop() {
#if defined(OTN_TARGET_ESP32)
  esp_wifi_scan_stop();
#endif
  WiFi.scanDelete();
}

uint32_t ArduinoWifiRadio::random() {
  uint32_t value = 0;
  hal::fillRandomBytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
  return value;
}

std::string ArduinoWifiRadio::staIp() const { return WiFi.localIP().toString().c_str(); }
std::string ArduinoWifiRadio::staSsid() const { return WiFi.SSID().c_str(); }
std::string ArduinoWifiRadio::apIp() const { return WiFi.softAPIP().toString().c_str(); }
int32_t ArduinoWifiRadio::rssi() const { return static_cast<int32_t>(WiFi.RSSI()); }
uint8_t ArduinoWifiRadio::channel() const { return static_cast<uint8_t>(WiFi.channel()); }

const char* ArduinoWifiRadio::modeName() const {
  switch (WiFi.getMode()) {
    case WIFI_STA: return "sta";
    case WIFI_AP: return "ap";
    case WIFI_AP_STA: return "ap_sta";
    default: return "off";
  }
}

uint8_t ArduinoWifiRadio::lastDisconnectReason() const { return g_lastReason; }

}  // namespace otn
