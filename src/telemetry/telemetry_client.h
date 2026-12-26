#pragma once

#include <cstdint>
#include <string>

#include "config/config_schema.h"
#include "hal/hal_interfaces.h"
#include "telemetry/api_response.h"
#include "telemetry/payload_builder.h"

namespace otn {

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
  TelemetryStatus status_;
};

}  // namespace otn
