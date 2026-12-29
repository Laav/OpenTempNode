#include <unity.h>

#include <cstdint>
#include <string>
#include <vector>

#include "network/wifi_machine.h"
#include "network/wifi_util.h"

using namespace otn;

namespace {

constexpr uint32_t kStepMs = 50;

// Router plus radio. Joining takes 1 s and DHCP another second.
struct SimRadio final : WifiRadio {
  uint32_t* now = nullptr;

  // The router
  bool routerOn = true;
  bool dhcpOn = true;
  std::string ssid = "Thuis";
  std::string password = "goed-wachtwoord";
  bool spareOn = false;  // A second router: "Reserve" with the password "reserve-wachtwoord"

  // The hotspot
  uint8_t clients = 0;
  bool apBroken = false;
  bool apOn = false;

  bool scanBroken = false;
  bool scanHangs = false;
  bool scanning = false;
  uint32_t scanAt = 0;

  bool joining = false;
  std::string trySsid;
  std::string tryPassword;
  uint32_t beginAt = 0;
  int begins = 0;
  int resets = 0;
  int apStarts = 0;
  int apStops = 0;
  int scanStarts = 0;
  bool scanOverlap = false;     // A scan and a connection attempt used the radio together
  bool startedOnBusyRadio = false;

  void staBegin(const std::string& s, const std::string& p, bool keepAp) override {
    TEST_ASSERT_EQUAL(apOn, keepAp);
    if (scanning) scanOverlap = true;
    joining = true;
    trySsid = s;
    tryPassword = p;
    beginAt = *now;
    ++begins;
  }
  void staStop() override { joining = false; }
  WifiLink staLink() override {
    if (!joining) return WifiLink::Down;
    const uint32_t t = *now - beginAt;
    if (t < 1000) return WifiLink::Down;
    if (spareOn && trySsid == "Reserve") {
      if (tryPassword != "reserve-wachtwoord") return WifiLink::AuthFailed;
      return t < 2000 ? WifiLink::Associated : WifiLink::Up;
    }
    if (!routerOn || trySsid != ssid) return t < 2500 ? WifiLink::Down : WifiLink::NoSsid;
    if (tryPassword != password) return WifiLink::AuthFailed;
    if (!dhcpOn || t < 2000) return WifiLink::Associated;
    return WifiLink::Up;
  }
  bool apStart(bool) override {
    ++apStarts;
    if (joining && staLink() == WifiLink::Down) startedOnBusyRadio = true;
    apOn = !apBroken;
    return apOn;
  }
  bool apStop(bool) override {
    ++apStops;
    apOn = false;
    return true;
  }
  bool apHealthy() override { return apOn; }
  uint8_t apClients() override { return apOn ? clients : 0; }
  void reset() override {
    ++resets;
    apOn = false;
    joining = false;
  }
  bool scanStart() override {
    if (joining && staLink() != WifiLink::Up) scanOverlap = true;
    ++scanStarts;
    if (scanBroken) return false;
    scanning = true;
    scanAt = *now;
    return true;
  }
  WifiScan scanPoll() override {
    if (scanHangs || *now - scanAt < 2500) return WifiScan::Running;
    scanning = false;
    return WifiScan::Done;
  }
  void scanStop() override { scanning = false; }
  uint32_t random() override { return 12345; }
};

struct Sim final : WifiListener {
  uint32_t now;
  SimRadio radio;
  WifiMachine wifi;
  std::vector<WifiEvent> events;

  explicit Sim(uint32_t start = 1000) : now(start), wifi(radio, *this) { radio.now = &now; }
  void onWifiEvent(WifiEvent e, uint32_t) override { events.push_back(e); }
  int count(WifiEvent e) const {
    int n = 0;
    for (const WifiEvent x : events) n += x == e ? 1 : 0;
    return n;
  }
  void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += kStepMs) {
      now += kStepMs;
      wifi.step(now);
      TEST_ASSERT_FALSE_MESSAGE(radio.scanOverlap, "scan and connection attempt overlap");
      TEST_ASSERT_FALSE_MESSAGE(radio.startedOnBusyRadio, "hotspot started on a searching radio");
      if (wifi.apActive()) TEST_ASSERT_TRUE(radio.apOn);
    }
  }
  // Runs until the condition holds; returns the time it took, or fails after `max`.
  template <typename F>
  uint32_t until(F ok, uint32_t max) {
    const uint32_t start = now;
    while (!ok() && now - start < max) run(kStepMs);
    TEST_ASSERT_TRUE_MESSAGE(ok(), "condition not reached in time");
    return now - start;
  }
  void connectHome() {
    wifi.configure(radio.ssid, radio.password, now);
    until([&] { return wifi.up(); }, 10000);
    run(WifiMachine::kStableMs + 1000);
  }
};

void test_first_boot_opens_setup_hotspot() {
  Sim s;
  s.wifi.configure("", "", s.now);
  s.run(100);
  TEST_ASSERT_TRUE(s.wifi.apActive());
  TEST_ASSERT_EQUAL(WifiPhase::SetupAp, s.wifi.phase(s.now));
  s.run(3600000);
  TEST_ASSERT_TRUE(s.wifi.apActive());
  TEST_ASSERT_EQUAL(0, s.radio.begins);
  TEST_ASSERT_EQUAL(1, s.radio.apStarts);
}

void test_normal_connection_without_hotspot() {
  Sim s;
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.run(500);
  TEST_ASSERT_EQUAL(WifiPhase::Connecting, s.wifi.phase(s.now));
  s.run(1000);
  TEST_ASSERT_EQUAL(WifiPhase::WaitingForIp, s.wifi.phase(s.now));
  s.run(1000);
  TEST_ASSERT_EQUAL(WifiPhase::Connected, s.wifi.phase(s.now));
  s.run(3600000);
  TEST_ASSERT_EQUAL(1, s.radio.begins);
  TEST_ASSERT_EQUAL(0, s.radio.apStarts);
}

void test_wrong_password_opens_fallback_within_30s() {
  Sim s;
  s.wifi.configure("Thuis", "fout-wachtwoord", s.now);
  const uint32_t t = s.until([&] { return s.wifi.apActive(); }, 40000);
  TEST_ASSERT_LESS_OR_EQUAL(30000, t);
  TEST_ASSERT_EQUAL(WifiFail::AuthFailed, s.wifi.lastFail());
  TEST_ASSERT_EQUAL(WifiPhase::FallbackAp, s.wifi.phase(s.now));
  TEST_ASSERT_EQUAL_STRING("Thuis", s.wifi.ssid().c_str());  // Settings are kept
}

void test_long_outage_and_return_without_reboot() {
  Sim s;
  s.connectHome();
  s.radio.routerOn = false;
  const uint32_t t = s.until([&] { return s.wifi.apActive(); }, 40000);
  TEST_ASSERT_LESS_OR_EQUAL(30000, t);
  const int before = s.radio.begins;
  s.run(8 * 3600000UL);
  TEST_ASSERT_TRUE(s.wifi.apActive());
  const int tries = s.radio.begins - before;
  TEST_ASSERT_GREATER_THAN(60, tries);   // Keeps trying ...
  TEST_ASSERT_LESS_THAN(120, tries);     // ... at a calm pace
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, WifiMachine::kBackoffMaxMs + 30000);
  s.until([&] { return !s.wifi.apActive(); }, 60000);
  TEST_ASSERT_EQUAL(1, s.wifi.disconnects());
  TEST_ASSERT_EQUAL(1, s.radio.apStarts);
}

void test_short_outage_reconnects_without_hotspot() {
  Sim s;
  s.connectHome();
  s.radio.routerOn = false;
  s.run(10000);
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, 15000);
  s.run(60000);
  TEST_ASSERT_EQUAL(0, s.radio.apStarts);
}

void test_dhcp_failure_opens_fallback() {
  Sim s;
  s.radio.dhcpOn = false;
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.run(20000);
  TEST_ASSERT_TRUE(s.wifi.associatedWithoutIp());
  TEST_ASSERT_FALSE(s.wifi.up());
  s.until([&] { return s.wifi.apActive(); }, 10000);
  s.until([&] { return s.wifi.lastFail() == WifiFail::NoIp; }, 40000);
  s.radio.dhcpOn = true;
  s.until([&] { return s.wifi.up(); }, 60000);
  s.until([&] { return !s.wifi.apActive(); }, 60000);
}

void test_flapping_does_not_toggle_hotspot() {
  Sim s;
  s.connectHome();
  for (int i = 0; i < 40; ++i) {
    s.radio.routerOn = (i % 2) == 1;
    s.run(15000);
  }
  TEST_ASSERT_LESS_OR_EQUAL(1, s.radio.apStarts);
  TEST_ASSERT_EQUAL(0, s.radio.apStops);
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up() && !s.wifi.apActive(); }, 400000);
  TEST_ASSERT_EQUAL(1, s.radio.apStops);
}

void test_idle_client_does_not_block_recovery() {
  Sim s;
  s.connectHome();
  s.radio.routerOn = false;
  s.until([&] { return s.wifi.apActive(); }, 40000);
  s.radio.clients = 1;  // A phone that joined and does nothing
  s.run(600000);
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, WifiMachine::kBackoffMaxMs + 30000);
}

void test_active_session_is_not_interrupted() {
  Sim s;
  s.connectHome();
  s.radio.routerOn = false;
  s.until([&] { return s.wifi.apActive(); }, 40000);
  s.radio.clients = 1;
  s.wifi.noteApActivity(s.now);
  s.run(1000);
  const int before = s.radio.begins;
  // Longer than the old 5-minute pause
  for (int i = 0; i < 20; ++i) {
    s.run(60000);
    s.wifi.noteApActivity(s.now);
  }
  TEST_ASSERT_EQUAL(before, s.radio.begins);
  TEST_ASSERT_EQUAL(WifiPhase::ApSession, s.wifi.phase(s.now));
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, WifiMachine::kSessionIdleMs + 60000);
}

void test_endless_session_still_allows_recovery() {
  Sim s;
  s.connectHome();
  s.radio.routerOn = false;
  s.until([&] { return s.wifi.apActive(); }, 40000);
  s.radio.clients = 1;
  s.radio.routerOn = true;
  s.run(100);
  const uint32_t start = s.now;
  s.wifi.noteApActivity(s.now);
  while (!s.wifi.up() && s.now - start < 2 * WifiMachine::kSessionMaxMs) {
    s.run(10000);
    s.wifi.noteApActivity(s.now);  // e.g. a script that polls all day
  }
  TEST_ASSERT_TRUE(s.wifi.up());
  TEST_ASSERT_GREATER_OR_EQUAL(WifiMachine::kSessionMaxMs - 60000, s.now - start);
}

void test_hotspot_stays_for_user_after_connecting() {
  Sim s;
  s.wifi.configure("", "", s.now);
  s.run(1000);
  s.radio.clients = 1;
  s.wifi.noteApActivity(s.now);
  s.wifi.startTest("Thuis", "goed-wachtwoord", s.now);
  s.until([&] { return s.wifi.test() == WifiTest::Ok; }, 10000);
  s.run(60000);
  TEST_ASSERT_TRUE(s.wifi.apActive());  // Time to read the new address
  TEST_ASSERT_GREATER_THAN(0, s.wifi.msUntilApStop(s.now));
  s.until([&] { return !s.wifi.apActive(); }, WifiMachine::kLingerWithClientMs + 240000);
  TEST_ASSERT_TRUE(s.wifi.up());
}

void test_hotspot_closes_despite_endless_activity() {
  Sim s;
  s.wifi.configure("", "", s.now);
  s.run(1000);
  s.radio.clients = 1;
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  const uint32_t start = s.now;
  while (s.wifi.apActive() && s.now - start < 2 * WifiMachine::kLingerMaxMs) {
    s.run(10000);
    s.wifi.noteApActivity(s.now);
  }
  TEST_ASSERT_FALSE(s.wifi.apActive());
}

void test_failed_test_restores_previous_network() {
  Sim s;
  s.connectHome();
  s.wifi.startTest("Bestaat niet", "wachtwoord", s.now);
  s.run(1000);
  TEST_ASSERT_EQUAL(WifiPhase::TestingConfig, s.wifi.phase(s.now));
  s.until([&] { return s.wifi.test() == WifiTest::Failed; }, 60000);
  TEST_ASSERT_EQUAL(WifiFail::NoSsid, s.wifi.testFail());
  TEST_ASSERT_TRUE(s.wifi.testRestored());
  TEST_ASSERT_EQUAL_STRING("Thuis", s.wifi.ssid().c_str());
  TEST_ASSERT_EQUAL(WifiPhase::RestoringConfig, s.wifi.phase(s.now));
  s.until([&] { return s.wifi.up(); }, 20000);
  TEST_ASSERT_EQUAL(1, s.count(WifiEvent::TestFailed));
}

void test_second_test_restores_original_network() {
  Sim s;
  s.connectHome();
  s.wifi.startTest("Fout 1", "wachtwoord", s.now);
  s.run(5000);
  s.wifi.startTest("Fout 2", "wachtwoord", s.now);
  s.until([&] { return s.wifi.test() == WifiTest::Failed; }, 60000);
  TEST_ASSERT_EQUAL_STRING("Thuis", s.wifi.ssid().c_str());
}

void test_failed_test_keeps_hotspot() {
  Sim s;
  s.wifi.configure("", "", s.now);
  s.run(1000);
  s.wifi.startTest("Thuis", "fout-wachtwoord", s.now);
  s.until([&] { return s.wifi.test() == WifiTest::Failed; }, 60000);
  TEST_ASSERT_EQUAL(WifiFail::AuthFailed, s.wifi.testFail());
  TEST_ASSERT_FALSE(s.wifi.testRestored());
  TEST_ASSERT_TRUE(s.wifi.apActive());
  TEST_ASSERT_EQUAL(0, s.radio.apStops);
}

void test_outage_never_clears_settings() {
  Sim s;
  s.connectHome();
  s.radio.routerOn = false;
  s.run(24 * 3600000UL);
  TEST_ASSERT_EQUAL_STRING("Thuis", s.wifi.ssid().c_str());
  TEST_ASSERT_EQUAL_STRING("goed-wachtwoord", s.wifi.password().c_str());
}

void test_hotspot_start_failure_backs_off_and_recovers() {
  Sim s;
  s.radio.apBroken = true;
  s.wifi.configure("", "", s.now);
  s.run(3600000);
  TEST_ASSERT_FALSE(s.wifi.apActive());
  TEST_ASSERT_EQUAL(WifiPhase::NotConfigured, s.wifi.phase(s.now));
  TEST_ASSERT_LESS_THAN(25, s.radio.apStarts);  // No fast retry loop
  TEST_ASSERT_GREATER_THAN(0, s.radio.resets);
  TEST_ASSERT_EQUAL(s.radio.apStarts, s.wifi.apStartFailures());
  s.radio.apBroken = false;
  s.until([&] { return s.wifi.apActive(); }, WifiMachine::kApRetryMaxMs + 1000);
}

void test_broken_hotspot_does_not_stop_reconnecting() {
  Sim s;
  s.connectHome();
  s.radio.apBroken = true;
  s.radio.routerOn = false;
  s.run(600000);
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, 60000);
}

void test_vanished_hotspot_is_restarted() {
  Sim s;
  s.wifi.configure("", "", s.now);
  s.run(1000);
  s.radio.apOn = false;
  s.now += WifiMachine::kApCheckMs;
  s.wifi.step(s.now);
  s.wifi.step(s.now += kStepMs);
  TEST_ASSERT_EQUAL(1, s.count(WifiEvent::ApVanished));
  TEST_ASSERT_TRUE(s.wifi.apActive());
  TEST_ASSERT_TRUE(s.radio.apOn);
}

void test_scan_through_hotspot_during_outage() {
  Sim s;
  s.radio.routerOn = false;
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.until([&] { return s.wifi.apActive(); }, 40000);
  s.radio.clients = 1;
  for (int i = 0; i < 30; ++i) {  // Ask at every phase of the connection attempts
    s.run(7300);
    s.wifi.noteApActivity(s.now);
    TEST_ASSERT_TRUE(s.wifi.requestScan(s.now));
    TEST_ASSERT_TRUE(s.wifi.requestScan(s.now));  // Joins the first request
    s.until([&] { return !s.wifi.scanBusy(); }, 5000);
    TEST_ASSERT_EQUAL(WifiScan::Done, s.wifi.scan());
  }
  TEST_ASSERT_EQUAL(30, s.radio.scanStarts);
  TEST_ASSERT_TRUE(s.wifi.apActive());
}

void test_scan_failure_and_timeout() {
  Sim s;
  s.wifi.configure("", "", s.now);
  s.run(1000);
  s.radio.scanBroken = true;
  s.wifi.requestScan(s.now);
  s.run(100);
  TEST_ASSERT_EQUAL(WifiScan::Failed, s.wifi.scan());
  s.radio.scanBroken = false;
  s.radio.scanHangs = true;
  s.wifi.requestScan(s.now);
  s.run(WifiMachine::kScanMs + 200);
  TEST_ASSERT_EQUAL(WifiScan::Failed, s.wifi.scan());
  TEST_ASSERT_FALSE(s.radio.scanning);
}

void test_scan_waits_for_http_request() {
  Sim s;
  s.connectHome();
  s.wifi.setRadioBusy(true);
  s.wifi.requestScan(s.now);
  s.run(5000);
  TEST_ASSERT_EQUAL(0, s.radio.scanStarts);
  s.wifi.setRadioBusy(false);
  s.run(100);
  TEST_ASSERT_EQUAL(1, s.radio.scanStarts);
}

void test_no_scan_during_settings_test() {
  Sim s;
  s.connectHome();
  s.wifi.startTest("Anders", "wachtwoord", s.now);
  TEST_ASSERT_FALSE(s.wifi.requestScan(s.now));
}

void test_clearing_the_network_opens_setup_hotspot() {
  Sim s;
  s.connectHome();
  s.wifi.configure("", "", s.now);
  s.run(100);
  TEST_ASSERT_FALSE(s.wifi.up());
  TEST_ASSERT_EQUAL(WifiPhase::SetupAp, s.wifi.phase(s.now));
}

void setSpare(Sim& s, const char* password = "reserve-wachtwoord") {
  s.wifi.setSpare("Reserve", password, s.now);
}

void test_spare_takes_over_and_primary_returns() {
  Sim s;
  s.radio.spareOn = true;
  setSpare(s);
  s.connectHome();
  TEST_ASSERT_FALSE(s.wifi.onSpare());
  TEST_ASSERT_EQUAL(1, s.radio.begins);

  s.radio.routerOn = false;
  s.until([&] { return !s.wifi.up(); }, 1000);
  TEST_ASSERT_TRUE(s.until([&] { return s.wifi.up(); }, 60000) < 10000);
  TEST_ASSERT_TRUE(s.wifi.onSpare());
  TEST_ASSERT_EQUAL_STRING("Reserve", s.radio.trySsid.c_str());
  TEST_ASSERT_EQUAL_STRING("Thuis", s.wifi.ssid().c_str());  // Still the configured network

  // Each look at the absent network is short, and the pauses grow
  s.until([&] { return s.count(WifiEvent::TryPrimary) == 1; }, WifiMachine::kPrimaryRetryMinMs + 1000);
  TEST_ASSERT_TRUE(s.until([&] { return s.wifi.up(); }, 60000) < 10000);
  TEST_ASSERT_TRUE(s.wifi.onSpare());
  s.run(WifiMachine::kPrimaryRetryMinMs * 2 - 1000);
  TEST_ASSERT_EQUAL(1, s.count(WifiEvent::TryPrimary));

  s.radio.routerOn = true;
  s.until([&] { return s.count(WifiEvent::TryPrimary) == 2; }, 5000);
  s.until([&] { return s.wifi.up(); }, 10000);
  TEST_ASSERT_FALSE(s.wifi.onSpare());
  s.run(WifiMachine::kPrimaryRetryMaxMs);
  TEST_ASSERT_EQUAL(2, s.count(WifiEvent::TryPrimary));
  TEST_ASSERT_EQUAL(1, s.count(WifiEvent::Lost));
  TEST_ASSERT_EQUAL(0, s.radio.apStarts);
}

void test_spare_is_tried_every_six_hours_at_most() {
  Sim s;
  s.radio.spareOn = true;
  s.radio.routerOn = false;
  setSpare(s);
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.run(3 * 86400000UL);
  TEST_ASSERT_TRUE(s.count(WifiEvent::TryPrimary) >= 12);
  TEST_ASSERT_TRUE(s.count(WifiEvent::TryPrimary) <= 17);
  TEST_ASSERT_EQUAL(0, s.radio.apStarts);
}

void test_both_networks_gone_still_opens_hotspot() {
  Sim s;
  setSpare(s);
  s.connectHome();
  s.radio.routerOn = false;
  s.until([&] { return !s.wifi.up(); }, 1000);
  const uint32_t t = s.until([&] { return s.wifi.apActive(); }, 60000);
  TEST_ASSERT_TRUE(t >= WifiMachine::kFallbackWithSpareMs);
  TEST_ASSERT_TRUE(t <= WifiMachine::kFallbackWithSpareMs + 5000);
  // With the hotspot on, both networks keep getting their turn
  s.radio.spareOn = true;
  s.until([&] { return s.wifi.up(); }, 60000);
  TEST_ASSERT_TRUE(s.wifi.onSpare());
  s.until([&] { return !s.wifi.apActive(); }, 60000);
}

void test_wrong_spare_password_does_not_hurt() {
  Sim s;
  s.radio.spareOn = true;
  setSpare(s, "verkeerd");
  s.connectHome();
  s.radio.routerOn = false;
  s.run(3600000);
  TEST_ASSERT_FALSE(s.wifi.up());
  TEST_ASSERT_TRUE(s.wifi.apActive());
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, WifiMachine::kBackoffMaxMs + 60000);
  TEST_ASSERT_FALSE(s.wifi.onSpare());
}

void test_unstable_primary_moves_to_spare() {
  Sim s;
  s.radio.spareOn = true;
  setSpare(s);
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.until([&] { return s.wifi.up(); }, 10000);
  s.run(5000);
  s.radio.routerOn = false;
  s.run(100);
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up() && s.wifi.onSpare(); }, 10000);
}

void test_settings_test_ignores_spare() {
  Sim s;
  s.radio.spareOn = true;
  setSpare(s);
  s.connectHome();
  s.wifi.startTest("Onbekend", "wachtwoord", s.now);
  s.until([&] { return s.wifi.test() != WifiTest::Running; }, 60000);
  TEST_ASSERT_TRUE(s.wifi.test() == WifiTest::Failed);
  s.until([&] { return s.wifi.up(); }, 10000);
  TEST_ASSERT_FALSE(s.wifi.onSpare());
}

void test_primary_retry_waits_for_request_and_spare_can_be_removed() {
  Sim s;
  s.radio.spareOn = true;
  s.radio.routerOn = false;
  setSpare(s);
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.until([&] { return s.wifi.up(); }, 20000);
  s.wifi.setRadioBusy(true);
  s.run(WifiMachine::kPrimaryRetryMinMs * 2);
  TEST_ASSERT_EQUAL(0, s.count(WifiEvent::TryPrimary));
  s.wifi.setRadioBusy(false);
  s.run(100);
  TEST_ASSERT_EQUAL(1, s.count(WifiEvent::TryPrimary));
  s.until([&] { return s.wifi.up(); }, 20000);
  s.wifi.setSpare("", "", s.now);
  TEST_ASSERT_FALSE(s.wifi.onSpare());
  s.until([&] { return s.wifi.apActive(); }, 40000);
  TEST_ASSERT_EQUAL_STRING("Thuis", s.radio.trySsid.c_str());
}

void test_millis_rollover() {
  // Every scenario below crosses the 32-bit rollover at a different moment
  for (uint32_t offset = 1000; offset < 400000; offset += 23000) {
    Sim s(0xFFFFFFFFu - offset);
    s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
    s.until([&] { return s.wifi.up(); }, 10000);
    s.run(40000);
    s.radio.routerOn = false;
    const uint32_t t = s.until([&] { return s.wifi.apActive(); }, 40000);
    TEST_ASSERT_LESS_OR_EQUAL(30000, t);
    s.run(200000);
    s.radio.routerOn = true;
    s.until([&] { return s.wifi.up(); }, WifiMachine::kBackoffMaxMs + 30000);
    s.until([&] { return !s.wifi.apActive(); }, 60000);
  }
}

void test_idle_client_for_weeks_across_rollover() {
  Sim s;
  s.radio.routerOn = false;
  s.wifi.configure("Thuis", "goed-wachtwoord", s.now);
  s.until([&] { return s.wifi.apActive(); }, 40000);
  s.radio.clients = 1;
  s.run(1000);
  // 60 days in steps of 10 s
  for (uint32_t i = 0; i < 60UL * 8640UL; ++i) s.wifi.step(s.now += 10000);
  s.radio.routerOn = true;
  s.until([&] { return s.wifi.up(); }, WifiMachine::kBackoffMaxMs + 30000);
}

void test_password_rules() {
  TEST_ASSERT_TRUE(isValidWifiPassword(""));
  TEST_ASSERT_FALSE(isValidWifiPassword("1234567"));
  TEST_ASSERT_TRUE(isValidWifiPassword("12345678"));
  TEST_ASSERT_TRUE(isValidWifiPassword("w\xC3\xA9\"'<>&\\ 1"));
  TEST_ASSERT_TRUE(isValidWifiPassword(std::string(63, 'z')));
  TEST_ASSERT_FALSE(isValidWifiPassword(std::string(64, 'z')));
  TEST_ASSERT_TRUE(isValidWifiPassword(std::string(64, 'a')));
  TEST_ASSERT_FALSE(isValidWifiPassword(std::string(65, 'a')));
  TEST_ASSERT_FALSE(isValidApPassword(""));
  TEST_ASSERT_FALSE(isValidApPassword("1234567"));
  TEST_ASSERT_TRUE(isValidApPassword("ABCD-1234"));
  TEST_ASSERT_FALSE(isValidApPassword("ABCD-1234\n"));
  TEST_ASSERT_FALSE(isValidApPassword(std::string(64, 'a')));
}

void test_hostname() {
  TEST_ASSERT_EQUAL_STRING("Serre-boven", toHostname("Serre boven", "x").c_str());
  TEST_ASSERT_EQUAL_STRING("caf-1", toHostname(" caf\xC3\xA9 #1!", "x").c_str());
  TEST_ASSERT_EQUAL_STRING("OpenTempNode-AB12", toHostname("\xF0\x9F\x8C\xA1", "OpenTempNode-AB12").c_str());
  TEST_ASSERT_EQUAL(32, toHostname(std::string(60, 'a'), "x").size());
}

void test_scan_results_sorted_and_unique() {
  std::vector<WifiNetwork> list;
  const auto add = [&](const char* ssid, int16_t rssi, uint8_t channel) {
    WifiNetwork n;
    n.ssid = ssid;
    n.rssi = rssi;
    n.channel = channel;
    addScanResult(list, n);
  };
  add("A", -80, 1);
  add("B", -60, 6);
  add("A", -50, 11);
  add("", -20, 1);
  add("A", -70, 3);
  for (int i = 0; i < 30; ++i) add(("N" + std::to_string(i)).c_str(), static_cast<int16_t>(-90 - i), 1);
  finishScanResults(list);
  TEST_ASSERT_EQUAL(kMaxScanResults, list.size());
  TEST_ASSERT_EQUAL_STRING("A", list[0].ssid.c_str());
  TEST_ASSERT_EQUAL(-50, list[0].rssi);
  TEST_ASSERT_EQUAL(11, list[0].channel);
  TEST_ASSERT_EQUAL_STRING("B", list[1].ssid.c_str());
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_first_boot_opens_setup_hotspot);
  RUN_TEST(test_normal_connection_without_hotspot);
  RUN_TEST(test_wrong_password_opens_fallback_within_30s);
  RUN_TEST(test_long_outage_and_return_without_reboot);
  RUN_TEST(test_short_outage_reconnects_without_hotspot);
  RUN_TEST(test_dhcp_failure_opens_fallback);
  RUN_TEST(test_flapping_does_not_toggle_hotspot);
  RUN_TEST(test_idle_client_does_not_block_recovery);
  RUN_TEST(test_active_session_is_not_interrupted);
  RUN_TEST(test_endless_session_still_allows_recovery);
  RUN_TEST(test_hotspot_stays_for_user_after_connecting);
  RUN_TEST(test_hotspot_closes_despite_endless_activity);
  RUN_TEST(test_failed_test_restores_previous_network);
  RUN_TEST(test_second_test_restores_original_network);
  RUN_TEST(test_failed_test_keeps_hotspot);
  RUN_TEST(test_outage_never_clears_settings);
  RUN_TEST(test_hotspot_start_failure_backs_off_and_recovers);
  RUN_TEST(test_broken_hotspot_does_not_stop_reconnecting);
  RUN_TEST(test_vanished_hotspot_is_restarted);
  RUN_TEST(test_scan_through_hotspot_during_outage);
  RUN_TEST(test_scan_failure_and_timeout);
  RUN_TEST(test_scan_waits_for_http_request);
  RUN_TEST(test_no_scan_during_settings_test);
  RUN_TEST(test_clearing_the_network_opens_setup_hotspot);
  RUN_TEST(test_spare_takes_over_and_primary_returns);
  RUN_TEST(test_spare_is_tried_every_six_hours_at_most);
  RUN_TEST(test_both_networks_gone_still_opens_hotspot);
  RUN_TEST(test_wrong_spare_password_does_not_hurt);
  RUN_TEST(test_unstable_primary_moves_to_spare);
  RUN_TEST(test_settings_test_ignores_spare);
  RUN_TEST(test_primary_retry_waits_for_request_and_spare_can_be_removed);
  RUN_TEST(test_millis_rollover);
  RUN_TEST(test_idle_client_for_weeks_across_rollover);
  RUN_TEST(test_password_rules);
  RUN_TEST(test_hostname);
  RUN_TEST(test_scan_results_sorted_and_unique);
  return UNITY_END();
}
