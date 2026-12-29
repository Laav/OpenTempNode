// Runs the real AppController, scheduler, buffer, telemetry client and configuration code against a
// simulated clock, sensor, WiFi network, file system and server. Weeks of operation, including
// outages and restarts, take a few seconds. This does not replace the endurance tests on real
// hardware in docs/hardwaretestplan.md: TLS, heap, radio and flash are simulated here.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include <ArduinoJson.h>
#include <mbedtls/sha256.h>
#include <psa/crypto.h>
#include <unity.h>

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>

static time_t simTime(time_t*);

// Compile the device variant of the sources in a namespace of its own, next to the library build.
#undef OTN_NATIVE_TEST
#define otn otn_sim
#define time simTime
// The firmware version changes with a simulated update, and the test keys sign the manifests.
#include "app_version.h"
#include "ota_trusted_keys.h"
#include "../test_ota_signature/vectors.h"
static const char* simVersion = FW_VERSION;
namespace otn_sim {
namespace ota {
const TrustedPublicKey kSimKeys[] = {{"test-active", kActivePoint, false}, {"test-revoked", kRevokedPoint, true}};
}
}
#define kFirmwareVersion simVersion
#define kTrustedOtaKeys kSimKeys
#include "app/app_controller.cpp"
#include "config/config_schema.cpp"
#include "config/config_store.cpp"
#include "diagnostics/diag_log.cpp"
#include "network/network_manager.cpp"
#undef time

// Platform primitives keep their native implementation.
#define OTN_NATIVE_TEST 1
#include "ota/ota_signature.cpp"
#include "ota/fw_image_check.cpp"
#include "app/portal_config.cpp"
#include "ota/portal_update.cpp"
#include "ota/semver.cpp"
#include "security/base64.cpp"
#include "security/ecdsa_p256.cpp"
#include "security/hmac_helper.cpp"
#include "sensors/temp_filter.cpp"
#include "sensors/reading_history.cpp"
#include "app/serial_cmd.cpp"
#include "network/wifi_machine.cpp"
#include "network/wifi_util.cpp"
#include "telemetry/api_response.cpp"
#include "telemetry/payload_builder.cpp"
#include "telemetry/telemetry_buffer.cpp"
#undef OTN_NATIVE_TEST
#define time simTime
#include "telemetry/telemetry_client.cpp"
#undef time

using namespace otn;

namespace {

constexpr uint64_t kSec = 1000;
constexpr uint64_t kMinute = 60 * kSec;
constexpr uint64_t kHour = 60 * kMinute;
constexpr uint64_t kDay = 24 * kHour;
constexpr uint32_t kEpochStart = 1800000000UL;

struct Restart {};

struct Received {
  uint64_t atMs;
  uint32_t measuredAt;
  bool buffered;
  double temperature;
};

struct World {
  uint64_t nowMs = 0;
  uint64_t bootMs = 0;
  bool wifi = true;
  std::string wifiPassword;     // Of the simulated router
  bool ntp = true;
  bool sensorOk = true;
  bool async = false;           // ESP32: requests run beside the main loop
  uint64_t requestMs = 1500;    // Duration of DNS + TLS + request
  std::function<int(const HttpRequest&)> server;  // Returns the HTTP status or a negative error
  std::map<std::string, std::string> files;
  uint32_t fileWrites = 0;
  uint32_t gets = 0;
  std::deque<int> getStatus;  // Answers for the next httpGet() calls; 404 when empty
  std::vector<uint64_t> measuredAtMs;
  std::vector<Received> received;
  uint32_t requests = 0;
  uint32_t restarts = 0;
  uint32_t badSignatures = 0;
  uint32_t rollbacks = 0;
  bool pendingVerify = false;

  // Input for, and view of, the simulated web interface
  std::function<void(DeviceConfig&)> edit;
  bool saved = false;
  std::string tryPassword;
  bool pressTest = false;
  bool pressScan = false;
  bool scanning = false;
  bool testDone = false;
  bool testOk = false;
  uint32_t buffered = 0;
  uint32_t dropped = 0;
  uint32_t failures = 0;
  uint32_t successes = 0;
  std::string lastError;
  bool failWrites = false;
  bool pressRestart = false;
  std::string history;
  double fixedTemperature = -999.0;
  uint32_t retryAfterSec = 0;
  std::string answer;           // Body of a successful request
  bool https = true;
  std::string manifest;         // Body of httpGet() with status 200
  bool spareWifi = false;       // The network "Reserve" is in range
  uint32_t pulls = 0;           // Downloads of firmware
  std::string pullError;
  bool badFirmware = false;     // The new version does not start
  uint32_t dnsAtRequest = 0;
  uint32_t requestsDuringScan = 0;
  bool ledLit = false;
  uint32_t ledFlashes = 0;
  int releasedPin = -1;
  bool pressFind = false;
  bool findOk = false;
  bool secondOk = true;
};
World w;

struct SimRadio {
  bool joining = false;
  std::string ssid;
  std::string password;
  uint64_t beginMs = 0;
  uint64_t scanMs = 0;
  bool ap = false;
  uint32_t dns = 0;
  std::string ntpServer;
  uint32_t ntpStarts = 0;
};
SimRadio radio;

double temperatureAt(uint32_t epoch) {
  if (w.fixedTemperature > -100.0) return w.fixedTemperature;
  return (epoch / 60 % 3000) / 100.0;
}

int storeMeasurement(const HttpRequest& req) {
  JsonDocument doc;
  if (deserializeJson(doc, req.payload)) return 400;
  Received r;
  r.atMs = w.nowMs;
  r.measuredAt = doc["measured_at"] | 0UL;
  r.buffered = doc["buffered"] | false;
  r.temperature = std::atof(doc["sensordatavalues"][0]["value"] | "999");
  w.received.push_back(r);
  const std::string signedText = security::buildHmacSigningInputForMode(
      "hmac_only", req.timestampHeader, "node1", req.payload);
  const uint32_t age = kEpochStart + static_cast<uint32_t>(w.nowMs / 1000) -
                       static_cast<uint32_t>(std::atol(req.timestampHeader.c_str()));
  if (req.signatureHeader != security::hmacSha256Hex("hmac-geheim", signedText) || age > 1) {
    ++w.badSignatures;
  }
  return 200;
}

std::unique_ptr<AppController> app;

void boot() {
  w.bootMs = w.nowMs;
  app.reset(new AppController());
  app->begin();
}

// Runs the main loop until `untilMs`, including the restarts it asks for.
void runUntil(uint64_t untilMs, uint64_t stepMs = 500) {
  while (w.nowMs < untilMs) {
    try {
      app->loop();
    } catch (const Restart&) {
      ++w.restarts;
      w.nowMs += 3 * kSec;
      boot();
    }
    w.nowMs += stepMs;
  }
}

void startWorld(bool async, bool buffer, uint32_t intervalSec) {
  w = World{};
  simVersion = FW_VERSION;
  w.async = async;
  w.server = storeMeasurement;
  DeviceConfig cfg;
  initDefaultConfig(cfg, "node1");
  cfg.deviceId = "node1";
  cfg.apiEnabled = true;
  cfg.apiHost = "meting.example.org";
  cfg.authMode = "hmac_only";
  cfg.hmacSecret = "hmac-geheim";
  cfg.wifiSsid = "Thuis";
  cfg.adminPassword = "geheim123";
  cfg.apPassword = "apwachtwoord";
  cfg.otaCheckEnabled = false;
  cfg.intervalSec = intervalSec;
  cfg.bufferEnabled = buffer;
  std::string json;
  serializeConfigJson(cfg, json, true);
  w.files[defaults::kConfigFilePath] = json;
  boot();
}

// Every measurement in `from`..`to` must be on the server with its own time and value.
void assertDeliveredOnce(uint64_t fromMs, uint64_t toMs) {
  std::map<uint32_t, int> count;
  for (const Received& r : w.received) {
    ++count[r.measuredAt];
    TEST_ASSERT_FLOAT_WITHIN(0.011, temperatureAt(r.measuredAt), r.temperature);
  }
  uint32_t expected = 0;
  for (uint64_t ms : w.measuredAtMs) {
    if (ms < fromMs || ms > toMs) continue;
    ++expected;
    TEST_ASSERT_EQUAL_INT(1, count[kEpochStart + static_cast<uint32_t>(ms / 1000)]);
  }
  TEST_ASSERT_GREATER_THAN(0, expected);
}

}  // namespace

// --- Simulated platform ------------------------------------------------------------------------

static time_t simTime(time_t*) {
  return w.ntp ? static_cast<time_t>(kEpochStart + w.nowMs / 1000) : 100;
}
FakeSerial Serial;
uint32_t millis() { return static_cast<uint32_t>(w.nowMs - w.bootMs); }
uint32_t micros() { return static_cast<uint32_t>((w.nowMs - w.bootMs) * 1000ULL); }
void delay(uint32_t ms) { w.nowMs += ms; }

namespace otn {
namespace hal {
void initWatchdog() {}
void feedWatchdog() {}
std::string getChipIdString() { return "node1"; }
std::string getMacString() { return "00:11:22:33:44:55"; }
std::string getHardwareType() { return "esp32"; }
uint32_t getFreeHeap() { return 100000; }
uint32_t getMaxAllocBlock() { return 60000; }
void resetFreeContStack() {}
uint32_t getFreeContStack() { return 0; }
std::string getResetReason() { return "SIM"; }
std::string getResetInfo() { return "SIM"; }
void restartDevice() { throw Restart{}; }
void ledWrite(uint8_t, bool on) {
  w.ledFlashes += on && !w.ledLit ? 1 : 0;
  w.ledLit = on;
}
void ledRelease(uint8_t pin) { w.releasedPin = pin; }
void enableEntropySource() {}
void fillRandomBytes(uint8_t* out, size_t len) { std::memset(out, 1, len); }
void setCrashBreadcrumb(const char*) {}
CrashBreadcrumb getPreviousCrashBreadcrumb() { return CrashBreadcrumb{}; }
bool storageBegin() { return true; }
bool storageExists(const char* path) { return w.files.count(path) > 0; }
bool storageReadFile(const char* path, std::string& out, size_t maxBytes) {
  if (!storageExists(path) || w.files[path].size() > maxBytes) return false;
  out = w.files[path];
  return true;
}
bool storageWriteFileAtomic(const char* path, const char*, const std::string& content) {
  if (w.failWrites) return false;
  ++w.fileWrites;
  w.files[path] = content;
  return content.size() <= 8192;
}
bool storageRemove(const char* path) { return w.files.erase(path) > 0; }
HttpResponse httpGet(bool, const std::string&, uint16_t) {
  HttpResponse res;
  res.statusCode = w.getStatus.empty() ? 404 : w.getStatus.front();
  if (!w.getStatus.empty()) w.getStatus.pop_front();
  if (w.getStatus.empty() && !w.manifest.empty()) {
    res.statusCode = 200;
    res.body = w.manifest;
  }
  res.ok = res.statusCode == 200;
  ++w.gets;
  return res;
}
bool performPullOta(const std::string& url, const std::string& sha, uint32_t size, uint16_t, std::string& err) {
  ++w.pulls;
  w.nowMs += 40 * kSec;
  TEST_ASSERT_EQUAL_STRING("https://example.test/32.bin", url.c_str());
  TEST_ASSERT_EQUAL(64, sha.size());
  TEST_ASSERT_EQUAL_UINT32(1500, size);
  err = w.pullError;
  if (!err.empty()) return false;
  if (!w.badFirmware) simVersion = "OTN-9.8.7";
  w.pendingVerify = !w.badFirmware;
  return true;
}
bool hasPendingOtaVerify() { return w.pendingVerify; }
bool confirmOtaValid() {
  w.pendingVerify = false;
  return true;
}
void rejectOtaAndRollback() {
  ++w.rollbacks;
  w.pendingVerify = false;
  throw Restart{};
}
bool wasOtaRolledBack() { return w.rollbacks > 0; }
}  // namespace hal

// A router that accepts the network "Thuis" and hands out an address within a second
void ArduinoWifiRadio::begin(const std::string&, const std::string& password) {
  apPassword_ = password;
  radio = SimRadio{};
}
void ArduinoWifiRadio::setHostname(const std::string&) {}
void ArduinoWifiRadio::setTxPower(uint8_t) {}
void ArduinoWifiRadio::processDns() {}
void ArduinoWifiRadio::setDns(const uint32_t* servers) { radio.dns = servers ? servers[0] : 0; }
void ArduinoWifiRadio::startNtp(const char* server1, const char*) {
  radio.ntpServer = server1;
  ++radio.ntpStarts;
}
bool ArduinoWifiRadio::mdnsStart(const std::string&) { return false; }
void ArduinoWifiRadio::mdnsStop() {}
void ArduinoWifiRadio::staBegin(const std::string& ssid, const std::string& password, bool) {
  radio.joining = true;
  radio.ssid = ssid;
  radio.password = password;
  radio.beginMs = w.nowMs;
}
void ArduinoWifiRadio::staStop() { radio.joining = false; }
WifiLink ArduinoWifiRadio::staLink() {
  if (radio.joining && w.spareWifi && radio.ssid == "Reserve") {
    return w.nowMs - radio.beginMs >= kSec ? WifiLink::Up : WifiLink::Associated;
  }
  if (radio.joining && w.wifi && radio.ssid == "Thuis" && radio.password == w.wifiPassword) {
    return w.nowMs - radio.beginMs >= kSec ? WifiLink::Up : WifiLink::Associated;
  }
  return WifiLink::Down;
}
bool ArduinoWifiRadio::staUp() const {
  return const_cast<ArduinoWifiRadio*>(this)->staLink() == WifiLink::Up;
}
bool ArduinoWifiRadio::apStart(bool) { return radio.ap = true; }
bool ArduinoWifiRadio::apStop(bool) { return !(radio.ap = false); }
bool ArduinoWifiRadio::apHealthy() { return radio.ap; }
uint8_t ArduinoWifiRadio::apClients() { return 0; }
void ArduinoWifiRadio::reset() { radio = SimRadio{}; }
bool ArduinoWifiRadio::scanStart() {
  radio.scanMs = w.nowMs;
  return true;
}
WifiScan ArduinoWifiRadio::scanPoll() {
  return w.nowMs - radio.scanMs < 3 * kSec ? WifiScan::Running : WifiScan::Done;
}
void ArduinoWifiRadio::scanStop() {}
uint32_t ArduinoWifiRadio::random() { return 7777; }
std::string ArduinoWifiRadio::staIp() const { return "192.168.1.2"; }
std::string ArduinoWifiRadio::staSsid() const { return radio.ssid; }
std::string ArduinoWifiRadio::apIp() const { return "192.168.4.1"; }
int32_t ArduinoWifiRadio::rssi() const { return -60; }
uint8_t ArduinoWifiRadio::channel() const { return 6; }
const char* ArduinoWifiRadio::modeName() const { return radio.ap ? "ap_sta" : "sta"; }
uint8_t ArduinoWifiRadio::lastDisconnectReason() const { return 0; }

void TempService::begin(SensorType type, uint8_t pin, uint8_t sda, uint8_t scl) {
  type_ = type;
  pin_ = pin;
  sdaPin_ = sda;
  sclPin_ = scl;
}
void TempService::setCalibration(float, float, float) {}
void TempService::setSecondSensor(const std::string& id) { secondAddrHex_ = id; }
bool TempService::readNow() {
  if (!w.sensorOk) {
    stats_.status = TempSensorStatus::NotFound;
    return false;
  }
  const uint32_t epoch = kEpochStart + static_cast<uint32_t>(w.nowMs / 1000);
  stats_.status = TempSensorStatus::Ok;
  stats_.hasValidReading = true;
  stats_.currentC = static_cast<float>(temperatureAt(epoch));
  stats_.lastValidEpoch = w.ntp ? epoch : 0;
  stats_.lastValidUptimeSec = uptime::nowSeconds32();
  stats_.hasSecond = !secondAddrHex_.empty() && w.secondOk;
  stats_.secondStatus = w.secondOk ? TempSensorStatus::Ok : TempSensorStatus::NotFound;
  stats_.secondC = stats_.currentC - 10.0f;
  // The reading 2 s after boot only fills the status page and is never sent.
  if (millis() >= 5000) w.measuredAtMs.push_back(w.nowMs);
  return true;
}

WebServerApp::WebServerApp(ConfigStore& c, NetworkManager& n, TempService& t, TelemetryClient& x,
                           DiagLog& d)
    : configStore_(c), network_(n), tempService_(t), telemetry_(x), diag_(d),
      authenticator_("", hal::fillRandomBytes) {}
void WebServerApp::begin() {}
void WebServerApp::loop() {
  if (w.edit) {  // The settings page
    DeviceConfig next = configStore_.config();
    w.edit(next);
    w.edit = nullptr;
    std::string err;
    w.saved = configStore_.commit(next, err);
    if (w.saved) onConfigChanged_();
  }
  if (!w.tryPassword.empty()) {
    network_.testWifi("Thuis", w.tryPassword);
    w.tryPassword.clear();
  }
  if (w.pressTest) {
    w.pressTest = false;
    onRequestTestSend_();
  }
  if (w.pressScan) {
    w.pressScan = false;
    network_.requestScan();
  }
  if (w.pressRestart) {
    w.pressRestart = false;
    onBeforeRestart_();
    hal::restartDevice();
  }
  if (w.pressFind) {
    w.pressFind = false;
    w.findOk = onFindBoard_();
  }
  if (w.history == "?") w.history = historyProvider_();
  w.scanning = network_.wifi().scanBusy();
  const TestSendStatus test = testSendStatusProvider_();
  w.testDone = test.hasResult && !test.pending;
  w.testOk = test.result.ok;
  w.buffered = runtimeInfoProvider_().bufferCount;
  w.dropped = runtimeInfoProvider_().bufferDropped;
  w.failures = telemetry_.status().failureCount;
  w.successes = telemetry_.status().successCount;
  w.lastError = telemetry_.status().lastError;
}

namespace {
uint64_t g_responseReadyMs = 0;
}
bool HttpWorker::isAsync() const { return w.async; }
bool HttpWorker::begin() { return true; }
void HttpWorker::start(std::unique_ptr<HttpRequest> request) {
  request_ = std::move(request);
  startMs_ = millis();
  ++w.requests;
  response_.reset(new HttpResponse());
  response_->tlsUsed = w.https;
  const int status = w.server(*request_);
  response_->statusCode = status;
  response_->retryAfterSec = w.retryAfterSec;
  if (radio.dns != w.dnsAtRequest) w.dnsAtRequest = radio.dns;
  if (w.scanning) ++w.requestsDuringScan;
  response_->ok = status >= 200 && status < 300;
  if (response_->ok) response_->body = w.answer;
  if (status < 0) response_->error = "connection refused";
  g_responseReadyMs = w.nowMs + w.requestMs;
  if (!w.async) w.nowMs = g_responseReadyMs;
}
std::unique_ptr<HttpResponse> HttpWorker::poll() {
  if (!request_ || w.nowMs < g_responseReadyMs) return nullptr;
  request_.reset();
  return std::move(response_);
}
}  // namespace otn

// --- Scenarios ---------------------------------------------------------------------------------

void test_slow_network_does_not_stretch_the_interval() {
  for (bool async : {false, true}) {
    startWorld(async, false, 60);
    w.requestMs = 20 * kSec;
    runUntil(10 * kDay);
    TEST_ASSERT_INT_WITHIN(1, 10 * 1440, static_cast<int>(w.measuredAtMs.size()));
    for (size_t i = 0; i < w.measuredAtMs.size(); ++i) {
      const uint64_t ideal = 15 * kSec + i * kMinute;
      TEST_ASSERT_UINT32_WITHIN(1200, static_cast<uint32_t>(ideal),
                                static_cast<uint32_t>(w.measuredAtMs[i]));
    }
    TEST_ASSERT_INT_WITHIN(1, 10 * 1440, static_cast<int>(w.received.size()));
    TEST_ASSERT_EQUAL_UINT32(0, w.badSignatures);
  }
}

void test_measuring_continues_during_a_hanging_request() {
  startWorld(true, true, 30);
  w.requestMs = 70 * kSec;  // Slower than the interval: the newest measurement always goes first
  runUntil(kHour);
  TEST_ASSERT_INT_WITHIN(1, 120, static_cast<int>(w.measuredAtMs.size()));
  for (const Received& r : w.received) {
    const uint32_t ageSec = kEpochStart + static_cast<uint32_t>(r.atMs / 1000) - r.measuredAt;
    if (!r.buffered) TEST_ASSERT_LESS_OR_EQUAL(30, ageSec);
  }
}

void test_wifi_outage_with_buffer_delivers_everything_once() {
  for (bool async : {false, true}) {
    startWorld(async, true, 900);
    runUntil(2 * kHour);
    w.wifi = false;
    runUntil(10 * kHour);
    w.wifi = true;
    const size_t before = w.received.size();
    runUntil(11 * kHour);
    TEST_ASSERT_FALSE(w.received[before].buffered);  // Newest measurement first
    // The next attempt follows within the longest retry delay
    TEST_ASSERT_LESS_THAN(6 * kMinute, w.received[before].atMs - 10 * kHour);
    assertDeliveredOnce(0, 11 * kHour - kMinute);
    TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
    TEST_ASSERT_EQUAL_UINT32(0, w.badSignatures);
    TEST_ASSERT_EQUAL_UINT32(0, w.fileWrites);  // Buffering does not wear the flash
  }
}

void test_outage_longer_than_the_buffer_keeps_the_newest() {
  startWorld(true, true, 60);
  runUntil(kHour);
  w.wifi = false;
  runUntil(4 * kDay);
  w.wifi = true;
  runUntil(4 * kDay + 2 * kHour);
  const uint64_t kept = defaults::kTelemetryBufferCapacity * kMinute;
  assertDeliveredOnce(4 * kDay - kept + 2 * kMinute, 4 * kDay + 2 * kHour - kMinute);
}

void test_outage_without_buffer_sends_one_fresh_measurement() {
  startWorld(false, false, 900);
  runUntil(2 * kHour);
  w.wifi = false;
  runUntil(10 * kHour);
  w.wifi = true;
  const size_t before = w.received.size();
  while (w.received.size() == before && w.nowMs < 10 * kHour + 6 * kMinute) runUntil(w.nowMs + kSec);
  TEST_ASSERT_EQUAL_UINT32(before + 1, w.received.size());
  const Received& r = w.received.back();
  TEST_ASSERT_EQUAL_UINT32(0, r.measuredAt);  // Payload as in OTN-1.5.2
  // Not the value from the outage: at most one temperature step (a minute) old
  TEST_ASSERT_FLOAT_WITHIN(0.011, temperatureAt(kEpochStart + static_cast<uint32_t>(r.atMs / 1000)),
                           r.temperature);
}

void test_unreachable_server_restarts_rarely_and_keeps_the_buffer() {
  startWorld(true, true, 900);
  runUntil(2 * kHour);
  w.server = [](const HttpRequest&) { return -1; };
  runUntil(26 * kHour);
  TEST_ASSERT_EQUAL_UINT32(1, w.restarts);  // Not again while the server stays unreachable
  TEST_ASSERT_LESS_OR_EQUAL(400, w.requests);
  w.server = storeMeasurement;
  runUntil(28 * kHour);
  assertDeliveredOnce(0, 28 * kHour - kMinute);
  TEST_ASSERT_EQUAL_UINT32(2, w.fileWrites);  // Buffer and history, both once
  TEST_ASSERT_EQUAL_UINT32(0, w.files.count(defaults::kTelemetryBufferPath));
}

void test_server_errors_never_restart_the_device() {
  startWorld(false, true, 300);
  runUntil(kHour);
  for (int status : {500, 503, 429, 401, 404}) {
    w.server = [status](const HttpRequest&) { return status; };
    runUntil(w.nowMs + 2 * kDay, 2 * kSec);
  }
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
}

void test_rejected_measurement_does_not_block_the_backlog() {
  startWorld(true, true, 900);
  runUntil(kHour);
  w.wifi = false;
  runUntil(5 * kHour);
  w.wifi = true;
  uint32_t poison = 0;
  uint32_t refused = 0;
  w.server = [&](const HttpRequest& req) {
    JsonDocument doc;
    deserializeJson(doc, req.payload);
    if (doc["buffered"].as<bool>()) {
      if (poison == 0) poison = doc["measured_at"].as<uint32_t>();
      if (doc["measured_at"].as<uint32_t>() == poison) {
        ++refused;
        return 422;
      }
    }
    return storeMeasurement(req);
  };
  runUntil(6 * kHour);
  TEST_ASSERT_EQUAL_UINT32(1, refused);
  const uint64_t poisonMs = static_cast<uint64_t>(poison - kEpochStart) * 1000ULL;
  assertDeliveredOnce(poisonMs + kMinute, 6 * kHour - kMinute);
}

void test_lost_response_gives_a_recognizable_duplicate() {
  startWorld(true, true, 900);
  runUntil(kHour);
  bool lost = false;
  w.server = [&](const HttpRequest& req) {
    storeMeasurement(req);
    if (lost) return 200;
    lost = true;
    return -11;  // Stored by the server, but the answer never arrived
  };
  runUntil(2 * kHour);
  std::map<uint32_t, int> count;
  for (const Received& r : w.received) ++count[r.measuredAt];
  int duplicates = 0;
  for (const auto& c : count) duplicates += c.second - 1;
  TEST_ASSERT_EQUAL_INT(1, duplicates);  // Same device id + measured_at: the server can skip it
}

void test_sensor_failure_and_recovery() {
  startWorld(false, false, 900);
  runUntil(kHour);
  w.sensorOk = false;
  runUntil(3 * kHour);
  w.sensorOk = true;
  const size_t before = w.received.size();
  runUntil(3 * kHour + 35 * kSec);  // Retry every 30 s
  TEST_ASSERT_EQUAL_UINT32(before + 1, w.received.size());
  runUntil(4 * kHour);
  // Back on the original grid
  TEST_ASSERT_UINT32_WITHIN(1200, 15 * kSec, static_cast<uint32_t>(w.measuredAtMs.back() % (900 * kSec)));
}

void test_time_from_before_ntp_sync_is_corrected() {
  startWorld(true, true, 60);
  w.ntp = false;
  runUntil(20 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(0, w.received.size());  // HMAC requires a valid clock
  w.ntp = true;
  runUntil(kHour);
  std::map<uint32_t, int> count;
  for (const Received& r : w.received) ++count[r.measuredAt];
  TEST_ASSERT_GREATER_OR_EQUAL(58, count.size());
  for (uint64_t ms : w.measuredAtMs) {
    if (ms > kHour - kMinute) continue;
    const uint32_t epoch = kEpochStart + static_cast<uint32_t>(ms / 1000);
    TEST_ASSERT_EQUAL_INT(1, count[epoch - 1] + count[epoch] + count[epoch + 1]);
  }
}

void test_ota_health_rolls_back_or_confirms() {
  startWorld(true, false, 60);
  w.pendingVerify = true;
  boot();
  runUntil(w.nowMs + 2 * kMinute);
  TEST_ASSERT_FALSE(w.pendingVerify);
  TEST_ASSERT_EQUAL_UINT32(0, w.rollbacks);
  w.pendingVerify = true;
  w.wifi = false;
  boot();
  runUntil(w.nowMs + 10 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(1, w.rollbacks);
  TEST_ASSERT_EQUAL_UINT32(1, w.restarts);  // No restart loop
}

void test_interrupted_update_check_is_retried_once() {
  startWorld(false, false, 900);
  std::string& json = w.files[defaults::kConfigFilePath];
  const std::string off = "\"ota_check_enabled\":false";
  TEST_ASSERT_TRUE(json.find(off) != std::string::npos);
  json.replace(json.find(off), off.size(), "\"ota_check_enabled\":true");
  w.getStatus = {-102, 404};
  boot();
  runUntil(5 * kHour);
  TEST_ASSERT_EQUAL_UINT32(2, w.gets);
  // The next automatic check follows six hours after a failed one
  w.getStatus = {-5, -102, 200};
  runUntil(11 * kHour);
  TEST_ASSERT_EQUAL_UINT32(4, w.gets);  // No endless retries
  w.getStatus = {404, 404};
  runUntil(17 * kHour);
  TEST_ASSERT_EQUAL_UINT32(5, w.gets);  // A complete answer is final
}

void test_ninety_days_with_thousands_of_outages() {
  for (bool async : {false, true}) {
    startWorld(async, true, 900);
    uint32_t rnd = 12345;
    uint32_t outages = 0;
    uint64_t t = 0;
    while (t < 90 * kDay) {  // Passes the 49.7 day millis() rollover
      rnd = rnd * 1664525U + 1013904223U;
      const uint32_t kind = (rnd >> 16) % 3;
      w.wifi = kind != 0;
      w.server = kind == 1 ? [](const HttpRequest&) { return 503; }
                           : std::function<int(const HttpRequest&)>(storeMeasurement);
      if (kind != 2) ++outages;
      t += (5 + (rnd >> 20) % 60) * kMinute;
      runUntil(t, 2 * kSec);
    }
    w.wifi = true;
    w.server = storeMeasurement;
    runUntil(t + 3 * kHour);
    TEST_ASSERT_GREATER_THAN(2000, outages);
    TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
    TEST_ASSERT_EQUAL_UINT32(0, w.fileWrites);
    TEST_ASSERT_EQUAL_UINT32(0, w.badSignatures);
    assertDeliveredOnce(0, t + 3 * kHour - kMinute);
  }
}

// --- OTN-1.5.4 ---

void test_hotspot_opens_and_wifi_returns_without_restart() {
  startWorld(false, true, 900);
  runUntil(kHour);
  TEST_ASSERT_FALSE(radio.ap);
  w.wifi = false;
  runUntil(kHour + 30 * kSec);
  TEST_ASSERT_TRUE(radio.ap);
  runUntil(20 * kHour);
  TEST_ASSERT_TRUE(radio.ap);
  w.wifi = true;
  runUntil(20 * kHour + 7 * kMinute);
  TEST_ASSERT_FALSE(radio.ap);
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
  TEST_ASSERT_GREATER_THAN(0, w.received.size());
}

void test_api_and_ntp_outage_never_open_the_hotspot() {
  startWorld(false, true, 900);
  runUntil(kHour);
  w.server = [](const HttpRequest&) { return 503; };
  w.ntp = false;
  runUntil(3 * kDay);
  TEST_ASSERT_FALSE(radio.ap);
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
}

void test_new_wifi_password_is_stored_after_it_works() {
  startWorld(false, false, 900);
  runUntil(10 * kMinute);
  const std::string before = w.files[defaults::kConfigFilePath];
  // Wrong: back to the old settings, nothing written
  w.tryPassword = "verkeerd1";
  runUntil(12 * kMinute);
  TEST_ASSERT_EQUAL_STRING(before.c_str(), w.files[defaults::kConfigFilePath].c_str());
  TEST_ASSERT_EQUAL_STRING("", radio.password.c_str());
  runUntil(20 * kMinute);
  // Right: the router uses the new password from now on
  w.wifiPassword = "nieuw-wachtwoord";
  w.tryPassword = "nieuw-wachtwoord";
  runUntil(22 * kMinute);
  TEST_ASSERT_TRUE(w.files[defaults::kConfigFilePath].find("nieuw-wachtwoord") != std::string::npos);
  boot();
  const size_t received = w.received.size();
  runUntil(60 * kMinute);
  TEST_ASSERT_GREATER_THAN(received, w.received.size());
}

void test_failed_save_changes_nothing() {
  startWorld(false, false, 900);
  runUntil(kHour);
  w.failWrites = true;
  w.edit = [](DeviceConfig& c) { c.apiHost = "elders.example.org"; };
  std::string host;
  w.server = [&](const HttpRequest& req) {
    host = req.host;
    return storeMeasurement(req);
  };
  runUntil(2 * kHour);
  TEST_ASSERT_FALSE(w.saved);
  TEST_ASSERT_EQUAL_STRING("meting.example.org", host.c_str());
}

void test_answer_for_old_api_settings_is_ignored() {
  startWorld(true, true, 900);
  runUntil(kHour);
  w.requestMs = 20 * kSec;
  w.server = [](const HttpRequest& req) {
    return req.host == "nieuw.example.org" ? storeMeasurement(req) : -1;
  };
  const uint32_t requests = w.requests;
  while (w.requests == requests) runUntil(w.nowMs + 500);
  const uint32_t failures = w.failures;
  w.edit = [](DeviceConfig& c) { c.apiHost = "nieuw.example.org"; };
  runUntil(w.nowMs + 22 * kSec);  // The answer of the old server arrives here
  TEST_ASSERT_EQUAL_UINT32(failures, w.failures);
  TEST_ASSERT_EQUAL_STRING("", w.lastError.c_str());
  runUntil(2 * kHour);
  assertDeliveredOnce(0, 2 * kHour - kMinute);  // Also the measurement that was on its way
}

void test_manual_test_does_not_touch_the_counters() {
  startWorld(false, true, 900);
  runUntil(kHour);
  const uint32_t failures = w.failures;
  const uint32_t successes = w.successes;
  w.server = [](const HttpRequest&) { return 500; };
  w.pressTest = true;
  runUntil(w.nowMs + 5 * kSec);
  TEST_ASSERT_TRUE(w.testDone);
  TEST_ASSERT_FALSE(w.testOk);
  TEST_ASSERT_EQUAL_STRING("", w.lastError.c_str());
  w.server = [](const HttpRequest&) { return 200; };
  w.pressTest = true;
  runUntil(w.nowMs + 5 * kSec);
  TEST_ASSERT_TRUE(w.testOk);
  TEST_ASSERT_EQUAL_UINT32(failures, w.failures);
  TEST_ASSERT_EQUAL_UINT32(successes, w.successes);
}

void test_retry_after_is_respected() {
  startWorld(false, true, 60);
  runUntil(kHour);
  w.server = [](const HttpRequest&) { return 429; };
  w.retryAfterSec = 1800;
  runUntil(kHour + 2 * kMinute);
  const uint32_t requests = w.requests;
  runUntil(kHour + 29 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(requests, w.requests);
  w.server = storeMeasurement;
  w.retryAfterSec = 0;
  runUntil(2 * kHour);
  assertDeliveredOnce(0, 2 * kHour - kMinute);
}

void test_scan_and_requests_do_not_overlap() {
  startWorld(true, true, 30);
  w.requestMs = 2 * kSec;
  for (int i = 0; i < 200; ++i) {
    w.pressScan = true;
    runUntil(w.nowMs + 17 * kSec);
  }
  TEST_ASSERT_EQUAL_UINT32(0, w.requestsDuringScan);
  TEST_ASSERT_GREATER_THAN(80, w.received.size());
}

void test_external_dns_is_opt_in() {
  startWorld(false, false, 900);
  runUntil(10 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(0, radio.dns);
  w.edit = [](DeviceConfig& c) { c.dnsExternal = true; };
  runUntil(w.nowMs + 2 * kSec);
  const uint32_t quad9 = parseIpv4("9.9.9.9");
  TEST_ASSERT_EQUAL_UINT32(quad9, radio.dns);
  radio.dns = parseIpv4("192.168.1.1");  // A DHCP renewal brings back the router
  runUntil(w.nowMs + 3 * kSec);
  TEST_ASSERT_EQUAL_UINT32(quad9, radio.dns);
  w.edit = [](DeviceConfig& c) { c.dnsExternal = false; };
  runUntil(w.nowMs + 10 * kSec);
  TEST_ASSERT_EQUAL_UINT32(0, radio.dns);
}

void test_measurements_without_clock_are_counted_after_restart() {
  startWorld(true, true, 60);
  runUntil(10 * kMinute);
  w.ntp = false;
  w.wifi = false;
  boot();  // Power cut during an outage: no clock anymore
  runUntil(w.nowMs + 20 * kMinute);
  TEST_ASSERT_GREATER_THAN(15, w.buffered);
  TelemetryBuffer lost;
  lost.enable(4);
  TelemetrySample unknown;
  unknown.uptimeSec = 5;
  lost.push(unknown);
  lost.push(unknown);
  w.files[defaults::kTelemetryBufferPath] = lost.serialize("node1");
  boot();
  runUntil(w.nowMs + 5 * kSec);
  TEST_ASSERT_EQUAL_UINT32(0, w.buffered);
  TEST_ASSERT_EQUAL_UINT32(2, w.dropped);
}

void setUp() {}
void tearDown() { app.reset(); }

// --- OTN-2.0.0 ---

namespace {

// The answer of /api/history at this moment
void readHistory(JsonDocument& doc) {
  w.history = "?";
  runUntil(w.nowMs + 500);
  TEST_ASSERT_TRUE(deserializeJson(doc, w.history) == DeserializationError::Ok);
}

// Every point must be a temperature the sensor had in that quarter, give or take `slackSec`.
void assertHistoryMatchesSensor(JsonDocument& doc, uint32_t slackSec) {
  JsonArray temps = doc["temp_centi"];
  const uint32_t now = kEpochStart + static_cast<uint32_t>(w.nowMs / 1000);
  uint32_t start = now - doc["current_slot_age_sec"].as<uint32_t>() -
                   static_cast<uint32_t>(temps.size() - 1) * 900UL;
  for (JsonVariant t : temps) {
    if (!t.isNull()) {
      bool found = false;
      for (uint32_t e = start - slackSec; e <= start + 900 + slackSec && !found; e += 30) {
        found = std::fabs(temperatureAt(e) * 100.0 - t.as<double>()) < 1.5;
      }
      TEST_ASSERT_TRUE(found);
    }
    start += 900;
  }
}

size_t countPoints(JsonDocument& doc) {
  size_t n = 0;
  for (JsonVariant t : doc["temp_centi"].as<JsonArray>()) n += t.isNull() ? 0 : 1;
  return n;
}

}  // namespace

void test_history_covers_the_last_day_and_skips_outages() {
  startWorld(false, false, 900);
  JsonDocument doc;
  runUntil(3 * kDay);
  readHistory(doc);
  TEST_ASSERT_EQUAL_UINT32(defaults::kHistoryCapacity, doc["temp_centi"].size());
  // The current quarter may still be waiting for its measurement
  TEST_ASSERT_UINT32_WITHIN(1, defaults::kHistoryCapacity, countPoints(doc));
  assertHistoryMatchesSensor(doc, 1);
  // Without WiFi or server the history simply goes on; without a sensor there is a gap
  w.wifi = false;
  runUntil(3 * kDay + 4 * kHour);
  w.sensorOk = false;
  runUntil(3 * kDay + 8 * kHour);
  w.sensorOk = true;
  runUntil(3 * kDay + 9 * kHour);
  readHistory(doc);
  TEST_ASSERT_UINT32_WITHIN(2, defaults::kHistoryCapacity - 16, countPoints(doc));
  assertHistoryMatchesSensor(doc, 1);
  TEST_ASSERT_EQUAL_UINT32(0, w.fileWrites);
}

void test_history_survives_a_planned_restart() {
  startWorld(false, false, 900);
  runUntil(2 * kDay + 400 * kSec);
  w.pressRestart = true;
  runUntil(w.nowMs + kSec);
  TEST_ASSERT_EQUAL_UINT32(1, w.restarts);
  // Without a clock the history cannot be placed yet; it waits, also through a second restart
  w.ntp = false;
  runUntil(w.nowMs + 40 * kMinute);
  JsonDocument doc;
  readHistory(doc);
  TEST_ASSERT_LESS_THAN(5, countPoints(doc));
  w.pressRestart = true;
  runUntil(w.nowMs + 10 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(1, w.files.count(defaults::kHistoryPath));
  w.ntp = true;
  runUntil(w.nowMs + 30 * kMinute);
  readHistory(doc);
  TEST_ASSERT_GREATER_THAN(defaults::kHistoryCapacity - 8, countPoints(doc));
  assertHistoryMatchesSensor(doc, 460);  // Half a quarter from shifting the grid
  TEST_ASSERT_EQUAL_UINT32(0, w.files.count(defaults::kHistoryPath));
}

void test_other_sensor_type_starts_a_new_history() {
  startWorld(false, false, 900);
  runUntil(kDay);
  w.edit = [](DeviceConfig& c) { c.sensorType = "dht22"; };
  runUntil(w.nowMs + 20 * kSec);
  JsonDocument doc;
  readHistory(doc);
  TEST_ASSERT_EQUAL_STRING("humidity", doc["second"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(1, countPoints(doc));
}

// --- Spare WiFi, health and updates requested by the server -------------------------------------

static const char* const kKnowsAll = "{\"ok\":true,\"accepts\":[\"health\",\"config\"]}";

void test_spare_wifi_keeps_measurements_coming() {
  startWorld(true, false, 300);
  w.edit = [](DeviceConfig& c) {
    c.wifi2Enabled = true;
    c.wifi2Ssid = "Reserve";
    c.healthEnabled = true;
  };
  w.answer = kKnowsAll;
  runUntil(kHour);
  std::string ssid;
  bool spare = false;
  w.server = [&](const HttpRequest& req) {
    JsonDocument doc;
    deserializeJson(doc, req.payload);
    ssid = doc["wifi_ssid"] | "";
    spare = doc["health"]["wifi_spare"] | false;
    return storeMeasurement(req);
  };
  w.wifi = false;
  w.spareWifi = true;
  const size_t before = w.received.size();
  runUntil(3 * kHour);
  TEST_ASSERT_UINT32_WITHIN(2, 24, w.received.size() - before);
  TEST_ASSERT_EQUAL_STRING("Reserve", ssid.c_str());
  TEST_ASSERT_TRUE(spare);
  TEST_ASSERT_FALSE(radio.ap);
  w.wifi = true;
  runUntil(8 * kHour);
  TEST_ASSERT_EQUAL_STRING("Thuis", ssid.c_str());
  TEST_ASSERT_FALSE(spare);
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
  TEST_ASSERT_EQUAL_UINT32(0, w.badSignatures);
}

void test_failing_sensor_is_reported_with_health_only() {
  for (bool health : {false, true}) {
    startWorld(false, true, 900);
    w.edit = [health](DeviceConfig& c) { c.healthEnabled = health; };
    w.answer = kKnowsAll;
    runUntil(kHour);
    uint32_t reports = 0;
    std::string status;
    w.server = [&](const HttpRequest& req) {
      JsonDocument doc;
      deserializeJson(doc, req.payload);
      if (std::string(doc["sensordatavalues"][0]["value_type"] | "") != "interval") return storeMeasurement(req);
      ++reports;
      status = doc["health"]["sensor_status"] | "";
      TEST_ASSERT_TRUE(doc["measured_at"].isNull());
      return 422;  // An unprepared server may refuse it without consequences
    };
    const uint32_t failures = w.failures;
    w.sensorOk = false;
    runUntil(5 * kHour);
    TEST_ASSERT_UINT32_WITHIN(health ? 1 : 0, health ? 16 : 0, reports);
    if (health) TEST_ASSERT_EQUAL_STRING("not_found", status.c_str());
    TEST_ASSERT_EQUAL_UINT32(failures, w.failures);
    w.sensorOk = true;
    const size_t before = w.received.size();
    runUntil(6 * kHour);
    TEST_ASSERT_GREATER_THAN(before + 2, w.received.size());
  }
}

struct UpdateRun {
  std::string status;
  std::string error;
  std::string id;
};
UpdateRun lastUpdate;

void startUpdateWorld(bool async, bool enabled) {
  startWorld(async, false, 900);
  lastUpdate = UpdateRun{};
  w.manifest = kManifestStable;
  w.answer = "{\"ok\":true,\"update\":{\"version\":\"OTN-9.8.7\",\"id\":\"17\"}}";
  w.server = [](const HttpRequest& req) {
    JsonDocument doc;
    deserializeJson(doc, req.payload);
    lastUpdate.status = doc["update"]["status"] | "";
    lastUpdate.error = doc["update"]["error"] | "";
    lastUpdate.id = doc["update"]["id"] | "";
    return storeMeasurement(req);
  };
#if OTN_PORTAL_UPDATES
  w.edit = [enabled](DeviceConfig& c) { c.portalUpdatesEnabled = enabled; };
#else
  (void)enabled;
#endif
}

#if OTN_PORTAL_UPDATES
void test_requested_update_is_installed_once_and_reported() {
  for (bool async : {false, true}) {
    startUpdateWorld(async, true);
    runUntil(3 * kHour);
    TEST_ASSERT_EQUAL_UINT32(1, w.pulls);
    TEST_ASSERT_EQUAL_UINT32(1, w.gets);
    TEST_ASSERT_EQUAL_UINT32(1, w.restarts);
    TEST_ASSERT_EQUAL_STRING("OTN-9.8.7", simVersion);
    TEST_ASSERT_EQUAL_STRING("installed", lastUpdate.status.c_str());
    TEST_ASSERT_EQUAL_STRING("17", lastUpdate.id.c_str());
    TEST_ASSERT_FALSE(w.pendingVerify);
    TEST_ASSERT_EQUAL_UINT32(0, w.badSignatures);
  }
}

void test_update_request_is_ignored_when_off() {
  startUpdateWorld(true, false);
  runUntil(3 * kHour);
  TEST_ASSERT_EQUAL_UINT32(0, w.gets + w.pulls + w.restarts);
  TEST_ASSERT_EQUAL_STRING("", lastUpdate.status.c_str());
  TEST_ASSERT_EQUAL_UINT32(0, w.files.count(defaults::kPortalUpdatePath));
}

void test_update_that_does_not_start_is_not_repeated() {
  startUpdateWorld(true, true);
  w.badFirmware = true;
  runUntil(2 * kDay);
  TEST_ASSERT_EQUAL_UINT32(1, w.pulls);
  TEST_ASSERT_EQUAL_UINT32(1, w.restarts);
  TEST_ASSERT_EQUAL_STRING("rolled_back", lastUpdate.status.c_str());
}

void test_failed_downloads_stop_after_three_attempts() {
  startUpdateWorld(false, true);
  w.pullError = "OTA download onvolledig";
  runUntil(2 * kDay);
  TEST_ASSERT_EQUAL_UINT32(3, w.pulls);
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
  TEST_ASSERT_EQUAL_STRING("failed", lastUpdate.status.c_str());
  TEST_ASSERT_EQUAL_STRING("download_failed", lastUpdate.error.c_str());
}

void test_server_cannot_get_around_the_signature() {
  struct Case {
    const char* manifest;
    const char* error;
  };
  for (const Case& c : {Case{kManifestRevoked, "check_failed"}, Case{kManifestImpostor, "check_failed"},
                        Case{kManifestBeta, "check_failed"}, Case{"{}", "check_failed"}}) {
    startUpdateWorld(true, true);
    w.manifest = c.manifest;
    runUntil(kDay);
    TEST_ASSERT_EQUAL_UINT32(0, w.pulls);
    TEST_ASSERT_EQUAL_UINT32(3, w.gets);
    TEST_ASSERT_EQUAL_STRING(c.error, lastUpdate.error.c_str());
  }
  // A version that the channel does not offer, and an answer over plain HTTP
  startUpdateWorld(true, true);
  w.answer = "{\"update\":{\"version\":\"OTN-9.9.9\",\"url\":\"https://example.test/evil.bin\"}}";
  runUntil(kDay);
  TEST_ASSERT_EQUAL_UINT32(0, w.pulls);
  TEST_ASSERT_EQUAL_STRING("not_in_channel", lastUpdate.error.c_str());
  startUpdateWorld(true, true);
  w.https = false;
  runUntil(kDay);
  TEST_ASSERT_EQUAL_UINT32(0, w.gets + w.pulls);
  TEST_ASSERT_EQUAL_STRING("https_required", lastUpdate.error.c_str());
}

// A server that does not know the field never sees it; one that asked for an update does.
void test_update_report_waits_for_the_server() {
  startUpdateWorld(true, true);
  w.answer = "{\"ok\":true,\"accepts\":[\"health\",\"config\"]}";
  runUntil(3 * kHour);
  TEST_ASSERT_EQUAL_STRING("", lastUpdate.status.c_str());
  w.answer = "{\"ok\":true,\"accepts\":[\"health\",\"config\",\"update\"]}";
  runUntil(4 * kHour);
  TEST_ASSERT_EQUAL_STRING("ready", lastUpdate.status.c_str());
  TEST_ASSERT_EQUAL_UINT32(0, w.gets + w.pulls + w.restarts);
}
#else
void test_update_request_does_nothing_on_this_device() {
  startUpdateWorld(true, true);
  w.answer = "{\"ok\":true,\"accepts\":[\"health\",\"config\",\"update\"],\"update\":{\"version\":\"OTN-9.8.7\",\"id\":\"17\"}}";
  w.files[defaults::kPortalUpdatePath] = "{\"version\":\"OTN-9.8.7\",\"id\":\"17\",\"state\":1,\"attempts\":1}";
  w.pressRestart = true;  // Left behind by 2.0.0
  runUntil(kDay);
  TEST_ASSERT_EQUAL_UINT32(0, w.gets + w.pulls);
  TEST_ASSERT_EQUAL_UINT32(1, w.restarts);
  TEST_ASSERT_EQUAL_STRING("", lastUpdate.status.c_str());
  TEST_ASSERT_EQUAL_UINT32(0, w.files.count(defaults::kPortalUpdatePath));
}
#endif

// Answers every measurement with the same request and remembers the last report.
static std::string lastConfigReport;
static void startConfigWorld(bool enabled, const char* answer) {
  startWorld(false, false, 900);
  lastConfigReport.clear();
  w.answer = std::string("{\"accepts\":[\"config\"],") + (answer + 1);
  w.server = [](const HttpRequest& req) {
    JsonDocument doc;
    deserializeJson(doc, req.payload);
    lastConfigReport.clear();
    if (!doc["config"].isNull()) {
      lastConfigReport = std::string(doc["config"]["status"] | "") + " " + (doc["config"]["id"] | "-") + " " +
                         std::to_string(doc["config"]["interval_s"].as<int>()) + " " + (doc["restart"]["id"] | "-");
    }
    return storeMeasurement(req);
  };
  w.edit = [enabled](DeviceConfig& c) { c.portalConfigEnabled = enabled; };
}

void test_server_settings_are_applied_once() {
  startConfigWorld(true, "{\"config\":{\"id\":\"23\",\"interval_s\":600}}");
  runUntil(2 * kMinute);
  TEST_ASSERT_EQUAL_STRING("applied 23 600 -", lastConfigReport.c_str());  // Reported at once
  const uint32_t writes = w.fileWrites;
  const size_t before = w.received.size();
  runUntil(2 * kMinute + 10 * kHour);
  TEST_ASSERT_INT_WITHIN(1, 60, static_cast<int>(w.received.size() - before));
  TEST_ASSERT_EQUAL_UINT32(writes, w.fileWrites);
  // Changed on the device itself: the repeated request does not undo that, also not after a restart
  w.edit = [](DeviceConfig& c) { c.intervalSec = 1800; };
  runUntil(w.nowMs + kHour);
  w.pressRestart = true;
  runUntil(w.nowMs + 2 * kHour);
  TEST_ASSERT_EQUAL_STRING("applied 23 1800 -", lastConfigReport.c_str());
}

void test_server_settings_and_restart_are_ignored_when_off() {
  startConfigWorld(false, "{\"config\":{\"id\":\"23\",\"interval_s\":600},\"restart\":{\"id\":\"24\"}}");
  runUntil(kDay);
  TEST_ASSERT_EQUAL_STRING("", lastConfigReport.c_str());
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
}

// Health and settings are on by default, but a server has to say first that it knows the fields.
void test_unknown_server_keeps_getting_the_old_payload() {
  static uint32_t extras, empty;
  extras = empty = 0;
  startWorld(false, false, 900);
  w.server = [](const HttpRequest& req) {
    JsonDocument doc;
    deserializeJson(doc, req.payload);
    if (!doc["health"].isNull() || !doc["config"].isNull() || !doc["update"].isNull()) ++extras;
    if (doc["sensordatavalues"][0]["value_type"] == "interval") {
      ++empty;
      return 200;
    }
    return storeMeasurement(req);
  };
  w.answer = "OK - meting verwerkt";
  runUntil(5 * kHour);
  w.sensorOk = false;
  runUntil(8 * kHour);
  w.sensorOk = true;
  runUntil(10 * kHour);
  TEST_ASSERT_EQUAL_UINT32(0, extras + empty);
  TEST_ASSERT_EQUAL_UINT32(0, w.fileWrites);
  // Once known it is remembered, also by a device that restarts with a broken sensor
  w.answer = kKnowsAll;
  runUntil(12 * kHour);
  TEST_ASSERT_GREATER_THAN(5, extras);
  TEST_ASSERT_EQUAL_UINT32(1, w.fileWrites);
  w.sensorOk = false;
  w.pressRestart = true;
  runUntil(14 * kHour);
  TEST_ASSERT_GREATER_THAN(5, empty);
  // Another server starts from scratch
  w.sensorOk = true;
  w.answer = "";
  w.edit = [](DeviceConfig& c) { c.apiPath = "/ander"; };
  runUntil(14 * kHour + kMinute);
  const uint32_t before = extras;
  runUntil(18 * kHour);
  TEST_ASSERT_EQUAL_UINT32(before, extras);
}

void test_server_restart_happens_once() {
  startConfigWorld(true, "{\"config\":{\"id\":\"23\",\"interval_s\":60},\"restart\":{\"id\":\"24\"}}");
  runUntil(4 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);  // Not right after the start
  runUntil(kDay);
  TEST_ASSERT_EQUAL_UINT32(1, w.restarts);
  TEST_ASSERT_EQUAL_STRING("applied 23 60 24", lastConfigReport.c_str());
  // Without a working flash the id cannot be kept, so there is no restart
  startConfigWorld(true, "{\"restart\":{\"id\":\"24\"}}");
  runUntil(kMinute);
  w.failWrites = true;
  runUntil(kDay);
  TEST_ASSERT_EQUAL_UINT32(0, w.restarts);
}

void test_second_sensor_is_sent_and_buffered() {
  startWorld(false, true, 600);
  static uint32_t withSecond;
  withSecond = 0;
  w.server = [](const HttpRequest& req) {
    JsonDocument doc;
    deserializeJson(doc, req.payload);
    const JsonVariant second = doc["sensordatavalues"][1];
    if (second["value_type"] == "temperature_2") {
      ++withSecond;
      TEST_ASSERT_FLOAT_WITHIN(0.02, std::atof(doc["sensordatavalues"][0]["value"] | "0") - 10.0,
                               std::atof(second["value"] | "0"));
    }
    return storeMeasurement(req);
  };
  w.edit = [](DeviceConfig& c) { c.sensor2Id = "28FF1234567890AB"; };
  runUntil(kHour);
  w.wifi = false;
  runUntil(4 * kHour);
  w.wifi = true;
  runUntil(5 * kHour);
  TEST_ASSERT_GREATER_THAN(25, withSecond);
  TEST_ASSERT_EQUAL_UINT32(w.received.size(), withSecond);
  w.secondOk = false;  // The main sensor goes on
  const uint32_t before = withSecond;
  runUntil(7 * kHour);
  TEST_ASSERT_EQUAL_UINT32(before, withSecond);
  TEST_ASSERT_GREATER_THAN(before + 10, w.received.size());
}

void test_led_is_opt_in_and_find_works_without_it() {
  startWorld(false, false, 600);
  runUntil(kHour);
  TEST_ASSERT_EQUAL_UINT32(0, w.ledFlashes);
  w.pressFind = true;
  runUntil(w.nowMs + 2 * kMinute, 50);
  TEST_ASSERT_TRUE(w.findOk);
  TEST_ASSERT_GREATER_THAN(200, w.ledFlashes);
  TEST_ASSERT_FALSE(w.ledLit);
  const uint32_t after = w.ledFlashes;
  runUntil(w.nowMs + 5 * kMinute, 50);
  TEST_ASSERT_EQUAL_UINT32(after, w.ledFlashes);
  w.edit = [](DeviceConfig& c) { c.ledEnabled = true; };
  runUntil(w.nowMs + 5 * kMinute, 20);
  TEST_ASSERT_GREATER_THAN(after + 50, w.ledFlashes);
  // The sensor moves to the pin of the LED: hands off
  w.edit = [](DeviceConfig& c) { c.ledEnabled = false; c.oneWirePin = c.ledPin; };
  runUntil(w.nowMs + kMinute, 50);
  TEST_ASSERT_EQUAL_INT(defaults::kDefaultLedPin, w.releasedPin);
  w.pressFind = true;
  runUntil(w.nowMs + kMinute, 50);
  TEST_ASSERT_FALSE(w.findOk);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_slow_network_does_not_stretch_the_interval);
  RUN_TEST(test_measuring_continues_during_a_hanging_request);
  RUN_TEST(test_wifi_outage_with_buffer_delivers_everything_once);
  RUN_TEST(test_outage_longer_than_the_buffer_keeps_the_newest);
  RUN_TEST(test_outage_without_buffer_sends_one_fresh_measurement);
  RUN_TEST(test_unreachable_server_restarts_rarely_and_keeps_the_buffer);
  RUN_TEST(test_server_errors_never_restart_the_device);
  RUN_TEST(test_rejected_measurement_does_not_block_the_backlog);
  RUN_TEST(test_lost_response_gives_a_recognizable_duplicate);
  RUN_TEST(test_sensor_failure_and_recovery);
  RUN_TEST(test_time_from_before_ntp_sync_is_corrected);
  RUN_TEST(test_ota_health_rolls_back_or_confirms);
  RUN_TEST(test_interrupted_update_check_is_retried_once);
  RUN_TEST(test_ninety_days_with_thousands_of_outages);
  RUN_TEST(test_hotspot_opens_and_wifi_returns_without_restart);
  RUN_TEST(test_api_and_ntp_outage_never_open_the_hotspot);
  RUN_TEST(test_new_wifi_password_is_stored_after_it_works);
  RUN_TEST(test_failed_save_changes_nothing);
  RUN_TEST(test_answer_for_old_api_settings_is_ignored);
  RUN_TEST(test_manual_test_does_not_touch_the_counters);
  RUN_TEST(test_retry_after_is_respected);
  RUN_TEST(test_scan_and_requests_do_not_overlap);
  RUN_TEST(test_external_dns_is_opt_in);
  RUN_TEST(test_measurements_without_clock_are_counted_after_restart);
  RUN_TEST(test_history_covers_the_last_day_and_skips_outages);
  RUN_TEST(test_history_survives_a_planned_restart);
  RUN_TEST(test_other_sensor_type_starts_a_new_history);
  RUN_TEST(test_spare_wifi_keeps_measurements_coming);
  RUN_TEST(test_failing_sensor_is_reported_with_health_only);
#if OTN_PORTAL_UPDATES
  RUN_TEST(test_requested_update_is_installed_once_and_reported);
  RUN_TEST(test_update_request_is_ignored_when_off);
  RUN_TEST(test_update_that_does_not_start_is_not_repeated);
  RUN_TEST(test_failed_downloads_stop_after_three_attempts);
  RUN_TEST(test_server_cannot_get_around_the_signature);
  RUN_TEST(test_update_report_waits_for_the_server);
#else
  RUN_TEST(test_update_request_does_nothing_on_this_device);
#endif
  RUN_TEST(test_server_settings_are_applied_once);
  RUN_TEST(test_server_settings_and_restart_are_ignored_when_off);
  RUN_TEST(test_unknown_server_keeps_getting_the_old_payload);
  RUN_TEST(test_server_restart_happens_once);
  RUN_TEST(test_second_sensor_is_sent_and_buffered);
  RUN_TEST(test_led_is_opt_in_and_find_works_without_it);
  return UNITY_END();
}
