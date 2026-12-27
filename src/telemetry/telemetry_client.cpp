#include "telemetry/telemetry_client.h"

#include <Arduino.h>
#include <algorithm>
#include <memory>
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

  // Keep HttpRequest (~336B of std::string members) on the heap to spare ESP8266 cont-stack.
  std::unique_ptr<HttpRequest> reqPtr(new HttpRequest());
  HttpRequest& req = *reqPtr;
  if (!buildCompatV1Payload(m, req.payload)) {
    res.statusCode = -201;
    res.error = "JSON payload genereren mislukt";
    return res;
  }

  req.useHttps = cfg.apiUseHttps;
  req.host = cfg.apiHost;
  req.port = cfg.apiPort;
  req.path = cfg.apiPath;
  req.timeoutSec = cfg.timeoutSec;
  req.contentType = "application/json";
  req.sensorHeader = formatCompatSensorHeader(m.deviceId);
  const std::string normalizedChipId = normalizeDeviceId(m.deviceId);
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

  const bool hmacOnly = (cfg.authMode == "hmac_only");

  if (hmacOnly) {
    // Never transmit secrets in plaintext headers when auth_mode == "hmac_only".
    // Dedicated hmac_secret is strictly required so backend never needs plaintext api_key.
    if (cfg.hmacSecret.empty()) {
      res.statusCode = -202;
      res.error = "HMAC-only modus vereist een apart HMAC-secret";
      return res;
    }
    const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
    if (nowEpoch < defaults::kMinValidEpoch) {
      res.statusCode = -203;
      res.error = "NTP tijd nog niet gesynchroniseerd (vereist voor HMAC-only)";
      return res;
    }
    req.timestampHeader = std::to_string(nowEpoch);
    const std::string signingInput =
        security::buildHmacSigningInputForMode("hmac_only", req.timestampHeader, normalizedChipId, req.payload);
    req.signatureHeader = security::hmacSha256Hex(cfg.hmacSecret, signingInput);
  } else {
    req.bearerToken = cfg.apiKey;
    req.apiKeyHeader = cfg.apiKey;
    const std::string& hmacKey = !cfg.hmacSecret.empty() ? cfg.hmacSecret : cfg.apiKey;
    if (cfg.apiUseHmac && !hmacKey.empty()) {
      const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
      if (nowEpoch >= defaults::kMinValidEpoch) {
        req.timestampHeader = std::to_string(nowEpoch);
        const std::string signingInput =
            security::buildHmacSigningInputForMode("bearer", req.timestampHeader, m.deviceId, req.payload);
        req.signatureHeader = security::hmacSha256Hex(hmacKey, signingInput);
      }
    }
  }

  res = hal::httpPost(req);
  const ApiClassification cls = classifyApiResponse(res.statusCode, res.tlsUsed, res.error);
  res.ok = cls.ok;
  status_.lastHttpStatus = res.statusCode;
  status_.lastTlsUsed = res.tlsUsed;
  status_.lastMflnNegotiated = res.mflnNegotiated;
  status_.lastAttemptOk = cls.ok;
  status_.lastErrorKind = cls.kind;
  status_.lastErrorPermanent = cls.permanent;
  if (cls.reachability != ApiReachability::Unknown) {
    status_.apiReachability = cls.reachability;
  }

  if (res.tlsUsed && res.statusCode != -200 && res.statusCode != -201 &&
      res.statusCode != -202 && res.statusCode != -203) {
    status_.tlsEverChecked = true;
    if (cls.kind == ApiErrorKind::Tls) {
      status_.lastTlsOk = false;
      status_.lastTlsError = res.error.empty() ? cls.message : res.error;
    } else if (res.statusCode > 0) {
      status_.lastTlsOk = true;
      status_.lastTlsError.clear();
    }
  }

  const uint32_t nowUptime = millis() / 1000UL;
  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));

  if (cls.ok) {
    ++status_.successCount;
    status_.consecutiveFailures = 0;
    status_.lastError.clear();
    status_.lastSuccessUptimeSec = nowUptime;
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
    status_.lastFailureUptimeSec = nowUptime;
    if (nowEpoch >= defaults::kMinValidEpoch) {
      status_.lastFailureEpoch = nowEpoch;
    }
    status_.lastError = res.error.empty()
                            ? std::string(cls.message)
                            : (std::string(cls.message) + " (" + res.error + ")");
    res.error = status_.lastError;
  }

  return res;
}

uint32_t TelemetryClient::nextRetryDelayMs(uint32_t intervalSec, uint32_t jitterSeed) const {
  if (status_.consecutiveFailures == 0) return 0;
  return computeRetryDelayMs(status_.lastErrorKind, status_.consecutiveFailures,
                             intervalSec, jitterSeed);
}

}  // namespace otn
