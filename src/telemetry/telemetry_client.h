#pragma once

#include <cstdint>
#include <string>

#include "config/config_schema.h"
#include "hal/hal_interfaces.h"
#include "telemetry/payload_builder.h"

namespace otn {

struct TelemetryStatus {
  bool lastAttemptOk = false;
  int lastHttpStatus = 0;
  bool lastTlsUsed = false;
  bool lastMflnNegotiated = false;
  uint32_t successCount = 0;
  uint32_t failureCount = 0;
  uint8_t consecutiveFailures = 0;
  uint32_t lastSuccessEpoch = 0;
  uint32_t lastSuccessUptimeSec = 0;
  std::string lastError;
};

class TelemetryClient {
 public:
  HttpResponse sendMeasurement(const DeviceConfig& cfg, const CompatMeasurement& m,
                               bool allowWhenDisabled = false,
                               const std::string& updateAvailableVersion = "",
                               bool isTestSend = false);
  const TelemetryStatus& status() const { return status_; }
  uint32_t nextRetryDelayMs() const;

 private:
  TelemetryStatus status_;
};

}  // namespace otn
