#pragma once

#include <cstdint>
#include <string>

#include "config/config_schema.h"
#if !defined(OTN_NATIVE_TEST)
#include "hal/hal_interfaces.h"
#endif
#include "telemetry/api_response.h"
#include "telemetry/payload_builder.h"

namespace otn {

// True when a failure can point at a wedged local network stack, so a controlled restart may help.
// An HTTP answer (including 5xx/429) proves that the stack works; restarting would only lose data.
bool isRestartableFailure(int statusCode, ApiErrorKind kind);

struct TelemetryAuthDecision {
  bool allowed = false;
  bool sendBearer = false;
  bool sendHmac = false;
  bool hmacOnly = false;
  int errorCode = 0;            // 0 when allowed; -202 / -203 / -204 on fail-closed rejection
  const char* errorMessage = "";
  std::string hmacKey;          // Secret used for HMAC-SHA256 signing when sendHmac == true
};

// Pure fail-closed authentication policy evaluator (host-testable).
// - hmac_only: requires dedicated hmac_secret AND valid NTP time (never sends plaintext key).
// - bearer + apiUseHmac: requires hmac key (hmac_secret or api_key) AND valid NTP time
//   (NEVER silently downgrades to unsigned bearer requests).
TelemetryAuthDecision evaluateTelemetryAuthPolicy(const DeviceConfig& cfg, bool hasValidTime);

#if !defined(OTN_NATIVE_TEST)
struct TelemetryStatus {
  bool lastAttemptOk = false;
  int lastHttpStatus = 0;
  bool lastTlsUsed = false;
  bool lastMflnNegotiated = false;
  bool lastErrorPermanent = false;
  ApiErrorKind lastErrorKind = ApiErrorKind::None;
  ApiReachability apiReachability = ApiReachability::Unknown;
  bool tlsEverChecked = false;
  bool lastTlsOk = false;
  std::string lastTlsError;
  uint32_t successCount = 0;
  uint32_t failureCount = 0;
  uint8_t consecutiveFailures = 0;
  uint32_t lastSuccessEpoch = 0;
  uint32_t lastSuccessUptimeSec = 0;
  uint32_t lastFailureEpoch = 0;
  uint32_t lastFailureUptimeSec = 0;
  std::string lastError;
};

class TelemetryClient {
 public:
  // Checks configuration and authentication policy and builds a freshly signed request.
  // On failure nothing may be sent: `failure` holds the reason, which is already in status().
  bool prepareRequest(const DeviceConfig& cfg, const CompatMeasurement& m, bool isTestSend,
                      const std::string& updateAvailableVersion, HttpRequest& req,
                      HttpResponse& failure);
  // Classifies the response of a prepared request and updates status().
  void completeRequest(HttpResponse& res, bool isTestSend);
  const TelemetryStatus& status() const { return status_; }
  uint32_t nextRetryDelayMs(uint32_t intervalSec = defaults::kDefaultIntervalSec,
                            uint32_t jitterSeed = 0) const;

 private:
  void recordLocalFailure(int statusCode, const std::string& message, bool isTestSend);

  TelemetryStatus status_;
};
#endif

}  // namespace otn
