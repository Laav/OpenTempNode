#include "telemetry/telemetry_client.h"

#if !defined(OTN_NATIVE_TEST)
#include <Arduino.h>
#include <algorithm>
#include <memory>
#include <time.h>

#include "app/uptime_clock.h"
#include "app_version.h"
#include "default_config.h"
#include "security/hmac_helper.h"
#endif

namespace otn {

TelemetryAuthDecision evaluateTelemetryAuthPolicy(const DeviceConfig& cfg, bool hasValidTime) {
  TelemetryAuthDecision d;
  d.hmacOnly = (cfg.authMode == "hmac_only");

  if (d.hmacOnly) {
    // Never transmit secrets in plaintext headers when auth_mode == "hmac_only".
    // Dedicated hmac_secret is strictly required so backend never needs plaintext api_key.
    if (cfg.hmacSecret.empty()) {
      d.errorCode = -202;
      d.errorMessage = "HMAC-only modus vereist een apart HMAC-secret";
      return d;
    }
    if (!hasValidTime) {
      d.errorCode = -203;
      d.errorMessage = "NTP tijd nog niet gesynchroniseerd (vereist voor HMAC-only)";
      return d;
    }
    d.allowed = true;
    d.sendBearer = false;
    d.sendHmac = true;
    d.hmacKey = cfg.hmacSecret;
    return d;
  }

  // Bearer / X-API-Key mode.
  if (cfg.apiUseHmac) {
    // Fail-closed: when HMAC signing is explicitly enabled in bearer mode,
    // never silently downgrade to an unsigned request.
    const std::string& hmacKey = !cfg.hmacSecret.empty() ? cfg.hmacSecret : cfg.apiKey;
    if (hmacKey.empty()) {
      d.errorCode = -204;
      d.errorMessage = "HMAC ingeschakeld maar geen API-key of HMAC-secret ingesteld";
      return d;
    }
    if (!hasValidTime) {
      d.errorCode = -203;
      d.errorMessage = "NTP tijd nog niet gesynchroniseerd (vereist voor HMAC)";
      return d;
    }
    d.allowed = true;
    d.sendBearer = true;
    d.sendHmac = true;
    d.hmacKey = hmacKey;
    return d;
  }

  d.allowed = true;
  d.sendBearer = true;
  d.sendHmac = false;
  return d;
}

#if !defined(OTN_NATIVE_TEST)

void TelemetryClient::recordLocalFailure(int statusCode, const std::string& message, bool isTestSend) {
  const ApiClassification cls = classifyApiResponse(statusCode, false, message);
  status_.lastAttemptOk = false;
  status_.lastHttpStatus = statusCode;
  status_.lastTlsUsed = false;
  status_.lastMflnNegotiated = false;
  status_.lastErrorKind = cls.kind;
  status_.lastErrorPermanent = cls.permanent;
  if (!isTestSend) {
    ++status_.failureCount;
    if (status_.consecutiveFailures < 255) {
      ++status_.consecutiveFailures;
    }
  }
  status_.lastFailureUptimeSec = uptime::nowSeconds32();
  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
  if (nowEpoch >= defaults::kMinValidEpoch) {
    status_.lastFailureEpoch = nowEpoch;
  }
  status_.lastError = message.empty() ? std::string(cls.message) : message;
}

HttpResponse TelemetryClient::sendMeasurement(const DeviceConfig& cfg, const CompatMeasurement& m,
                                              bool allowWhenDisabled,
                                              const std::string& updateAvailableVersion,
                                              bool isTestSend) {
  HttpResponse res;
  if ((!cfg.apiEnabled && !allowWhenDisabled) || cfg.apiHost.empty()) {
    res.statusCode = -200;
    res.error = "API uitgeschakeld of serveradres niet ingesteld";
    recordLocalFailure(res.statusCode, res.error, isTestSend);
    return res;
  }

  const uint32_t nowEpochCheck = static_cast<uint32_t>(time(nullptr));
  const bool hasValidTime = (nowEpochCheck >= defaults::kMinValidEpoch);
  const TelemetryAuthDecision auth = evaluateTelemetryAuthPolicy(cfg, hasValidTime);
  if (!auth.allowed) {
    res.statusCode = auth.errorCode;
    res.error = auth.errorMessage;
    recordLocalFailure(res.statusCode, res.error, isTestSend);
    return res;
  }

  // Keep HttpRequest (~336B of std::string members) on the heap to spare ESP8266 cont-stack.
  std::unique_ptr<HttpRequest> reqPtr(new HttpRequest());
  HttpRequest& req = *reqPtr;
  if (!buildCompatV1Payload(m, req.payload)) {
    res.statusCode = -201;
    res.error = "JSON payload genereren mislukt";
    recordLocalFailure(res.statusCode, res.error, isTestSend);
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

  if (auth.sendBearer) {
    req.bearerToken = cfg.apiKey;
    req.apiKeyHeader = cfg.apiKey;
  }
  if (auth.sendHmac) {
    req.timestampHeader = std::to_string(nowEpochCheck);
    const std::string signingInput = security::buildHmacSigningInputForMode(
        auth.hmacOnly ? "hmac_only" : "bearer", req.timestampHeader, normalizedChipId, req.payload);
    req.signatureHeader = security::hmacSha256Hex(auth.hmacKey, signingInput);
  }
  // Overwrite transient key copy before exiting scope (defense-in-depth).
  if (!auth.hmacKey.empty()) {
    volatile char* kp = const_cast<volatile char*>(auth.hmacKey.data());
    for (size_t i = 0; i < auth.hmacKey.size(); ++i) kp[i] = '\0';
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
      res.statusCode != -202 && res.statusCode != -203 && res.statusCode != -204) {
    status_.tlsEverChecked = true;
    if (cls.kind == ApiErrorKind::Tls) {
      status_.lastTlsOk = false;
      status_.lastTlsError = res.error.empty() ? cls.message : res.error;
    } else if (res.statusCode > 0) {
      status_.lastTlsOk = true;
      status_.lastTlsError.clear();
    }
  }

  const uint32_t nowUptime = uptime::nowSeconds32();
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
    if (res.error.empty() || res.error == cls.message) {
      status_.lastError = std::string(cls.message);
    } else {
      status_.lastError = std::string(cls.message) + " (" + res.error + ")";
    }
    res.error = status_.lastError;
  }

  return res;
}

uint32_t TelemetryClient::nextRetryDelayMs(uint32_t intervalSec, uint32_t jitterSeed) const {
  if (status_.consecutiveFailures == 0) return 0;
  return computeRetryDelayMs(status_.lastErrorKind, status_.consecutiveFailures,
                             intervalSec, jitterSeed);
}

#endif  // !OTN_NATIVE_TEST

}  // namespace otn
