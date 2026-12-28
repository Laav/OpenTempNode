#pragma once

#include <cstdint>
#include <string>

namespace otn {

enum class ApiErrorKind : uint8_t {
  None = 0,
  Temporary = 1,
  Auth = 2,
  Endpoint = 3,
  RateLimit = 4,
  Timeout = 5,
  Dns = 6,
  Connect = 7,
  Tls = 8,
  Server = 9,
  Config = 10,
  Payload = 11,
  TimeNotSynced = 12,
};

enum class ApiReachability : uint8_t {
  Unknown = 0,
  Reachable = 1,
  Unreachable = 2,
  AuthError = 3,
  EndpointError = 4,
};

struct ApiClassification {
  bool ok = false;
  bool permanent = false;
  ApiErrorKind kind = ApiErrorKind::None;
  ApiReachability reachability = ApiReachability::Unknown;
  const char* message = "";
};

ApiClassification classifyApiResponse(int statusCode, bool tlsUsed, const std::string& rawError);

// Controlled exponential backoff with bounded jitter:
// temporary: 5s -> 15s -> 30s -> 60s -> 300s (+0..25% jitter, max +15s)
// rate limit (429): 60s -> 120s -> 300s (+jitter)
// permanent (400/401/403/404/config): waits regular interval (min 300s if shorter)
uint32_t computeRetryDelayMs(ApiErrorKind kind, uint8_t consecutiveFailures,
                             uint32_t intervalSec, uint32_t jitterSeed);

// Seconds from a Retry-After header, limited to an hour so that a wrong value cannot silence the
// device. 0 when absent or not a plain number (the HTTP date form is not supported).
uint32_t parseRetryAfterSec(const char* value);

const char* apiErrorKindToString(ApiErrorKind kind);
const char* apiReachabilityToString(ApiReachability reach);

}  // namespace otn
