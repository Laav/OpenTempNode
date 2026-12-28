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
#include "app/app_controller.cpp"
#include "config/config_schema.cpp"
#include "config/config_store.cpp"
#include "diagnostics/diag_log.cpp"
#undef time

// Platform primitives keep their native implementation.
#define OTN_NATIVE_TEST 1
#include "ota/ota_signature.cpp"
#include "ota/fw_image_check.cpp"
#include "ota/semver.cpp"
#include "security/base64.cpp"
#include "security/ecdsa_p256.cpp"
#include "security/hmac_helper.cpp"
#include "sensors/temp_filter.cpp"
#include "app/serial_cmd.cpp"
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
};
World w;

double temperatureAt(uint32_t epoch) { return (epoch / 60 % 3000) / 100.0; }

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
  ++w.fileWrites;
  w.files[path] = content;
  return content.size() <= 8192;
}
bool storageRemove(const char* path) { return w.files.erase(path) > 0; }
HttpResponse httpGet(bool, const std::string&, uint16_t) {
  HttpResponse res;
  res.statusCode = w.getStatus.empty() ? 404 : w.getStatus.front();
  if (!w.getStatus.empty()) w.getStatus.pop_front();
  ++w.gets;
  return res;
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

void NetworkManager::begin(const DeviceConfig&, const std::string&) {}
void NetworkManager::loop() {}
void NetworkManager::applyConfig(const DeviceConfig&) {}
bool NetworkManager::isConnected() const { return w.wifi; }
bool NetworkManager::isTimeSynced() const { return w.ntp; }
int32_t NetworkManager::rssi() const { return -60; }
std::string NetworkManager::localIpOrEmpty() const { return "192.168.1.2"; }
std::string NetworkManager::connectedSsid() const { return "Thuis"; }

void TempService::begin(SensorType type, uint8_t pin, uint8_t sda, uint8_t scl) {
  type_ = type;
  pin_ = pin;
  sdaPin_ = sda;
  sclPin_ = scl;
}
void TempService::setCalibration(float, float, float) {}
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
  if (pendingConfigApply_) {
    pendingConfigApply_ = false;
    onConfigChanged_();
  }
}

namespace {
uint64_t g_responseReadyMs = 0;
}
bool HttpWorker::isAsync() { return w.async; }
void HttpWorker::start(std::unique_ptr<HttpRequest> request) {
  request_ = std::move(request);
  startMs_ = millis();
  ++w.requests;
  response_.reset(new HttpResponse());
  response_->tlsUsed = true;
  const int status = w.server(*request_);
  response_->statusCode = status;
  response_->ok = status >= 200 && status < 300;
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
    TEST_ASSERT_LESS_THAN(2000, w.received[before].atMs - 10 * kHour);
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
  runUntil(10 * kHour + 5 * kSec);
  TEST_ASSERT_EQUAL_UINT32(before + 1, w.received.size());
  TEST_ASSERT_EQUAL_UINT32(0, w.received.back().measuredAt);  // Payload as in OTN-1.5.2
  TEST_ASSERT_FLOAT_WITHIN(
      0.011, temperatureAt(kEpochStart + static_cast<uint32_t>(10 * kHour / 1000)),
      w.received.back().temperature);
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
  TEST_ASSERT_EQUAL_UINT32(1, w.fileWrites);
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

void setUp() {}
void tearDown() { app.reset(); }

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
  return UNITY_END();
}
