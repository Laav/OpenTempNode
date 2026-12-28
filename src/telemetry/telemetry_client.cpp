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

bool isRestartableFailure(int statusCode, ApiErrorKind kind) {
  if (statusCode >= 0) return false;
  return kind == ApiErrorKind::Dns || kind == ApiErrorKind::Connect || kind == ApiErrorKind::Tls ||
         kind == ApiErrorKind::Timeout;
}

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
  if (isTestSend) return;
  const ApiClassification cls = classifyApiResponse(statusCode, false, message);
  status_.lastAttemptOk = false;
  status_.retryAfterSec = 0;
  status_.lastHttpStatus = statusCode;
  status_.lastTlsUsed = false;
  status_.lastMflnNegotiated = false;
  status_.lastErrorKind = cls.kind;
  status_.lastErrorPermanent = cls.permanent;
  ++status_.failureCount;
  if (status_.consecutiveFailures < 255) ++status_.consecutiveFailures;
  status_.lastFailureUptimeSec = uptime::nowSeconds32();
  const uint32_t nowEpoch = static_cast<uint32_t>(time(nullptr));
  if (nowEpoch >= defaults::kMinValidEpoch) {
    status_.lastFailureEpoch = nowEpoch;
  }
  status_.lastError = message.empty() ? std::string(cls.message) : message;
}

bool TelemetryClient::prepareRequest(const DeviceConfig& cfg, const CompatMeasurement& m,
                                     bool isTestSend, const std::string& updateAvailableVersion,
                                     HttpRequest& req, HttpResponse& failure) {
  const auto fail = [&](int code, const std::string& message) {
    failure.statusCode = code;
    failure.error = message;
    recordLocalFailure(code, message, isTestSend);
    return false;
  };
  if ((!cfg.apiEnabled && !isTestSend) || cfg.apiHost.empty()) {
    return fail(-200, "API uitgeschakeld of serveradres niet ingesteld");
  }

  const uint32_t nowEpochCheck = static_cast<uint32_t>(time(nullptr));
  const bool hasValidTime = (nowEpochCheck >= defaults::kMinValidEpoch);
  TelemetryAuthDecision auth = evaluateTelemetryAuthPolicy(cfg, hasValidTime);
  if (!auth.allowed) return fail(auth.errorCode, auth.errorMessage);
  if (!buildCompatV1Payload(m, req.payload)) return fail(-201, "JSON payload genereren mislukt");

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
  security::wipeString(auth.hmacKey);

  return true;
}

void TelemetryClient::completeRequest(HttpResponse& res, bool isTestSend) {
  const ApiClassification cls = classifyApiResponse(res.statusCode, res.tlsUsed, res.error);
  res.ok = cls.ok;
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

  if (!cls.ok) {
    res.error = res.error.empty() || res.error == cls.message
                    ? std::string(cls.message)
                    : std::string(cls.message) + " (" + res.error + ")";
  }
  if (cls.ok) status_.reached = true;
  if (isTestSend) return;

  status_.lastHttpStatus = res.statusCode;
  status_.lastTlsUsed = res.tlsUsed;
  status_.lastMflnNegotiated = res.mflnNegotiated;
  status_.lastAttemptOk = cls.ok;
  status_.lastErrorKind = cls.kind;
  status_.lastErrorPermanent = cls.permanent;
  status_.retryAfterSec = res.retryAfterSec;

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
    ++status_.failureCount;
    if (status_.consecutiveFailures < 255) ++status_.consecutiveFailures;
    status_.lastFailureUptimeSec = nowUptime;
    if (nowEpoch >= defaults::kMinValidEpoch) {
      status_.lastFailureEpoch = nowEpoch;
    }
    status_.lastError = res.error;
  }
}

void TelemetryClient::onApiSettingsChanged() {
  status_.consecutiveFailures = 0;
  status_.lastErrorKind = ApiErrorKind::None;
  status_.lastErrorPermanent = false;
  status_.lastError.clear();
  status_.retryAfterSec = 0;
  status_.apiReachability = ApiReachability::Unknown;
  status_.tlsEverChecked = false;
  status_.lastTlsError.clear();
  status_.reached = false;
}

uint32_t TelemetryClient::nextRetryDelayMs(uint32_t intervalSec, uint32_t jitterSeed) const {
  if (status_.consecutiveFailures == 0) return 0;
  return std::max(computeRetryDelayMs(status_.lastErrorKind, status_.consecutiveFailures,
                                      intervalSec, jitterSeed),
                  status_.retryAfterSec * uint32_t{1000});
}

#endif  // !OTN_NATIVE_TEST

}  // namespace otn
