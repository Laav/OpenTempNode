#include "app/app_controller.h"

#include <Arduino.h>

#include "app_version.h"
#include "default_config.h"
#include "hal/hal_interfaces.h"

namespace otn {

AppController::AppController()
    : web_(configStore_, network_, tempService_, telemetry_, diag_) {}

void AppController::begin() {
  Serial.begin(115200);
  delay(100);
  bootMs_ = millis();

  hal::initWatchdog();
  otaPendingVerify_ = hal::hasPendingOtaVerify();

  const std::string chipId = hal::getChipIdString();
  if (!configStore_.begin(chipId)) {
    diag_.add(LogLevel::Error, "LittleFS mount mislukt; standaardinstellingen actief");
  }

  diag_.add(LogLevel::Info, std::string("Start ") + kFirmwareVersion + " (" +
                                hal::getHardwareType() + ", reset=" + hal::getResetReason() + ")");
  if (otaPendingVerify_) {
    diag_.add(LogLevel::Warn, "OTA pending verify actief; wacht op health check");
  }

  tempService_.begin(parseSensorType(configStore_.config().sensorType),
                     configStore_.config().oneWirePin);
  network_.begin(configStore_.config(), chipId);

  web_.setOnConfigChanged([this]() { applyRuntimeConfig(); });
  web_.setOnManualRead([this]() { tempService_.readNow(); });
  web_.setOnTestSend([this]() { performMeasurementAndMaybeSend(true); });
  web_.begin();

  resetLoopStats();
  lastIntervalStartMs_ = millis();
  nextSendMs_ = millis() + 15000UL;  // First cycle shortly after boot
  lastLoopStartUs_ = micros();
}

void AppController::applyRuntimeConfig() {
  const auto& cfg = configStore_.config();
  const SensorType desiredType = parseSensorType(cfg.sensorType);
  if (cfg.oneWirePin != tempService_.pin() || desiredType != tempService_.sensorType()) {
    tempService_.begin(desiredType, cfg.oneWirePin);
  }
  network_.applyConfig(cfg);
  nextSendMs_ = millis() + 5000UL;
}

void AppController::resetLoopStats() {
  loopSamples_ = 0;
  minLoopMicros_ = 0xFFFFFFFFUL;
  maxLoopMicros_ = 0;
  lastIntervalStartMs_ = millis();
}

void AppController::performMeasurementAndMaybeSend(bool forceSend) {
  const bool readOk = tempService_.readNow();
  const auto& ts = tempService_.stats();
  const auto& cfg = configStore_.config();

  if (!readOk) {
    diag_.add(LogLevel::Warn, std::string("Sensorfout (") +
                                  sensorTypeToString(tempService_.sensorType()) + "): " +
                                  tempStatusToString(ts.status));
    if (!forceSend) {
      nextSendMs_ = millis() + 30000UL;
      return;
    }
  }

  if (!cfg.apiEnabled && !forceSend) {
    nextSendMs_ = millis() + (cfg.intervalSec * 1000UL);
    resetLoopStats();
    return;
  }

  if (!network_.isConnected()) {
    diag_.add(LogLevel::Warn, "Geen WiFi-verbinding; verzending uitgesteld");
    nextSendMs_ = millis() + 30000UL;
    return;
  }

  if (!ts.hasValidReading) {
    diag_.add(LogLevel::Warn, "Geen geldige meting om te verzenden");
    nextSendMs_ = millis() + 30000UL;
    return;
  }

  CompatMeasurement m;
  m.deviceId = cfg.deviceId.empty() ? hal::getChipIdString() : cfg.deviceId;
  m.softwareVersion = kFirmwareVersion;
  m.sensorType = sensorTypeToString(tempService_.sensorType());
  m.temperatureC = ts.currentC;
  m.hasHumidity = ts.hasHumidity;
  m.humidityPct = ts.humidityPct;
  m.loopSamples = loopSamples_;
  m.minLoopMicros = (minLoopMicros_ == 0xFFFFFFFFUL) ? 0 : minLoopMicros_;
  m.maxLoopMicros = maxLoopMicros_;
  m.intervalMs = cfg.intervalSec * 1000UL;
  m.rssiDbm = network_.rssi();

  HttpResponse res = telemetry_.sendMeasurement(cfg, m, forceSend);
  if (res.ok) {
    diag_.add(LogLevel::Info, "API OK (HTTP " + std::to_string(res.statusCode) + ")");
    nextSendMs_ = millis() + (cfg.intervalSec * 1000UL);
    resetLoopStats();
  } else {
    diag_.add(LogLevel::Error, std::string("API fout: ") +
                                   (res.error.empty() ? std::to_string(res.statusCode) : res.error));
    const uint32_t retryMs = telemetry_.nextRetryDelayMs();
    nextSendMs_ = millis() + (retryMs > 0 ? retryMs : 30000UL);

    if (telemetry_.status().consecutiveFailures >= defaults::kMaxConsecutiveFailuresBeforeRestart) {
      diag_.add(LogLevel::Error, "Te veel opeenvolgende API-fouten; gecontroleerde herstart");
      hal::restartDevice();
    }
  }
}

void AppController::checkEsp32OtaHealth() {
  if (!otaPendingVerify_) return;
  const uint32_t elapsedMs = millis() - bootMs_;
  const bool sensorHealthy = tempService_.stats().hasValidReading;
  const bool networkHealthy = network_.isConnected();
  const bool apiHealthy = !configStore_.config().apiEnabled || telemetry_.status().successCount > 0;

  if (elapsedMs >= 60000UL && sensorHealthy && networkHealthy && apiHealthy) {
    if (hal::confirmOtaValid()) {
      otaPendingVerify_ = false;
      diag_.add(LogLevel::Info, "OTA image bevestigd als VALID (rollback geannuleerd)");
    }
  } else if (elapsedMs >= 300000UL) {
    // 5 minutes without passing health checks -> automatic rollback to previous slot.
    diag_.add(LogLevel::Error, "OTA health check mislukt na 5 min; rollback gestart");
    hal::rejectOtaAndRollback();
  }
}

void AppController::loop() {
  const uint32_t loopNowUs = micros();
  const uint32_t loopDurUs = loopNowUs - lastLoopStartUs_;
  lastLoopStartUs_ = loopNowUs;
  ++loopSamples_;
  if (loopDurUs < minLoopMicros_) minLoopMicros_ = loopDurUs;
  if (loopDurUs > maxLoopMicros_) maxLoopMicros_ = loopDurUs;

  hal::feedWatchdog();
  network_.loop();
  web_.loop();

  if (!initialReadDone_ && millis() >= 2000UL) {
    initialReadDone_ = true;
    tempService_.readNow();
  }

  if (static_cast<int32_t>(millis() - nextSendMs_) >= 0) {
    performMeasurementAndMaybeSend(false);
  }

  checkEsp32OtaHealth();
}

}  // namespace otn
