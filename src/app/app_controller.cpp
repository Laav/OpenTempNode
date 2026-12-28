#include "app/app_controller.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <cstdlib>
#include <memory>
#include <time.h>

#include "app/uptime_clock.h"
#include "app_version.h"
#include "default_config.h"
#include "hal/hal_interfaces.h"
#include "ota/fw_image_check.h"
#include "ota/semver.h"
#include "security/hmac_helper.h"

namespace otn {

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

  const std::string chipId = hal::getChipIdString();
  if (!configStore_.begin(chipId)) {
    diag_.add(LogLevel::Error, "LittleFS mount mislukt; standaardinstellingen actief");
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
    diag_.add(LogLevel::Warn, "OTA pending verify actief; wacht op health check");
  }

  // Ensure each device has a persistent random WPA2 AP password generated via hardware TRNG.
  auto& mutCfg = configStore_.mutableConfig();
  if (mutCfg.apPassword.size() < 8) {
    hal::enableEntropySource();
    uint8_t rnd[10] = {};
    hal::fillRandomBytes(rnd, sizeof(rnd));
    mutCfg.apPassword = security::formatRandomApPassword(rnd);
    std::string saveErr;
    if (!configStore_.save(saveErr)) {
      diag_.add(LogLevel::Warn, "AP-wachtwoord opslaan mislukt: " + saveErr);
    }
  }

  const auto& cfg = configStore_.config();
  tempService_.setCalibration(cfg.tempOffsetC, cfg.humOffsetPct, cfg.presOffsetHpa);
  tempService_.begin(parseSensorType(cfg.sensorType), cfg.oneWirePin, cfg.i2cSdaPin, cfg.i2cSclPin);
  network_.begin(cfg, chipId);

  web_.setOnConfigChanged([this]() { applyRuntimeConfig(); });
  web_.setOnManualRead([this]() {
    const bool ok = tempService_.readNow();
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
  web_.setOtaInfoProvider([this]() { return otaInfo_; });
  web_.setHeapWatermarkProvider([this](uint32_t& outMinFree, uint32_t& outMinMaxBlock) {
    sampleHeapWatermarks();
    outMinFree = (minFreeHeap_ == 0xFFFFFFFFUL) ? hal::getFreeHeap() : minFreeHeap_;
    outMinMaxBlock = (minMaxAlloc_ == 0xFFFFFFFFUL) ? hal::getMaxAllocBlock() : minMaxAlloc_;
  });
  web_.begin();
  sampleHeapWatermarks();

  resetLoopStats();
  lastIntervalStartMs_ = millis();
  nextSendMs_ = millis() + 15000UL;
  lastLoopStartUs_ = micros();

  // Spread initial update check across devices using chip-id jitter (30s..120s after boot).
  const uint32_t jitterMs = 30000UL + ((std::strtoul(chipId.c_str(), nullptr, 10) % 90UL) * 1000UL);
  nextOtaCheckMs_ = millis() + jitterMs;
  nextOtaCheckEpoch_ = 0;
}

void AppController::applyRuntimeConfig() {
  const auto& cfg = configStore_.config();
  tempService_.setCalibration(cfg.tempOffsetC, cfg.humOffsetPct, cfg.presOffsetHpa);
  const SensorType desiredType = parseSensorType(cfg.sensorType);
  if (cfg.oneWirePin != tempService_.pin() ||
      cfg.i2cSdaPin != tempService_.sdaPin() ||
      cfg.i2cSclPin != tempService_.sclPin() ||
      desiredType != tempService_.sensorType()) {
    tempService_.begin(desiredType, cfg.oneWirePin, cfg.i2cSdaPin, cfg.i2cSclPin);
  }
  network_.applyConfig(cfg);
  nextSendMs_ = millis() + 5000UL;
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
  lastIntervalStartMs_ = millis();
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
    info.message = "Geen OTA manifest URL ingesteld";
    otaInfo_ = info;
    return info;
  }
  if (!network_.isConnected()) {
    info.message = "Geen WiFi-verbinding";
    otaInfo_ = info;
    return info;
  }

  const std::string manifestUrl = ota::resolveManifestUrl(cfg.otaManifestUrl, cfg.otaChannel);
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  diag_.add(LogLevel::Info, "OTA check: " + manifestUrl + " (heap=" +
                                std::to_string(hal::getFreeHeap()) + ")");
#endif
  hal::resetFreeContStack();
  hal::setCrashBreadcrumb("OTA:CHECK");
  std::unique_ptr<HttpResponse> resPtr(
      new HttpResponse(hal::httpGet(true, manifestUrl, cfg.timeoutSec)));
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

  JsonDocument manifest;
  if (deserializeJson(manifest, res.body)) {
    info.message = "Ongeldige manifest JSON";
    otaInfo_ = info;
    return info;
  }

  const std::string latest = manifest["version"] | "";
  info.latestVersion = latest;
  info.channel = manifest["channel"] | cfg.otaChannel.c_str();
  info.updateAvailable = ota::isNewerVersion(kFirmwareVersion, latest);

  const std::string hwKey = hal::getHardwareType();
  if (manifest[hwKey].is<JsonObject>()) {
    const std::string url = manifest[hwKey]["url"] | "";
    const std::string sha = manifest[hwKey]["sha256"] | "";
    if (url.rfind("https://", 0) == 0 && ota::isValidSha256Hex(sha)) {
      info.downloadUrl = url;
      info.sha256Hex = sha;
    } else if (info.updateAvailable) {
      info.message = "Nieuwe versie gevonden (" + latest + "), maar manifest mist geldige HTTPS-URL/SHA-256";
      diag_.add(LogLevel::Warn, info.message);
    }
  }

  if (info.updateAvailable && !info.downloadUrl.empty()) {
    info.message = "Nieuwe versie beschikbaar (" + latest + ")";
    diag_.add(LogLevel::Info, info.message + " - wacht op handmatige bevestiging");
  } else if (!info.updateAvailable) {
    info.message = "Up-to-date";
  }

  info.checkSucceeded = true;
  otaInfo_ = info;
  return info;
}

void AppController::maybeCheckForUpdate() {
  const auto& cfg = configStore_.config();
  if (!cfg.otaCheckEnabled || cfg.otaManifestUrl.empty()) return;
  if (!network_.isConnected() || !network_.isTimeSynced()) return;

  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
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

SendAttemptResult AppController::performMeasurementAndMaybeSend(bool forceSend) {
  SendAttemptResult out;
  hal::setCrashBreadcrumb("SENSOR:READ");
  const bool readOk = tempService_.readNow();
  hal::setCrashBreadcrumb("IDLE");
  const auto& ts = tempService_.stats();
  const auto& cfg = configStore_.config();

  if (!readOk) {
    const std::string err = std::string("Sensorfout (") +
                            sensorTypeToString(tempService_.sensorType()) + "): " +
                            tempStatusToString(ts.status);
    diag_.add(LogLevel::Warn, err);
    if (!tempService_.lastDiag().empty()) {
      diag_.add(LogLevel::Warn, "Diag: " + tempService_.lastDiag());
    }
    if (!forceSend) {
      nextSendMs_ = millis() + 30000UL;
    }
    out.message = err;
    return out;
  }
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
  if (!tempService_.lastDiag().empty()) {
    diag_.add(LogLevel::Info, "Sensor OK: " + tempService_.lastDiag());
  }
#endif

  if (!cfg.apiEnabled && !forceSend) {
    nextSendMs_ = advanceScheduleTargetMs(nextSendMs_, millis(), cfg.intervalSec * 1000UL);
    resetLoopStats();
    out.ok = true;
    out.message = "API uitgeschakeld";
    return out;
  }

  if (!network_.isConnected()) {
    diag_.add(LogLevel::Warn, "Geen WiFi-verbinding; verzending uitgesteld");
    if (!forceSend) {
      nextSendMs_ = millis() + 30000UL;
    }
    out.message = "Geen WiFi-verbinding";
    return out;
  }

  if (!ts.hasValidReading) {
    diag_.add(LogLevel::Warn, "Geen geldige meting om te verzenden");
    if (!forceSend) {
      nextSendMs_ = millis() + 30000UL;
    }
    out.message = "Geen geldige meting om te verzenden";
    return out;
  }

  // Keep CompatMeasurement and HttpResponse on the heap to spare ESP8266 4KB cont-stack.
  std::unique_ptr<CompatMeasurement> mPtr(new CompatMeasurement());
  CompatMeasurement& m = *mPtr;
  m.deviceId = cfg.deviceId.empty() ? hal::getChipIdString() : cfg.deviceId;
  m.softwareVersion = kFirmwareVersion;
  m.sensorType = sensorTypeToString(tempService_.sensorType());
  m.temperatureC = ts.currentC;
  m.hasHumidity = ts.hasHumidity;
  m.humidityPct = ts.humidityPct;
  m.hasPressure = ts.hasPressure;
  m.pressurePa = ts.pressurePa;
  m.loopSamples = loopSamples_;
  m.minLoopMicros = (minLoopMicros_ == 0xFFFFFFFFUL) ? 0 : minLoopMicros_;
  m.maxLoopMicros = maxLoopMicros_;
  m.intervalMs = cfg.intervalSec * 1000UL;
  m.rssiDbm = network_.rssi();
  m.localIp = network_.localIpOrEmpty();
  m.wifiSsid = network_.connectedSsid();
  uptime::updateFromMillis(millis());
  m.uptimeSec = uptime::nowSeconds64();

  const std::string updHeader = otaInfo_.updateAvailable ? otaInfo_.latestVersion : "";
  const uint32_t txStartMs = millis();
  const uint32_t heapBefore = hal::getFreeHeap();
  writePreTxSnapshot(cfg, m.deviceId, heapBefore);

  hal::resetFreeContStack();
  hal::setCrashBreadcrumb("TX:PREP");
  std::unique_ptr<HttpResponse> resPtr(
      new HttpResponse(telemetry_.sendMeasurement(cfg, m, forceSend, updHeader, forceSend)));
  const uint32_t minContFree = hal::getFreeContStack();
  sampleHeapWatermarks();
  hal::setCrashBreadcrumb("IDLE");

  HttpResponse& res = *resPtr;
  logTxDiag(res, millis() - txStartMs, heapBefore, minContFree);
  out.ok = res.ok;
  out.httpStatus = res.statusCode;

  if (res.ok) {
    out.message = "Verzending geslaagd (HTTP " + std::to_string(res.statusCode) + ")";
    diag_.add(LogLevel::Info, forceSend ? ("Test " + out.message) : ("API OK (HTTP " + std::to_string(res.statusCode) + ")"));
    if (!forceSend) {
      nextSendMs_ = advanceScheduleTargetMs(nextSendMs_, millis(), cfg.intervalSec * 1000UL);
      resetLoopStats();
    }
  } else {
    out.message = res.error.empty() ? ("HTTP fout " + std::to_string(res.statusCode)) : res.error;
    diag_.add(LogLevel::Error, std::string(forceSend ? "Test API fout: " : "API fout: ") + out.message);
    if (!forceSend) {
      const uint32_t jitterSeed = millis() ^ (hal::getFreeHeap() * 2654435761UL);
      const uint32_t retryMs = telemetry_.nextRetryDelayMs(cfg.intervalSec, jitterSeed);
      nextSendMs_ = millis() + (retryMs > 0 ? retryMs : 30000UL);

      const auto& txSt = telemetry_.status();
      if (!txSt.lastErrorPermanent &&
          txSt.lastErrorKind != ApiErrorKind::TimeNotSynced &&
          txSt.consecutiveFailures >= defaults::kMaxConsecutiveFailuresBeforeRestart) {
        diag_.add(LogLevel::Error, "Te veel opeenvolgende tijdelijke API-fouten; gecontroleerde herstart");
        hal::restartDevice();
      }
    }
  }
  return out;
}

void AppController::checkEsp32OtaHealth() {
  if (!otaPendingVerify_) return;
  const uint32_t elapsedMs = millis() - bootMs_;
  const bool wifiConfigured = !configStore_.config().wifiSsid.empty();
  const bool storageHealthy = hal::storageBegin();
  const bool networkHealthy = !wifiConfigured || network_.isConnected();

  // Confirm VALID once running stably for 60s with storage/webserver active and
  // (when WiFi is configured) connected. Do not roll back due to a loose sensor or API outage.
  if (elapsedMs >= 60000UL && storageHealthy && networkHealthy) {
    if (hal::confirmOtaValid()) {
      otaPendingVerify_ = false;
      diag_.add(LogLevel::Info, "OTA image bevestigd als VALID (rollback geannuleerd)");
    }
  } else if (elapsedMs >= 300000UL && (!storageHealthy || !networkHealthy)) {
    diag_.add(LogLevel::Error, "OTA health check mislukt na 5 min; rollback gestart");
    hal::rejectOtaAndRollback();
  }
}

void AppController::pollSerialCommands() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (serialCmd_.feedByte(c)) {
      // Reply over USB serial only (never via HTTP API or web DiagLog), even when WiFi is connected.
      const std::string line = formatApInfoSerialLine(
          network_.apSsid(), configStore_.config().apPassword, kFirmwareVersion);
      Serial.println(line.c_str());
    }
  }
#if defined(OTN_TARGET_ESP32S3)
  while (Serial0.available() > 0) {
    const char c = static_cast<char>(Serial0.read());
    if (serialCmdUart0_.feedByte(c)) {
      const std::string line = formatApInfoSerialLine(
          network_.apSsid(), configStore_.config().apPassword, kFirmwareVersion);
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
  network_.loop();
  web_.loop();

  if (!initialReadDone_ && static_cast<uint32_t>(millis() - bootMs_) >= 2000UL) {
    initialReadDone_ = true;
    tempService_.readNow();
  }

  if (pendingTestSend_) {
    // Execute test send directly from loop() (clean cont-stack), never inside handleClient().
    lastTestSendResult_ = performMeasurementAndMaybeSend(true);
    testSendHasResult_ = true;
    pendingTestSend_ = false;
  } else if (static_cast<int32_t>(millis() - nextSendMs_) >= 0) {
    performMeasurementAndMaybeSend(false);
  }

  maybeCheckForUpdate();
  checkEsp32OtaHealth();
}

}  // namespace otn
