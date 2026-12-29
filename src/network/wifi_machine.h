#pragma once

#include <cstdint>
#include <string>

namespace otn {

// What the station side of the radio reports right now
enum class WifiLink : uint8_t {
  Down = 0,        // Idle, or still searching / authenticating
  Associated = 1,  // Joined the network, waiting for an IP address
  Up = 2,          // Joined and a valid IP address
  NoSsid = 3,      // The attempt ended: network not found
  AuthFailed = 4,  // The attempt ended: password refused
};

// Why the last connection attempt failed or the connection was lost
enum class WifiFail : uint8_t { None = 0, NoSsid, AuthFailed, NoIp, Timeout, Lost };

// One word for the whole situation, derived from the machine's parts (status page and API)
enum class WifiPhase : uint8_t {
  NotConfigured = 0,
  Connecting,
  WaitingForIp,
  Connected,
  ConnectionLost,
  SetupAp,
  FallbackAp,
  ApSession,       // Hotspot active and somebody is managing the device through it
  Reconnecting,    // Controlled attempt while the hotspot stays on
  TestingConfig,   // Trying changed WiFi settings
  RestoringConfig, // The test failed; going back to the previous settings
};

enum class WifiTest : uint8_t { None = 0, Running, Ok, Failed };
enum class WifiScan : uint8_t { Idle = 0, Waiting, Running, Done, Failed };

enum class WifiEvent : uint8_t {
  Connected = 0,   // arg: 1 while the hotspot is still on
  Lost,
  ApStarted,       // arg: 1 = setup (no network configured), 0 = fallback
  ApStartFailed,   // arg: number of failures in a row
  ApStopped,
  ApVanished,      // The radio no longer had the hotspot that should be on
  TestOk,
  TestFailed,      // arg: 1 = the previous settings are being restored
  TryPrimary,      // Left the working spare network to see whether the normal one is back
};

// The few radio operations the machine needs. The device implementation wraps the Arduino WiFi
// library; tests use a simulated radio and router.
class WifiRadio {
 public:
  virtual ~WifiRadio() = default;
  virtual void staBegin(const std::string& ssid, const std::string& password, bool keepAp) = 0;
  virtual void staStop() = 0;
  virtual WifiLink staLink() = 0;
  // Starts hotspot and DNS. True only when both run and the hotspot has a valid IP address.
  virtual bool apStart(bool keepSta) = 0;
  virtual bool apStop(bool keepSta) = 0;
  virtual bool apHealthy() = 0;
  virtual uint8_t apClients() = 0;
  virtual void reset() = 0;  // Switches the radio off so that the next start begins clean
  virtual bool scanStart() = 0;
  virtual WifiScan scanPoll() = 0;  // Running, Done or Failed
  virtual void scanStop() = 0;
  virtual uint32_t random() = 0;
};

class WifiListener {
 public:
  virtual ~WifiListener() = default;
  virtual void onWifiEvent(WifiEvent event, uint32_t arg) = 0;
};

// Decides when to connect, when the hotspot must be on and when the shared radio may leave the
// hotspot's channel. Never blocks, works across the millis() rollover and is the only owner of
// reconnecting: the automatic reconnect of the WiFi SDK stays off.
//
//  - The hotspot comes on without a configured network, or after kFallbackAfterMs without a
//    connection. A connection only ends the outage once it has been stable for kStableMs, so a
//    flapping network cannot switch the hotspot on and off.
//  - Internet, NTP and API play no part here: only association and a valid IP address count.
//  - Connection attempts move the radio to other channels and can disconnect hotspot clients. They
//    therefore wait while somebody manages the device, but never longer than kSessionMaxMs.
//  - With a spare network, a failed attempt or unstable connection is followed by the other one. Tests of
//    changed settings only use the network under test. While the spare is in use, the normal network
//    is tried now and then, at growing intervals because each try interrupts a working connection.
class WifiMachine {
 public:
  static constexpr uint32_t kAttemptMs = 20000;         // Search and authentication
  static constexpr uint32_t kAttemptWithIpMs = 30000;   // Same, when associated and waiting for DHCP
  static constexpr uint32_t kMinAttemptMs = 3000;       // Ignore a "not found" of the previous attempt
  static constexpr uint32_t kSettleMs = 500;            // Ignore a leftover "connected" status
  static constexpr uint32_t kQuickRetryMs = 1000;       // Between attempts before the hotspot is on
  static constexpr uint32_t kBackoffMinMs = 15000;      // Between attempts while the hotspot is on
  static constexpr uint32_t kBackoffMaxMs = 300000;
  static constexpr uint32_t kFallbackAfterMs = 25000;
  static constexpr uint32_t kFallbackWithSpareMs = 45000;  // Time for one full attempt on each
  static constexpr uint32_t kStableMs = 30000;
  static constexpr uint32_t kLingerWithClientMs = 120000;  // Time to read the new address
  static constexpr uint32_t kLingerMaxMs = 900000;
  static constexpr uint32_t kSessionIdleMs = 180000;    // A session ends this long after the last action
  static constexpr uint32_t kSessionMaxMs = 1800000;    // Then one attempt is allowed anyway
  static constexpr uint32_t kClientGraceMs = 60000;     // Time to open a browser after joining
  static constexpr uint32_t kApRetryMinMs = 5000;
  static constexpr uint32_t kApRetryMaxMs = 300000;
  static constexpr uint8_t kApFailuresBeforeReset = 3;
  static constexpr uint32_t kApCheckMs = 5000;
  static constexpr uint32_t kTestMs = 30000;
  static constexpr uint32_t kTestStableMs = 3000;
  static constexpr uint32_t kPrimaryRetryMinMs = 600000;    // On the spare: first try after 10 min
  static constexpr uint32_t kPrimaryRetryMaxMs = 21600000;  // and at least every 6 hours
  static constexpr uint32_t kScanMs = 15000;
  static constexpr uint32_t kScanWaitMs = 10000;        // For a running HTTP request to finish

  WifiMachine(WifiRadio& radio, WifiListener& listener) : radio_(radio), listener_(listener) {}

  // Uses these settings from now on, without a test (boot, cleared network, forced save).
  void configure(const std::string& ssid, const std::string& password, uint32_t now);
  // Tries changed settings. On failure the previous network, if any, is restored.
  void startTest(const std::string& ssid, const std::string& password, uint32_t now);
  // Second network for when the first one fails; an empty name means none. Survives configure().
  void setSpare(const std::string& ssid, const std::string& password, uint32_t now);
  void reconnect(uint32_t now);
  void step(uint32_t now);

  // A meaningful request came in through the hotspot (not: background status polling).
  void noteApActivity(uint32_t now);
  // An HTTP request is running beside the main loop: do not start a scan right now.
  void setRadioBusy(bool busy) { radioBusy_ = busy; }
  // False when a test of changed settings is running. Joins a scan that is already running.
  bool requestScan(uint32_t now);

  bool up() const { return sta_ == Sta::Up; }
  bool onSpare() const { return onSpare_; }  // The current or latest attempt uses the spare network
  bool apActive() const { return apActive_; }
  bool associatedWithoutIp() const { return sta_ == Sta::WaitingForIp; }
  WifiPhase phase(uint32_t now) const;
  WifiFail lastFail() const { return lastFail_; }
  bool everConnected() const { return everConnected_; }
  bool sessionActive(uint32_t now) const;
  uint8_t apClientCount() const { return clients_; }
  uint32_t apStartFailures() const { return apFailures_; }
  uint32_t attempts() const { return attempts_; }
  uint32_t disconnects() const { return disconnects_; }
  uint32_t msUntilAttempt(uint32_t now) const;   // 0 = now, waiting for a session, or not planned
  uint32_t msUntilApStop(uint32_t now) const;    // 0 = not planned
  uint32_t retryDelayMs() const { return backoffMs_; }

  WifiTest test() const { return test_; }
  WifiFail testFail() const { return testFail_; }
  bool testRestored() const { return testHasPrevious_; }
  uint32_t testId() const { return testId_; }
  WifiScan scan() const { return scan_; }
  bool scanBusy() const { return scan_ == WifiScan::Waiting || scan_ == WifiScan::Running; }

  // The normal network, also while the spare is in use
  const std::string& ssid() const { return ssid_; }
  const std::string& password() const { return password_; }

 private:
  enum class Sta : uint8_t { Off, Trying, WaitingForIp, Up, Backoff };

  static bool reached(uint32_t now, uint32_t deadline) {
    return static_cast<int32_t>(now - deadline) >= 0;
  }
  bool attempting() const { return sta_ == Sta::Trying || sta_ == Sta::WaitingForIp; }
  bool attemptMustWait(uint32_t now) const;
  bool hasSpare() const { return !spareSsid_.empty() && !ssid_.empty(); }
  void use(const std::string& ssid, const std::string& password, uint32_t now);
  void startAttempt(uint32_t now, bool mayInterruptSession);
  void postponeAttempt(uint32_t now);
  void endAttempt(WifiFail fail, uint32_t now);
  void tryPrimary(uint32_t now);
  void stepClients(uint32_t now);
  void stepSta(uint32_t now);
  void stepTest(uint32_t now);
  void stepScan(uint32_t now);
  void stepAp(uint32_t now);
  void finishScan(WifiScan result, uint32_t now);

  WifiRadio& radio_;
  WifiListener& listener_;
  std::string ssid_;
  std::string password_;
  std::string spareSsid_;
  std::string sparePassword_;
  bool onSpare_ = false;
  uint32_t primaryRetryMs_ = kPrimaryRetryMinMs;

  Sta sta_ = Sta::Off;
  WifiFail lastFail_ = WifiFail::None;
  bool attemptProtected_ = false;  // Asked for by the user or overdue: hotspot activity must not stop it
  bool everConnected_ = false;
  uint32_t attemptMs_ = 0;
  uint32_t nextAttemptMs_ = 0;
  uint32_t backoffMs_ = kBackoffMinMs;
  uint32_t upMs_ = 0;
  bool stable_ = false;
  bool outage_ = false;
  uint32_t outageMs_ = 0;
  uint32_t attempts_ = 0;
  uint32_t disconnects_ = 0;

  bool apWanted_ = false;
  bool apActive_ = false;
  uint8_t apFailuresInRow_ = 0;
  uint32_t apFailures_ = 0;
  uint32_t apRetryMs_ = 0;
  uint32_t apRetryDelayMs_ = 0;  // 0 = no failed start pending
  uint32_t apCheckMs_ = 0;

  uint8_t clients_ = 0;
  uint32_t clientsMs_ = 0;
  bool session_ = false;
  uint32_t sessionStartMs_ = 0;
  uint32_t sessionLastMs_ = 0;

  WifiTest test_ = WifiTest::None;
  WifiFail testFail_ = WifiFail::None;
  bool testHasPrevious_ = false;
  bool restoring_ = false;
  uint32_t testMs_ = 0;
  uint32_t testId_ = 0;
  std::string previousSsid_;
  std::string previousPassword_;

  WifiScan scan_ = WifiScan::Idle;
  uint32_t scanMs_ = 0;
  bool radioBusy_ = false;
};

}  // namespace otn
