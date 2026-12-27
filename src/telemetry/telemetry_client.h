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
  HttpResponse sendMeasurement(const DeviceConfig& cfg, const CompatMeasurement& m,
                               bool allowWhenDisabled = false,
                               const std::string& updateAvailableVersion = "",
                               bool isTestSend = false);
  const TelemetryStatus& status() const { return status_; }
  uint32_t nextRetryDelayMs(uint32_t intervalSec = defaults::kDefaultIntervalSec,
                            uint32_t jitterSeed = 0) const;

 private:
  void recordLocalFailure(int statusCode, const std::string& message, bool isTestSend);

  TelemetryStatus status_;
};
#endif

}  // namespace otn
