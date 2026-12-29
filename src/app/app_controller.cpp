#include "app/app_controller.h"

#include <Arduino.h>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <time.h>

#include "app/uptime_clock.h"
#include "app_version.h"
#include "default_config.h"
#include "flash_string.h"
#include "hal/hal_interfaces.h"
#include "network/wifi_util.h"
#include "ota/fw_image_check.h"
#include "ota/ota_health.h"
#include "ota/semver.h"
#include "ota_trusted_keys.h"
#include "security/hmac_helper.h"

namespace otn {

namespace {

bool reached(uint32_t deadlineMs) { return static_cast<int32_t>(millis() - deadlineMs) >= 0; }

// Unix time, or 0 as long as the clock has not been synchronized.
uint32_t validEpochOrZero() {
  const uint32_t now = static_cast<uint32_t>(time(nullptr));
  return now >= defaults::kMinValidEpoch ? now : 0;
}

// The server answered but the connection ended before the response was complete: HTTPClient's
// "connection lost" (-5) and the HAL's incomplete body (-102).
bool isInterruptedResponse(int statusCode) { return statusCode == -5 || statusCode == -102; }

std::string effectiveDeviceId(const DeviceConfig& cfg) {
  return cfg.deviceId.empty() ? hal::getChipIdString() : cfg.deviceId;
}

// Everything that decides where and how measurements are delivered
std::string apiFingerprint(const DeviceConfig& cfg) {
  std::string all = effectiveDeviceId(cfg);
  for (const std::string* part :
       {&cfg.apiHost, &cfg.apiPath, &cfg.apiKey, &cfg.hmacSecret, &cfg.authMode}) {
    all += '\n';
    all += *part;
  }
  all += '\n' + std::to_string(cfg.apiPort) + (cfg.apiUseHttps ? "s" : "-") +
         (cfg.apiUseHmac ? "h" : "-");
  std::string hash = security::sha256Hex(all);
  security::wipeString(all);
  return hash;
}

}  // namespace

AppController::AppController()
    : web_(configStore_, network_, tempService_, telemetry_, diag_) {}

void AppController::begin() {
  Serial.begin(115200);
#if defined(OTN_TARGET_ESP32S3)
  // On ESP32-S3 with ARDUINO_USB_CDC_ON_BOOT=1, Serial is native USB and Serial0 is UART0.
  Serial0.begin(115200);
#endif
  delay(100);
  bootMs_ = millis();
  uptime::globalClock().reset(bootMs_);

  hal::initWatchdog();
  otaPendingVerify_ = hal::hasPendingOtaVerify();
  otaRolledBack_ = hal::wasOtaRolledBack();

  const std::string chipId = hal::getChipIdString();
  if (!configStore_.begin(chipId)) {
    diag_.add(LogLevel::Error, OTN_STR("LittleFS mount mislukt; standaardinstellingen actief"));
  } else if (!configStore_.lastLoadWarning().empty()) {
    diag_.add(LogLevel::Warn, "Config gecorrigeerd bij laden: " + configStore_.lastLoadWarning());
  }

  hal::setCrashBreadcrumb("BOOT");
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  const hal::CrashBreadcrumb prevBc = hal::getPreviousCrashBreadcrumb();
  if (prevBc.valid && std::string(prevBc.stage) != "REBOOT:CLEAN") {
    diag_.add(LogLevel::Warn,
              "Vorige stop: #" + std::to_string(prevBc.bootCount) + " bij " + prevBc.stage +
                  " (heap=" + std::to_string(prevBc.freeHeap) + " max=" +
                  std::to_string(prevBc.maxBlock) + ")");
  } else if (prevBc.valid) {
    diag_.add(LogLevel::Info, "Vorige stop: nette herstart (#" + std::to_string(prevBc.bootCount) + ")");
  }
#else
  if (hal::storageExists(defaults::kPrevDiagLogPath)) {
    hal::storageRemove(defaults::kPrevDiagLogPath);
  }
#endif

  diag_.add(LogLevel::Info, std::string("Start ") + kFirmwareVersion + " (" +
                                hal::getHardwareType() + ", reset=" + hal::getResetReason() + ")");
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  diag_.add(LogLevel::Info, "BETA DEBUG actief: uitgebreide logging ingeschakeld");
  {
    const std::string rstInfo = hal::getResetInfo();
    Serial.print("OTN:RESETINFO ");
    Serial.println(rstInfo.c_str());
    // Split long reset info so epc1/epc2/epc3/excvaddr/depc are never truncated in DiagLog.
    for (size_t off = 0, part = 1; off < rstInfo.size() && part <= 3; off += 88, ++part) {
      diag_.add(LogLevel::Info,
                (part == 1 ? "Rst: " : "Rst2: ") + rstInfo.substr(off, 88));
    }
  }
#endif
  if (otaPendingVerify_) {
    diag_.add(LogLevel::Warn, OTN_STR("OTA pending verify actief; wacht op health check"));
  }
#if !defined(OTN_DISABLE_OTA)
  std::string savedUpdate;
  if (hal::storageReadFile(defaults::kPortalUpdatePath, savedUpdate, 512)) {
    portalUpdate_.restore(savedUpdate, kFirmwareVersion, otaPendingVerify_);
    if (portalUpdate_.serialize() != savedUpdate) storePortalUpdate();
  }
#endif
  std::string savedConfig;
  if (hal::storageReadFile(defaults::kPortalConfigPath, savedConfig, 512)) portalConfig_.restore(savedConfig);
  if (otaRolledBack_) {
    diag_.add(LogLevel::Warn, OTN_STR("Laatste update startte niet goed en is teruggedraaid naar deze versie"));
  }

  // Ensure each device has a persistent random WPA2 AP password generated via hardware TRNG.
  ensureApPassword();

  const auto& cfg = configStore_.config();
  tempService_.setCalibration(cfg.tempOffsetC, cfg.humOffsetPct, cfg.presOffsetHpa);
  tempService_.setSecondSensor(cfg.sensor2Id);
  tempService_.begin(parseSensorType(cfg.sensorType), cfg.oneWirePin, cfg.i2cSdaPin, cfg.i2cSclPin);
  network_.setLogger([this](LogLevel level, const std::string& msg) { diag_.add(level, msg); });
  network_.setOnWifiAccepted([this](const std::string& ssid, const std::string& password) {
    onWifiAccepted(ssid, password);
  });
  network_.begin(cfg, chipId);
  activeDeviceId_ = effectiveDeviceId(cfg);
  apiFingerprint_ = apiFingerprint(cfg);
  if (!http_.begin()) {
    diag_.add(LogLevel::Warn, OTN_STR("Geen geheugen voor de verzendtaak; verzenden kan de bediening kort ophouden"));
  }
  applyBufferConfig();
  restoreBuffer();
  if (!history_.begin(defaults::kHistoryCapacity)) {
    diag_.add(LogLevel::Warn, OTN_STR("Geen geheugen voor het temperatuurverloop"));
  }
  history_.setSensorType(tempService_.sensorType());
  historyOnFlash_ = hal::storageExists(defaults::kHistoryPath);

  web_.setOnConfigChanged([this]() { applyRuntimeConfig(); });
  web_.setOnManualRead([this]() {
    const bool ok = readSensor();
    if (!tempService_.lastDiag().empty()) {
      diag_.add(ok ? LogLevel::Info : LogLevel::Warn, "Meting: " + tempService_.lastDiag());
    }
  });
  web_.setOnRequestTestSend([this]() {
    if (pendingTestSend_) return false;
    pendingTestSend_ = true;
    testSendHasResult_ = false;
    return true;
  });
  web_.setTestSendStatusProvider([this]() {
    TestSendStatus st;
    st.pending = pendingTestSend_;
    st.hasResult = testSendHasResult_;
    st.result = lastTestSendResult_;
    return st;
  });
  web_.setOnOtaCheck([this]() { return runUpdateCheck(); });
  web_.setOnOtaInstall([this](const OtaUpdateInfo& info, std::string& err) {
    return installUpdate(info, err);
  });
  web_.setOtaInfoProvider([this]() { return otaInfo_; });
  web_.setOnBeforeRestart([this]() {
    persistBuffer();
    persistHistory();
  });
  web_.setOnFindBoard([this]() { return findBoard(); });
  web_.setHistoryProvider([this]() {
    return history_.toJson(uptime::nowSeconds32(), configStore_.config().intervalSec);
  });
  web_.setRuntimeInfoProvider([this]() {
    RuntimeInfo info;
    info.nextMeasurementSec = schedule_.msUntilDue(millis()) / 1000UL;
    info.missedMeasurements = schedule_.missedCount();
    info.sending = http_.busy();
    info.sendsInBackground = http_.isAsync();
    info.bufferCount = static_cast<uint32_t>(buffer_.size());
    info.bufferCapacity = static_cast<uint32_t>(buffer_.capacity());
    info.bufferDropped = buffer_.droppedCount();
    info.bufferWithoutTime = static_cast<uint32_t>(buffer_.countWithoutTime());
    info.limitState = limits_.state();
    info.otaPendingVerify = otaPendingVerify_;
    info.otaRolledBack = otaRolledBack_;
    return info;
  });
  web_.setHeapWatermarkProvider([this](uint32_t& outMinFree, uint32_t& outMinMaxBlock) {
    sampleHeapWatermarks();
    outMinFree = (minFreeHeap_ == 0xFFFFFFFFUL) ? hal::getFreeHeap() : minFreeHeap_;
    outMinMaxBlock = (minMaxAlloc_ == 0xFFFFFFFFUL) ? hal::getMaxAllocBlock() : minMaxAlloc_;
  });
  web_.begin();
  sampleHeapWatermarks();

  resetLoopStats();
  schedule_.start(millis(), 15000UL, cfg.intervalSec * 1000UL);
  lastLoopStartUs_ = micros();

  // Spread initial update check across devices using chip-id jitter (30s..120s after boot).
  const uint32_t jitterMs = 30000UL + ((std::strtoul(chipId.c_str(), nullptr, 10) % 90UL) * 1000UL);
  nextOtaCheckMs_ = millis() + jitterMs;
  nextOtaCheckEpoch_ = 0;
}

void AppController::ensureApPassword() {
  DeviceConfig& cfg = configStore_.mutableConfig();
  if (isValidApPassword(cfg.apPassword)) return;
  hal::enableEntropySource();
  uint8_t rnd[10] = {};
  hal::fillRandomBytes(rnd, sizeof(rnd));
  // Stays in the active configuration when saving fails: hotspot and USB then still agree.
  cfg.apPassword = security::formatRandomApPassword(rnd);
  std::string err;
  if (!configStore_.save(err)) {
    diag_.add(LogLevel::Warn, OTN_STR("Hotspot-wachtwoord niet opgeslagen; na een herstart geldt een ander: ") + err);
  }
}

// New WiFi settings are only stored once they have proven to work.
void AppController::onWifiAccepted(const std::string& ssid, const std::string& password) {
  const DeviceConfig& active = configStore_.config();
  if (web_.restartPending()) return;  // Possibly a factory reset: write nothing anymore
  if (active.wifiSsid == ssid && active.wifiPassword == password) return;
  std::unique_ptr<DeviceConfig> next(new DeviceConfig(active));
  next->wifiSsid = ssid;
  next->wifiPassword = password;
  std::string err;
  const bool ok = configStore_.commit(*next, err);
  web_.onWifiStored(ok);
  if (!ok) diag_.add(LogLevel::Error, OTN_STR("Nieuwe WiFi-instellingen niet opgeslagen: ") + err);
}

// The radio is scanning or trying other settings: a request would fail or disturb it.
bool AppController::radioReserved() const {
  return network_.wifi().scanBusy() || network_.wifi().test() == WifiTest::Running;
}

void AppController::applyRuntimeConfig() {
  const auto& cfg = configStore_.config();
  tempService_.setCalibration(cfg.tempOffsetC, cfg.humOffsetPct, cfg.presOffsetHpa);
  if (cfg.sensor2Id != tempService_.secondAddressHex()) {
    tempService_.setSecondSensor(cfg.sensor2Id);
    history_.clear();  // The sensors may have changed places
  }
  const SensorType desiredType = parseSensorType(cfg.sensorType);
  if (cfg.oneWirePin != tempService_.pin() ||
      cfg.i2cSdaPin != tempService_.sdaPin() ||
      cfg.i2cSclPin != tempService_.sclPin() ||
      desiredType != tempService_.sensorType()) {
    tempService_.begin(desiredType, cfg.oneWirePin, cfg.i2cSdaPin, cfg.i2cSclPin);
    history_.setSensorType(desiredType);
  }
  network_.applyConfig(cfg);
  const std::string deviceId = effectiveDeviceId(cfg);
  const bool deviceChanged = deviceId != activeDeviceId_;
  if (deviceChanged) {
    // Never deliver older measurements under the new device id.
    activeDeviceId_ = deviceId;
    buffer_.clear();
    txSampleObsolete_ = http_.busy();
  }
  const std::string fingerprint = apiFingerprint(cfg);
  if (fingerprint != apiFingerprint_) {
    apiFingerprint_ = fingerprint;
    telemetry_.onApiSettingsChanged();
    txSettingsObsolete_ = http_.busy();
  }
  limits_.reset();
  applyBufferConfig();
  if (livePending_ && !deviceChanged) keepForLater(live_);
  livePending_ = false;  // Measured again within 5 s with the new settings
  statusPending_ = false;
  statusQueued_ = false;
  portalUpdate_.cancel();
  portalRestartDue_ = false;
  nextLiveMs_ = millis();
  schedule_.start(millis(), 5000UL, cfg.intervalSec * 1000UL);
  // Reset cached update info when channel/URL changes.
  otaInfo_ = OtaUpdateInfo{};
  if (cfg.otaCheckEnabled && !cfg.otaManifestUrl.empty()) {
    nextOtaCheckEpoch_ = 0;
    nextOtaCheckMs_ = millis() + 15000UL;
  }
}

void AppController::resetLoopStats() {
  loopSamples_ = 0;
  minLoopMicros_ = 0xFFFFFFFFUL;
  maxLoopMicros_ = 0;
}

void AppController::sampleHeapWatermarks() {
  const uint32_t fh = hal::getFreeHeap();
  const uint32_t mb = hal::getMaxAllocBlock();
  if (fh < minFreeHeap_) minFreeHeap_ = fh;
  if (mb < minMaxAlloc_) minMaxAlloc_ = mb;
}

OtaUpdateInfo AppController::runUpdateCheck() {
  const auto& cfg = configStore_.config();
  OtaUpdateInfo info;
  info.channel = cfg.otaChannel;

  if (cfg.otaManifestUrl.empty()) {
    info.message = OTN_STR("Geen OTA manifest URL ingesteld");
    otaInfo_ = info;
    return info;
  }
  if (!network_.isConnected()) {
    info.message = OTN_STR("Geen WiFi-verbinding");
    otaInfo_ = info;
    return info;
  }

  const std::string manifestUrl = ota::resolveManifestUrl(cfg.otaManifestUrl, cfg.otaChannel);
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  diag_.add(LogLevel::Info, "OTA check: " + manifestUrl + " (heap=" +
                                std::to_string(hal::getFreeHeap()) + ")");
#endif
  network_.enforceDns();
  hal::resetFreeContStack();
  hal::setCrashBreadcrumb("OTA:CHECK");
  std::unique_ptr<HttpResponse> resPtr(
      new HttpResponse(hal::httpGet(true, manifestUrl, cfg.timeoutSec)));
  if (!resPtr->ok && isInterruptedResponse(resPtr->statusCode)) {
    // The request only reads a file, so one direct retry is safe
    resPtr.reset();
    resPtr.reset(new HttpResponse(hal::httpGet(true, manifestUrl, cfg.timeoutSec)));
  }
  HttpResponse& res = *resPtr;
  sampleHeapWatermarks();
  hal::setCrashBreadcrumb("IDLE");
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  {
    const uint32_t minCont = hal::getFreeContStack();
    if (minCont > 0) {
      diag_.add(LogLevel::Info, "OTA cs=" + std::to_string(minCont));
    }
  }
#endif
  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
  info.lastCheckEpoch = (nowEpoch >= defaults::kMinValidEpoch) ? nowEpoch : 0;

  if (!res.ok) {
    info.message = res.error.empty()
                       ? ("Manifest ophalen mislukt (HTTP " + std::to_string(res.statusCode) + ")")
                       : res.error;
    diag_.add(LogLevel::Warn, std::string("Updatecheck fout: ") + info.message);
    otaInfo_ = info;
    return info;
  }

  std::unique_ptr<ota::SignedManifestV2> manifest(new ota::SignedManifestV2());
  ota::OtaSigStatus sig = ota::OtaSigStatus::InvalidFormat;
  if (ota::parseSignedManifestV2(res.body, *manifest)) {
    resPtr.reset();  // Free the body: signature verification needs heap on ESP8266
    hal::feedWatchdog();
    sig = ota::verifySignedManifestV2(*manifest, cfg.otaChannel, ota::kTrustedOtaKeys,
                                      ota::kTrustedOtaKeyCount);
    hal::feedWatchdog();
  }
  if (sig != ota::OtaSigStatus::Valid) {
    info.message = std::string("Updatemanifest geweigerd: ") + ota::otaSigStatusMessage(sig);
    diag_.add(LogLevel::Warn, info.message);
    otaInfo_ = info;
    return info;
  }

  info.latestVersion = manifest->version;
  info.channel = manifest->channel;
  info.updateAvailable = ota::isNewerVersion(kFirmwareVersion, manifest->version);

  const ota::SignedManifestBuildEntry* build = manifest->findBuild(hal::getHardwareType());
  if (build) {
    info.downloadUrl = build->url;
    info.sha256Hex = build->sha256Hex;
    info.sizeBytes = build->sizeBytes;
  }

  if (!info.updateAvailable) {
    info.message = "Up-to-date";
  } else if (build) {
    info.message = OTN_STR("Nieuwe versie beschikbaar (") + info.latestVersion + ")";
    diag_.add(LogLevel::Info, info.message + OTN_STR(" - wacht op handmatige bevestiging"));
  } else {
    info.message = OTN_STR("Nieuwe versie gevonden (") + info.latestVersion +
                   OTN_STR("); voor dit bordje alleen via USB te installeren");
    diag_.add(LogLevel::Info, info.message);
  }

  info.checkSucceeded = true;
  otaInfo_ = info;
  return info;
}

// `info` comes from a verified manifest. On success the device still has to restart.
bool AppController::installUpdate(const OtaUpdateInfo& info, std::string& outError) {
  diag_.add(LogLevel::Info, OTN_STR("Start pull-OTA naar ") + info.latestVersion);
  hal::resetFreeContStack();
  if (hal::performPullOta(info.downloadUrl, info.sha256Hex, info.sizeBytes,
                          configStore_.config().timeoutSec, outError)) {
    diag_.add(LogLevel::Info, OTN_STR("Pull-OTA voltooid; herstart volgt"));
    return true;
  }
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  if (hal::getFreeContStack() > 0) {
    diag_.add(LogLevel::Warn, "Pull-OTA cs=" + std::to_string(hal::getFreeContStack()));
  }
#endif
  diag_.add(LogLevel::Error, std::string("Pull-OTA mislukt: ") + outError);
  return false;
}

bool AppController::storePortalUpdate() {
  return hal::storageWriteFileAtomic(defaults::kPortalUpdatePath, nullptr, portalUpdate_.serialize());
}

// The server only names a version; the signed manifest of the configured channel must offer it.
void AppController::maybeInstallPortalUpdate() {
#if !defined(OTN_DISABLE_OTA)
  if (!portalUpdate_.due()) return;
  if (http_.busy() || livePending_ || pendingTestSend_ || radioReserved() || otaPendingVerify_ ||
      web_.restartPending() || network_.wifi().sessionActive(millis()) || !network_.isConnected() ||
      !network_.isTimeSynced()) {
    return;
  }
  diag_.add(LogLevel::Info, OTN_STR("Server vraagt om update naar ") + portalUpdate_.version());
  portalUpdate_.begin();
  const char* error = nullptr;
  std::string detail;
  // Counted before the attempt: a crash halfway must not lead to endless attempts
  if (!storePortalUpdate()) {
    error = "storage";
  } else {
    const OtaUpdateInfo info = runUpdateCheck();
    if (!info.checkSucceeded) {
      error = "check_failed";
      detail = info.message;
    } else if (ota::compareSemVer(ota::parseSemVer(info.latestVersion),
                                  ota::parseSemVer(portalUpdate_.version())) != 0) {
      error = "not_in_channel";
      detail = info.latestVersion;
    } else if (!info.installable()) {
      error = "no_build";
    } else if (!installUpdate(info, detail)) {
      error = "download_failed";
    }
  }
  if (error) {
    portalUpdate_.failed(error, detail, uptime::nowSeconds32());
    storePortalUpdate();
    diag_.add(LogLevel::Warn, OTN_STR("Update voor de server niet uitgevoerd: ") + error);
    return;
  }
  portalUpdate_.written();
  storePortalUpdate();
  restartControlled(OTN_STR("Herstart naar ") + portalUpdate_.version(), LogLevel::Info);
#endif
}

void AppController::maybeCheckForUpdate() {
  const auto& cfg = configStore_.config();
  if (!cfg.otaCheckEnabled || cfg.otaManifestUrl.empty()) return;
  if (http_.busy() || radioReserved()) return;  // One TLS session at a time
  if (!network_.isConnected() || !network_.isTimeSynced()) return;

  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
  // The clock was corrected backwards: do not wait for a date that is years away.
  if (nextOtaCheckEpoch_ > nowEpoch + (defaults::kMaxOtaCheckDays + 1UL) * 86400UL) nextOtaCheckEpoch_ = nowEpoch;
  if (nextOtaCheckEpoch_ > 0) {
    if (nowEpoch < nextOtaCheckEpoch_) return;
  } else if (static_cast<int32_t>(millis() - nextOtaCheckMs_) < 0) {
    return;
  }

  const OtaUpdateInfo res = runUpdateCheck();
  if (res.checkSucceeded) {
    // Exact 1..93 day interval via Unix epoch (no 49-day millis() overflow).
    const uint32_t days = cfg.otaCheckDays < defaults::kMinOtaCheckDays
                              ? defaults::kDefaultOtaCheckDays
                              : cfg.otaCheckDays;
    nextOtaCheckEpoch_ = nowEpoch + (days * 86400UL);
  } else {
    // Short retry (6 hours) after a failed update check instead of waiting 1-93 days.
    nextOtaCheckEpoch_ = nowEpoch + 21600UL;
  }
}

__attribute__((noinline)) void AppController::writePreTxSnapshot(const DeviceConfig& cfg,
                                                                 const std::string& deviceId,
                                                                 uint32_t heapBefore) {
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  std::unique_ptr<std::string> snap(new std::string());
  snap->reserve(1024);
  const size_t cnt = diag_.count();
  const size_t start = (cnt > 12) ? (cnt - 12) : 0;
  std::unique_ptr<LogEntry> e(new LogEntry());
  for (size_t i = start; i < cnt; ++i) {
    if (diag_.get(i, *e)) {
      *snap += "[" + std::to_string(e->uptimeSec) + "s] " + e->message + "\n";
    }
  }
  *snap += "-> TX " + std::string(cfg.apiUseHttps ? "HTTPS" : "HTTP") + " " + cfg.apiHost +
           ":" + std::to_string(cfg.apiPort) + " x-sensor=" + formatCompatSensorHeader(deviceId) +
           " heap=" + std::to_string(heapBefore) + " max=" + std::to_string(hal::getMaxAllocBlock()) + "\n";
  *snap += "rst=" + hal::getResetInfo() + "\n";
  hal::storageWriteFileAtomic(defaults::kPrevDiagLogPath, nullptr, *snap);
#else
  (void)cfg;
  (void)deviceId;
  (void)heapBefore;
#endif
}

__attribute__((noinline)) void AppController::logTxDiag(const HttpResponse& res, uint32_t txDurMs,
                                                        uint32_t heapBefore, uint32_t minContFree) {
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  std::string txLine =
      "TX rc=" + std::to_string(res.statusCode) + " " + std::to_string(txDurMs) +
      "ms mfln=" + (res.mflnNegotiated ? "1" : "0") +
      " rx=" + std::to_string(res.rxBuf) +
      " mb=" + std::to_string(res.maxBlockBefore) +
      " stk=" + std::to_string(res.tlsStackMax) +
      " cs=" + std::to_string(minContFree) +
      " h=" + std::to_string(heapBefore) + "->" + std::to_string(hal::getFreeHeap());
  diag_.add(res.ok ? LogLevel::Info : LogLevel::Warn, txLine);
  Serial.println(txLine.c_str());
  if (!res.ok && !res.body.empty()) {
    std::string clean;
    clean.reserve(200);
    for (char ch : res.body) {
      if (clean.size() >= 200) break;
      clean.push_back((ch == '\r' || ch == '\n' || ch == '\t') ? ' ' : ch);
    }
    Serial.print("OTN:TXBODY ");
    Serial.println(clean.c_str());
    for (size_t off = 0, part = 1; off < clean.size() && part <= 3; off += 86, ++part) {
      diag_.add(LogLevel::Warn,
                (part == 1 ? "Body: " : ("Body" + std::to_string(part) + ": ")) +
                    clean.substr(off, 86));
    }
  }
#else
  (void)res;
  (void)txDurMs;
  (void)heapBefore;
  (void)minContFree;
#endif
}

bool AppController::readSensor() {
  led_.measured(millis());
  updateLed();
  const bool ok = tempService_.readNow();
  led_.measured(millis());
  if (!ok) return false;
  history_.add(uptime::nowSeconds32(), tempService_.stats());
  const auto& cfg = configStore_.config();
  if (cfg.limitsEnabled) limits_.update(tempService_.stats().currentC, cfg.limitMinC, cfg.limitMaxC);
  return true;
}

bool AppController::measure(std::string& outError) {
  hal::setCrashBreadcrumb("SENSOR:READ");
  const bool ok = readSensor();
  hal::setCrashBreadcrumb("IDLE");
  if (!ok) {
    outError = std::string("Sensorfout (") + sensorTypeToString(tempService_.sensorType()) + "): " +
               tempStatusToString(tempService_.stats().status);
    diag_.add(LogLevel::Warn, outError);
    if (!tempService_.lastDiag().empty()) {
      diag_.add(LogLevel::Warn, "Diag: " + tempService_.lastDiag());
    }
    return false;
  }
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  if (!tempService_.lastDiag().empty()) {
    diag_.add(LogLevel::Info, "Sensor OK: " + tempService_.lastDiag());
  }
#endif
  return true;
}

void AppController::runScheduledMeasurement() {
  schedule_.advance(millis());
  std::string err;
  if (!measure(err)) {
    schedule_.retryIn(millis(), defaults::kSensorRetryMs);
    // Without this the server only notices that nothing arrives
    const auto& cfg = configStore_.config();
    if (cfg.healthEnabled && cfg.apiEnabled &&
        (!statusQueued_ || static_cast<uint32_t>(millis() - lastStatusMs_) >= cfg.intervalSec * 1000UL)) {
      statusPending_ = statusQueued_ = true;
      lastStatusMs_ = millis();
    }
    return;
  }
  statusPending_ = statusQueued_ = false;
  queueLiveSample();
}

// Between the scheduled measurements: a crossed limit should not have to wait for the next one.
void AppController::checkLimits() {
  const uint32_t now = millis();
  if (!configStore_.config().limitsEnabled ||
      static_cast<uint32_t>(now - lastLimitCheckMs_) < defaults::kLimitCheckMs) {
    return;
  }
  lastLimitCheckMs_ = now;
  // A failing sensor is reported by the scheduled measurement
  if (!readSensor() || !limits_.needsReport()) return;
  if (limitReported_ && static_cast<uint32_t>(now - lastLimitReportMs_) < defaults::kMinLimitReportGapMs) return;
  limitReported_ = true;
  lastLimitReportMs_ = now;
  queueLiveSample();
}

void AppController::queueLiveSample() {
  if (limits_.needsReport()) {
    limits_.markReported();
    const bool ok = limits_.state() == LimitGuard::State::Ok;
    diag_.add(ok ? LogLevel::Info : LogLevel::Warn,
              ok ? OTN_STR("Temperatuur weer binnen de grenzen")
                 : (limits_.state() == LimitGuard::State::Low ? OTN_STR("Temperatuur onder de ondergrens")
                                                              : OTN_STR("Temperatuur boven de bovengrens")));
  }
  if (!configStore_.config().apiEnabled) {
    livePending_ = false;
    resetLoopStats();
    return;
  }
  if (livePending_) keepForLater(live_);
  live_ = makeTelemetrySample(tempService_.stats(), tempService_.sensorType());
  liveTakenMs_ = millis();
  livePending_ = true;
}

void AppController::sendNext() {
  if (http_.busy() || radioReserved()) return;

  if (pendingTestSend_) {
    SendAttemptResult result;
    if (!measure(result.message)) {
      finishTestSend(result);
    } else if (!network_.isConnected()) {
      result.message = OTN_STR("Geen WiFi-verbinding");
      finishTestSend(result);
    } else {
      startRequest(TxKind::Test,
                   makeTelemetrySample(tempService_.stats(), tempService_.sensorType()));
    }
    return;
  }

  if (!network_.isConnected()) {
    if (livePending_ && !wifiMissingLogged_) {
      wifiMissingLogged_ = true;
      diag_.add(LogLevel::Warn, OTN_STR("Geen WiFi-verbinding; verzending uitgesteld"));
    }
    return;
  }
  wifiMissingLogged_ = false;

  if (livePending_) {
    if (!reached(nextLiveMs_)) return;
    // Without measured_at the server dates a measurement on arrival, so an old one is refreshed.
    if (!buffer_.enabled() &&
        static_cast<uint32_t>(millis() - liveTakenMs_) > defaults::kMaxLiveSampleAgeSec * 1000UL) {
      std::string err;
      if (!measure(err)) {
        livePending_ = false;
        schedule_.retryIn(millis(), defaults::kSensorRetryMs);
        return;
      }
      live_ = makeTelemetrySample(tempService_.stats(), tempService_.sensorType());
      liveTakenMs_ = millis();
    }
    livePending_ = false;
    txTakenMs_ = liveTakenMs_;
    startRequest(TxKind::Live, live_);
    return;
  }

  if (statusPending_) {
    statusPending_ = false;
    startRequest(TxKind::Status, TelemetrySample{});
    return;
  }

  // Backlog: only while live delivery works, and with time to spare before the next measurement
  // when a request blocks the main loop (ESP8266).
  const auto& cfg = configStore_.config();
  if (!cfg.apiEnabled || buffer_.size() == 0 || !reached(nextBacklogMs_)) return;
  if (!telemetry_.status().reached || telemetry_.status().consecutiveFailures > 0) return;
  const uint32_t nowEpoch = validEpochOrZero();
  if (nowEpoch == 0) return;
  if (!http_.isAsync()) {
    const uint32_t reserveMs =
        std::min<uint32_t>(cfg.timeoutSec * 1000UL, cfg.intervalSec * 1000UL / 2UL);
    if (schedule_.msUntilDue(millis()) < reserveMs) return;
  }
  buffer_.resolveEpochs(nowEpoch, uptime::nowSeconds32());
  TelemetrySample sample;
  if (buffer_.front(sample, txBufferSeq_)) startRequest(TxKind::Backlog, sample);
}

// Describes the present, so it does not go along with older measurements.
void AppController::addReports(CompatMeasurement& m) const {
  const auto& cfg = configStore_.config();
  if (cfg.healthEnabled) {
    HealthReport& h = m.health;
    h.enabled = true;
    h.freeHeap = hal::getFreeHeap();
    h.minFreeHeap = std::min(minFreeHeap_, h.freeHeap);
    h.maxBlock = hal::getMaxAllocBlock();
    h.minMaxBlock = std::min(minMaxAlloc_, h.maxBlock);
    h.resetReason = hal::getResetReason();
    h.sensorStatus = tempStatusCode(tempService_.stats().status);
    if (!cfg.sensor2Id.empty()) h.sensor2Status = tempStatusCode(tempService_.stats().secondStatus);
    h.sensorErrors = tempService_.stats().errorCount;
    h.wifiDisconnects = network_.wifi().disconnects();
    h.spareWifi = network_.wifi().onSpare();
    h.sendFailures = telemetry_.status().failureCount;
  }
#if !defined(OTN_DISABLE_OTA)
  if (cfg.portalUpdatesEnabled) {
    UpdateReport& u = m.update;
    u.enabled = true;
    u.channel = cfg.otaChannel;
    u.status = ota::portalUpdateStateName(portalUpdate_.state());
    u.version = portalUpdate_.version();
    u.id = portalUpdate_.id();
    u.error = portalUpdate_.error();
    u.detail = portalUpdate_.detail();
  }
#endif
  if (cfg.portalConfigEnabled) {
    ConfigReport& c = m.config;
    c.enabled = true;
    c.intervalSec = cfg.intervalSec;
    c.limitsEnabled = cfg.limitsEnabled;
    c.limitMinC = cfg.limitMinC;
    c.limitMaxC = cfg.limitMaxC;
    c.status = portalConfig_.status();
    c.id = portalConfig_.id();
    c.error = portalConfig_.error();
    c.detail = portalConfig_.detail();
    c.restartId = portalConfig_.restartId();
  }
}

void AppController::startRequest(TxKind kind, const TelemetrySample& sample) {
  const auto& cfg = configStore_.config();
  // Neither counts as a delivery of measurements
  const bool isTest = kind == TxKind::Test || kind == TxKind::Status;
  txKind_ = kind;
  txSample_ = sample;
  txSampleObsolete_ = false;
  txSettingsObsolete_ = false;
  const uint32_t nowEpoch = validEpochOrZero();
  if (nowEpoch > 0) TelemetryBuffer::resolveEpoch(txSample_, nowEpoch, uptime::nowSeconds32());

  // Keep large objects on the heap to spare ESP8266 4KB cont-stack.
  std::unique_ptr<CompatMeasurement> mPtr(new CompatMeasurement());
  CompatMeasurement& m = *mPtr;
  m.deviceId = effectiveDeviceId(cfg);
  m.softwareVersion = kFirmwareVersion;
  m.hasTemperature = kind != TxKind::Status;
  m.sensorType = sensorTypeToString(m.hasTemperature ? txSample_.sensorType : tempService_.sensorType());
  m.temperatureC = txSample_.temperatureCenti / 100.0f;
  m.hasTemperature2 = m.hasTemperature && txSample_.temperature2Centi != TelemetrySample::kNoTemperature;
  m.temperature2C = m.hasTemperature2 ? txSample_.temperature2Centi / 100.0f : 0.0f;
  m.hasHumidity = txSample_.humidityDeci != TelemetrySample::kNoHumidity;
  m.humidityPct = m.hasHumidity ? txSample_.humidityDeci / 10.0f : 0.0f;
  m.hasPressure = txSample_.pressurePa > 0;
  m.pressurePa = static_cast<float>(txSample_.pressurePa);
  m.loopSamples = loopSamples_;
  m.minLoopMicros = (minLoopMicros_ == 0xFFFFFFFFUL) ? 0 : minLoopMicros_;
  m.maxLoopMicros = maxLoopMicros_;
  m.intervalMs = cfg.intervalSec * 1000UL;
  m.rssiDbm = network_.rssi();
  m.localIp = network_.localIpOrEmpty();
  m.wifiSsid = network_.connectedSsid();
  uptime::updateFromMillis(millis());
  m.uptimeSec = uptime::nowSeconds64();
  if (buffer_.enabled() && m.hasTemperature) m.measuredAtEpoch = txSample_.epoch;
  m.buffered = kind == TxKind::Backlog;
  if (!m.buffered) addReports(m);

  std::unique_ptr<HttpRequest> req(new HttpRequest());
  std::unique_ptr<HttpResponse> failure(new HttpResponse());
  const std::string updHeader = otaInfo_.updateAvailable ? otaInfo_.latestVersion : "";
  if (!telemetry_.prepareRequest(cfg, m, isTest, updHeader, *req, *failure)) {
    finishTransfer(*failure);
    return;
  }
  failure.reset();

  txHeapBefore_ = hal::getFreeHeap();
  writePreTxSnapshot(cfg, m.deviceId, txHeapBefore_);
  mPtr.reset();
  hal::resetFreeContStack();
  network_.enforceDns();
  hal::setCrashBreadcrumb("TX:PREP");
  if (!http_.isAsync() && ledActive_ && ledLit_) {  // The loop stands still during the request
    hal::ledWrite(ledPin_, false);
    ledLit_ = false;
  }
  http_.start(std::move(req));
  hal::setCrashBreadcrumb("IDLE");
}

void AppController::pollTransfer() {
  if (!http_.busy()) return;
  std::unique_ptr<HttpResponse> res = http_.poll();
  if (!res) {
    if (static_cast<uint32_t>(millis() - http_.busySinceMs()) >= defaults::kHttpWorkerHangMs) {
      restartControlled(OTN_STR("Verzending reageert niet meer; gecontroleerde herstart"));
    }
    return;
  }
  sampleHeapWatermarks();
  logTxDiag(*res, millis() - http_.busySinceMs(), txHeapBefore_, hal::getFreeContStack());
  if (txSettingsObsolete_) {
    finishObsoleteTransfer(*res);
    return;
  }
  telemetry_.completeRequest(*res, txKind_ == TxKind::Test || txKind_ == TxKind::Status);
#if !defined(OTN_DISABLE_OTA)
  if (configStore_.config().portalUpdatesEnabled && res->ok &&
      (txKind_ == TxKind::Live || txKind_ == TxKind::Status)) {
    portalUpdate_.onAnswer(res->body, res->tlsUsed, kFirmwareVersion, uptime::nowSeconds32());
  }
#endif
  const bool fresh = res->ok && (txKind_ == TxKind::Live || txKind_ == TxKind::Status);
  finishTransfer(*res);
  if (fresh) handlePortalAnswer(*res);
}

bool AppController::storePortalConfig() {
  return hal::storageWriteFileAtomic(defaults::kPortalConfigPath, nullptr, portalConfig_.serialize());
}

// Carries out what the server asks for, within the ranges of the settings page.
void AppController::handlePortalAnswer(const HttpResponse& res) {
  portalRestartDue_ = false;  // The server withdraws a request by leaving it out
  const DeviceConfig& active = configStore_.config();
  if (!active.portalConfigEnabled || web_.restartPending()) return;
  PortalSettings s;
  s.intervalSec = active.intervalSec;
  s.limitsEnabled = active.limitsEnabled;
  s.limitMinC = active.limitMinC;
  s.limitMaxC = active.limitMaxC;
  const std::string previousId = portalConfig_.id();
  const PortalConfig::Action action =
      portalConfig_.onAnswer(res.body, res.tlsUsed, uptime::nowSeconds32(), s);
  if (action == PortalConfig::Action::Restart) {
    portalRestartDue_ = true;
    return;
  }
  if (action != PortalConfig::Action::Apply) {
    if (portalConfig_.id() != previousId) {
      diag_.add(LogLevel::Warn, OTN_STR("Instellingen van de server geweigerd: ") + portalConfig_.error());
    }
    return;
  }
  std::unique_ptr<DeviceConfig> next(new DeviceConfig(active));
  next->intervalSec = s.intervalSec;
  next->limitsEnabled = s.limitsEnabled;
  next->limitMinC = s.limitMinC;
  next->limitMaxC = s.limitMaxC;
  const bool changed = next->intervalSec != active.intervalSec || next->limitsEnabled != active.limitsEnabled ||
                       next->limitMinC != active.limitMinC || next->limitMaxC != active.limitMaxC;
  portalConfig_.applied(uptime::nowSeconds32());
  std::string err;
  // The id first: without it a repeated request could undo a later change on the device itself
  if (!storePortalConfig() || (changed && !configStore_.commit(*next, err))) {
    portalConfig_.failed("storage");
    diag_.add(LogLevel::Error, OTN_STR("Instellingen van de server niet opgeslagen: ") + err);
    return;
  }
  diag_.add(LogLevel::Info, OTN_STR("Instellingen van de server toegepast"));
  if (changed) applyRuntimeConfig();
}

void AppController::maybeRestartForPortal() {
  if (!portalRestartDue_) return;
  if (http_.busy() || livePending_ || pendingTestSend_ || radioReserved() || otaPendingVerify_ ||
      web_.restartPending() || portalUpdate_.due() || network_.wifi().sessionActive(millis())) {
    return;
  }
  portalRestartDue_ = false;
  // Stored first: a restart that cannot be remembered would be repeated
  portalConfig_.restarting();
  if (!storePortalConfig()) {
    diag_.add(LogLevel::Error, OTN_STR("Herstart voor de server niet uitgevoerd: opslaan mislukt"));
    return;
  }
  restartControlled(OTN_STR("Herstart op verzoek van de server"), LogLevel::Info);
}

bool AppController::findBoard() {
  if (!isLedPinFree(configStore_.config())) return false;
  led_.find(millis(), defaults::kFindLedMs);
  return true;
}

void AppController::updateLed() {
  const auto& cfg = configStore_.config();
  const uint32_t now = millis();
  const bool wanted = (cfg.ledEnabled || led_.finding(now)) && isLedPinFree(cfg);
  if (ledActive_ && (!wanted || cfg.ledPin != ledPin_)) {
    hal::ledWrite(ledPin_, false);
    if (ledPin_ != cfg.ledPin || !isLedPinFree(cfg)) hal::ledRelease(ledPin_);  // May belong to the sensor now
    ledActive_ = false;
  }
  if (!wanted) return;
  StatusLed::State state = StatusLed::State::Ok;
  const TempSensorStatus sensor = tempService_.stats().status;
  if (cfg.wifiSsid.empty()) {
    state = StatusLed::State::Setup;
  } else if (sensor != TempSensorStatus::Ok && sensor != TempSensorStatus::Uninitialized) {
    state = StatusLed::State::SensorError;
  } else if (!network_.isConnected()) {
    state = StatusLed::State::NoWifi;
  } else if (cfg.apiEnabled && telemetry_.status().consecutiveFailures > 0) {
    state = StatusLed::State::NoServer;
  }
  const bool lit = led_.lit(now, state);
  if (ledActive_ && lit == ledLit_) return;
  ledPin_ = cfg.ledPin;
  ledActive_ = true;
  ledLit_ = lit;
  hal::ledWrite(ledPin_, lit);
}

// The answer belongs to the previous API settings and says nothing about the current ones.
void AppController::finishObsoleteTransfer(const HttpResponse& res) {
  diag_.add(LogLevel::Info, OTN_STR("Antwoord op oude API-instellingen genegeerd"));
  if (txKind_ == TxKind::Status) return;
  if (txKind_ == TxKind::Test) return;  // Still pending: sendNext() repeats it with the new settings
  if (txKind_ == TxKind::Backlog) {
    if (res.ok) buffer_.pop(txBufferSeq_);
    return;
  }
  if (!res.ok) requeueInFlightSample();
}

void AppController::finishTransfer(HttpResponse& res) {
  SendAttemptResult out;
  out.ok = res.ok;
  out.httpStatus = res.statusCode;
  const std::string http = "(HTTP " + std::to_string(res.statusCode) + ")";
  if (res.ok) {
    out.message = OTN_STR("Verzending geslaagd ") + http;
  } else {
    out.message = res.error.empty() ? ("HTTP fout " + std::to_string(res.statusCode)) : res.error;
  }

  if (txKind_ == TxKind::Test) {
    diag_.add(res.ok ? LogLevel::Info : LogLevel::Error,
              res.ok ? ("Test " + out.message) : ("Test API fout: " + out.message));
    // The server works again: no reason to sit out the waiting time of earlier failures.
    if (res.ok) nextLiveMs_ = millis();
    finishTestSend(out);
    return;
  }

  if (txKind_ == TxKind::Status) {
    diag_.add(res.ok ? LogLevel::Info : LogLevel::Warn,
              (res.ok ? OTN_STR("Sensorfout gemeld aan de server ")
                      : OTN_STR("Sensorfout melden aan de server mislukt ")) + http);
    return;
  }

  const auto& cfg = configStore_.config();
  const auto& st = telemetry_.status();
  if (txKind_ == TxKind::Backlog) {
    nextBacklogMs_ = millis() + defaults::kBacklogSpacingMs;
    // The server will never accept this measurement: drop it so that it cannot block the others.
    const bool rejected =
        res.statusCode == 400 || res.statusCode == 413 || res.statusCode == 422;
    if (res.ok || rejected) buffer_.pop(txBufferSeq_);
    if (rejected) buffer_.countDropped();
    if (res.ok) {
      if (buffer_.size() == 0) diag_.add(LogLevel::Info, OTN_STR("Alle gebufferde metingen zijn verzonden"));
    } else {
      diag_.add(LogLevel::Warn, "Nazenden van buffer mislukt: " + out.message);
      if (st.retryAfterSec > 0) nextLiveMs_ = millis() + st.retryAfterSec * 1000UL;
    }
    return;
  }

  if (res.ok) {
    diag_.add(LogLevel::Info, "API OK " + http);
    nextLiveMs_ = millis();
    resetLoopStats();
    return;
  }

  diag_.add(LogLevel::Error, "API fout: " + out.message);
  const uint32_t jitterSeed = millis() ^ (hal::getFreeHeap() * 2654435761UL);
  const uint32_t retryMs = telemetry_.nextRetryDelayMs(cfg.intervalSec, jitterSeed);
  nextLiveMs_ = millis() + (retryMs > 0 ? retryMs : 30000UL);
  requeueInFlightSample();
  // Not when the server was never reached since boot: a restart cannot fix that.
  if (st.reached && isRestartableFailure(res.statusCode, st.lastErrorKind) &&
      st.consecutiveFailures >= defaults::kMaxConsecutiveFailuresBeforeRestart) {
    restartControlled(OTN_STR("Te veel opeenvolgende verbindingsfouten; gecontroleerde herstart"));
  }
}

void AppController::finishTestSend(const SendAttemptResult& result) {
  lastTestSendResult_ = result;
  testSendHasResult_ = true;
  pendingTestSend_ = false;
}

void AppController::requeueInFlightSample() {
  if (txSampleObsolete_ || !configStore_.config().apiEnabled) return;
  if (livePending_) {
    keepForLater(txSample_);  // A newer measurement took its place in the meantime
    return;
  }
  live_ = txSample_;
  liveTakenMs_ = txTakenMs_;
  livePending_ = true;
}

void AppController::keepForLater(const TelemetrySample& sample) {
  if (!buffer_.enabled()) return;
  if (buffer_.size() == buffer_.capacity() && buffer_.droppedCount() == 0) {
    diag_.add(LogLevel::Warn, OTN_STR("Meetbuffer vol; oudste metingen vervallen"));
  }
  buffer_.push(sample);
}

void AppController::applyBufferConfig() {
  if (!configStore_.config().bufferEnabled) {
    buffer_.disable();
  } else if (!buffer_.enable(defaults::kTelemetryBufferCapacity)) {
    diag_.add(LogLevel::Error, OTN_STR("Onvoldoende geheugen voor de meetbuffer; buffer staat uit"));
  }
}

void AppController::restoreBuffer() {
  if (!hal::storageExists(defaults::kTelemetryBufferPath)) return;
  std::string data;
  if (buffer_.enabled() && hal::storageReadFile(defaults::kTelemetryBufferPath, data) &&
      buffer_.restore(data, activeDeviceId_)) {
    diag_.add(LogLevel::Info, "Meetbuffer hersteld: " + std::to_string(buffer_.size()) + " metingen");
    if (buffer_.droppedCount() > 0) {
      diag_.add(LogLevel::Warn, std::to_string(buffer_.droppedCount()) +
                                    OTN_STR(" metingen zonder kloktijd vervielen bij de herstart"));
    }
  } else if (buffer_.enabled()) {
    diag_.add(LogLevel::Warn, OTN_STR("Opgeslagen meetbuffer was beschadigd of van een ander apparaat-ID; genegeerd"));
  }
  hal::storageRemove(defaults::kTelemetryBufferPath);
}

void AppController::persistBuffer() {
  if (!buffer_.enabled()) return;
  if (http_.busy() && txKind_ == TxKind::Live && !txSampleObsolete_) buffer_.push(txSample_);
  if (livePending_) buffer_.push(live_);
  livePending_ = false;
  const uint32_t nowEpoch = validEpochOrZero();
  if (nowEpoch > 0) buffer_.resolveEpochs(nowEpoch, uptime::nowSeconds32());
  const std::string data = buffer_.serialize(activeDeviceId_);
  if (!data.empty() && !hal::storageWriteFileAtomic(defaults::kTelemetryBufferPath, nullptr, data)) {
    diag_.add(LogLevel::Error, OTN_STR("Meetbuffer opslaan voor de herstart mislukt"));
  }
}

// The snapshot can only be placed in time with a synchronized clock, so this may take a while.
void AppController::restoreHistory() {
  if (!historyOnFlash_) return;
  const uint32_t nowEpoch = validEpochOrZero();
  if (nowEpoch == 0) return;
  historyOnFlash_ = false;
  std::string data;
  if (!hal::storageReadFile(defaults::kHistoryPath, data) ||
      !history_.restore(data, nowEpoch, uptime::nowSeconds32())) {
    diag_.add(LogLevel::Warn, OTN_STR("Opgeslagen temperatuurverloop was niet bruikbaar; genegeerd"));
  }
  hal::storageRemove(defaults::kHistoryPath);
}

void AppController::persistHistory() {
  const uint32_t nowEpoch = validEpochOrZero();
  if (nowEpoch == 0) return;  // Keeps a snapshot that is still waiting for the clock
  restoreHistory();
  const std::string data = history_.serialize(nowEpoch, uptime::nowSeconds32());
  if (!data.empty() && !hal::storageWriteFileAtomic(defaults::kHistoryPath, nullptr, data)) {
    diag_.add(LogLevel::Warn, OTN_STR("Temperatuurverloop opslaan voor de herstart mislukt"));
  }
}

void AppController::restartControlled(const std::string& reason, LogLevel level) {
  diag_.add(level, reason);
  persistBuffer();
  persistHistory();
  hal::restartDevice();
}

void AppController::checkEsp32OtaHealth() {
  if (!otaPendingVerify_) return;
  ota::OtaHealthInput in;
  in.elapsedMs = millis() - bootMs_;
  in.storageOk = hal::storageBegin();
  in.heapOk = hal::getMaxAllocBlock() >= defaults::kOtaHealthMinMaxAlloc;
  in.wifiConfigured = !configStore_.config().wifiSsid.empty();
  in.wifiConnected = network_.isConnected();
  in.adminSeen = web_.adminSeen();

  const ota::OtaHealthDecision decision = ota::evaluateOtaHealth(in);
  if (decision == ota::OtaHealthDecision::Wait) return;
  if (decision == ota::OtaHealthDecision::Reject) {
    diag_.add(LogLevel::Error, OTN_STR("OTA health check mislukt na 5 min; rollback gestart"));
    hal::rejectOtaAndRollback();
    // Still running: there is no valid previous firmware, so stay on this one and stay reachable.
    otaPendingVerify_ = false;
    diag_.add(LogLevel::Error, OTN_STR("Rollback niet mogelijk; huidige firmware blijft actief"));
  }
  if (hal::confirmOtaValid()) {
    otaPendingVerify_ = false;
#if !defined(OTN_DISABLE_OTA)
    if (portalUpdate_.state() == ota::PortalUpdate::State::Installing) {
      portalUpdate_.confirmed();
      storePortalUpdate();
    }
#endif
    diag_.add(LogLevel::Info, OTN_STR("OTA image bevestigd als VALID (rollback geannuleerd)"));
  }
}

void AppController::pollSerialCommands() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (serialCmd_.feedByte(c)) {
      // Reply over USB serial only (never via HTTP API or web DiagLog), even when WiFi is connected.
      const std::string line = formatApInfoSerialLine(
          network_.apSsid(), network_.apPassword(), kFirmwareVersion);
      Serial.println(line.c_str());
    }
  }
#if defined(OTN_TARGET_ESP32S3)
  while (Serial0.available() > 0) {
    const char c = static_cast<char>(Serial0.read());
    if (serialCmdUart0_.feedByte(c)) {
      const std::string line = formatApInfoSerialLine(
          network_.apSsid(), network_.apPassword(), kFirmwareVersion);
      Serial0.println(line.c_str());
    }
  }
#endif
}

void AppController::loop() {
  uptime::updateFromMillis(millis());
  const uint32_t loopNowUs = micros();
  const uint32_t loopDurUs = loopNowUs - lastLoopStartUs_;
  lastLoopStartUs_ = loopNowUs;
  ++loopSamples_;
  if (loopDurUs < minLoopMicros_) minLoopMicros_ = loopDurUs;
  if (loopDurUs > maxLoopMicros_) maxLoopMicros_ = loopDurUs;

  hal::feedWatchdog();
  const uint32_t heapSampleNow = millis();
  if (static_cast<uint32_t>(heapSampleNow - lastHeapSampleMs_) >= 5000UL) {
    lastHeapSampleMs_ = heapSampleNow;
    sampleHeapWatermarks();
  }
  pollSerialCommands();
  network_.setHttpBusy(http_.busy());
  network_.loop();
  web_.loop();

  if (!initialReadDone_ && static_cast<uint32_t>(millis() - bootMs_) >= 2000UL) {
    initialReadDone_ = true;
    readSensor();
  }
  restoreHistory();

  // Sending runs directly from loop() (clean cont-stack), never inside handleClient().
  pollTransfer();
  if (schedule_.due(millis())) runScheduledMeasurement();
  checkLimits();
  sendNext();

  updateLed();
  maybeInstallPortalUpdate();
  maybeRestartForPortal();
  maybeCheckForUpdate();
  checkEsp32OtaHealth();
}

}  // namespace otn
