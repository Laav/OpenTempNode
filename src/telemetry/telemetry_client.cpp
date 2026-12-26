#include "telemetry/telemetry_client.h"

#include <Arduino.h>
#include <algorithm>
#include <time.h>

#include "app_version.h"
#include "default_config.h"
#include "security/hmac_helper.h"

namespace otn {

HttpResponse TelemetryClient::sendMeasurement(const DeviceConfig& cfg, const CompatMeasurement& m,
                                              bool allowWhenDisabled,
                                              const std::string& updateAvailableVersion,
                                              bool isTestSend) {
  HttpResponse res;
  if ((!cfg.apiEnabled && !allowWhenDisabled) || cfg.apiHost.empty()) {
    res.statusCode = -200;
    res.error = "API uitgeschakeld of serveradres niet ingesteld";
    return res;
  }

  std::string body;
  if (!buildCompatV1Payload(m, body)) {
    res.statusCode = -201;
    res.error = "JSON payload genereren mislukt";
    return res;
  }

  HttpRequest req;
  req.useHttps = cfg.apiUseHttps;
  req.host = cfg.apiHost;
  req.port = cfg.apiPort;
  req.path = cfg.apiPath;
  req.timeoutSec = cfg.timeoutSec;
  req.payload = body;
  req.contentType = "application/json";
  req.bearerToken = cfg.apiKey;
  req.apiKeyHeader = cfg.apiKey;
  req.sensorHeader = formatCompatSensorHeader(m.deviceId);
  req.macHeader = hal::getMacString();
  if (m.sensorType == "dht22") {
    req.pinHeader = defaults::kCompatXPinDht22;
  } else if (m.sensorType == "bmp280") {
    req.pinHeader = defaults::kCompatXPinBmp280;
  } else {
    req.pinHeader = defaults::kCompatXPin;
  }
  req.fwVersionHeader = kFirmwareVersion;
  req.hwTypeHeader = hal::getHardwareType();
  if (cfg.otaReportHeader && !updateAvailableVersion.empty()) {
    req.updateAvailableHeader = updateAvailableVersion;
  }

  if (cfg.apiUseHmac && !cfg.apiKey.empty()) {
    const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
    if (nowEpoch >= defaults::kMinValidEpoch) {
      req.timestampHeader = std::to_string(nowEpoch);
      const std::string signingInput = req.timestampHeader + "." + req.payload;
      req.signatureHeader = security::hmacSha256Hex(cfg.apiKey, signingInput);
    }
  }

  res = hal::httpPost(req);
  status_.lastHttpStatus = res.statusCode;
  status_.lastTlsUsed = res.tlsUsed;
  status_.lastMflnNegotiated = res.mflnNegotiated;
  status_.lastAttemptOk = res.ok;

  if (res.ok) {
    ++status_.successCount;
    status_.consecutiveFailures = 0;
    status_.lastError.clear();
    status_.lastSuccessUptimeSec = millis() / 1000UL;
    const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
    if (nowEpoch >= defaults::kMinValidEpoch) {
      status_.lastSuccessEpoch = nowEpoch;
    }
  } else {
    if (!isTestSend) {
      ++status_.failureCount;
      if (status_.consecutiveFailures < 255) {
        ++status_.consecutiveFailures;
      }
    }
    status_.lastError = res.error.empty()
                            ? ("HTTP fout " + std::to_string(res.statusCode))
                            : res.error;
  }

  return res;
}

uint32_t TelemetryClient::nextRetryDelayMs() const {
  if (status_.consecutiveFailures == 0) return 0;
  // Exponential backoff: 15s, 30s, 60s, 120s, capped at 5 minutes.
  const uint8_t shift = std::min<uint8_t>(status_.consecutiveFailures - 1, 5);
  const uint32_t delayMs = 15000UL << shift;
  return std::min<uint32_t>(delayMs, 300000UL);
}

}  // namespace otn
