#include "telemetry/api_response.h"

#include <algorithm>
#include <cctype>

namespace otn {

namespace {

bool containsIgnoreCase(const std::string& haystack, const char* needle) {
  if (!needle || !*needle) return false;
  std::string h;
  h.reserve(haystack.size());
  for (char c : haystack) {
    h.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  std::string n;
  for (const char* p = needle; *p; ++p) {
    n.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*p))));
  }
  return h.find(n) != std::string::npos;
}

}  // namespace

ApiClassification classifyApiResponse(int statusCode, bool tlsUsed, const std::string& rawError) {
  ApiClassification c;

  if (statusCode == 200 || statusCode == 201 || statusCode == 204 ||
      (statusCode >= 200 && statusCode < 300)) {
    c.ok = true;
    c.kind = ApiErrorKind::None;
    c.reachability = ApiReachability::Reachable;
    if (statusCode == 201) c.message = "Verzending opgeslagen (HTTP 201)";
    else if (statusCode == 204) c.message = "Verzending geslaagd, geen inhoud (HTTP 204)";
    else c.message = "Verzending geslaagd (HTTP 200)";
    return c;
  }

  switch (statusCode) {
    case 400:
      c.permanent = true;
      c.kind = ApiErrorKind::Endpoint;
      c.reachability = ApiReachability::EndpointError;
      c.message = "HTTP 400: aanvraag of meetdata geweigerd";
      return c;
    case 401:
      c.permanent = true;
      c.kind = ApiErrorKind::Auth;
      c.reachability = ApiReachability::AuthError;
      c.message = "HTTP 401: authenticatie mislukt (controleer API-key/HMAC)";
      return c;
    case 403:
      c.permanent = true;
      c.kind = ApiErrorKind::Auth;
      c.reachability = ApiReachability::AuthError;
      c.message = "HTTP 403: toegang geweigerd door server";
      return c;
    case 404:
      c.permanent = true;
      c.kind = ApiErrorKind::Endpoint;
      c.reachability = ApiReachability::EndpointError;
      c.message = "HTTP 404: API-pad niet gevonden";
      return c;
    case 408:
      c.permanent = false;
      c.kind = ApiErrorKind::Timeout;
      c.reachability = ApiReachability::Unreachable;
      c.message = "HTTP 408: server time-out";
      return c;
    case 422:
      c.permanent = true;
      c.kind = ApiErrorKind::Endpoint;
      c.reachability = ApiReachability::EndpointError;
      c.message = "HTTP 422: meting niet verwerkt door server (controleer sensorregistratie/data)";
      return c;
    case 429:
      c.permanent = false;
      c.kind = ApiErrorKind::RateLimit;
      c.reachability = ApiReachability::Reachable;
      c.message = "HTTP 429: te veel verzoeken (rate limit)";
      return c;
    case 500:
      c.permanent = false;
      c.kind = ApiErrorKind::Server;
      c.reachability = ApiReachability::Reachable;
      c.message = "HTTP 500: interne serverfout";
      return c;
    case 502:
      c.permanent = false;
      c.kind = ApiErrorKind::Server;
      c.reachability = ApiReachability::Reachable;
      c.message = "HTTP 502: tijdelijke gatewayfout";
      return c;
    case 503:
      c.permanent = false;
      c.kind = ApiErrorKind::Server;
      c.reachability = ApiReachability::Reachable;
      c.message = "HTTP 503: server tijdelijk niet beschikbaar";
      return c;
    case 504:
      c.permanent = false;
      c.kind = ApiErrorKind::Timeout;
      c.reachability = ApiReachability::Reachable;
      c.message = "HTTP 504: gateway time-out";
      return c;
    default:
      break;
  }

  if (statusCode > 0) {
    if (statusCode >= 400 && statusCode < 500) {
      c.permanent = true;
      c.kind = ApiErrorKind::Endpoint;
      c.reachability = ApiReachability::EndpointError;
      c.message = "Clientfout ontvangen van API";
    } else {
      c.permanent = false;
      c.kind = ApiErrorKind::Server;
      c.reachability = ApiReachability::Reachable;
      c.message = "Tijdelijke serverfout";
    }
    return c;
  }

  // Local pre-flight errors (no network attempt performed).
  if (statusCode == -203) {
    // Missing NTP time is temporary: retry with controlled backoff and resume automatically once synced.
    c.permanent = false;
    c.kind = ApiErrorKind::TimeNotSynced;
    c.reachability = ApiReachability::Unknown;
    c.message = "NTP tijd nog niet gesynchroniseerd (vereist voor HMAC)";
    return c;
  }
  if (statusCode == -200 || statusCode == -202 || statusCode == -204) {
    c.permanent = true;
    c.kind = ApiErrorKind::Config;
    c.reachability = ApiReachability::Unknown;
    if (statusCode == -202) {
      c.message = "HMAC-only modus vereist een apart HMAC-secret";
    } else if (statusCode == -204) {
      c.message = "HMAC ingeschakeld maar geen sleutel ingesteld";
    } else {
      c.message = "API-configuratie niet gereed";
    }
    return c;
  }
  if (statusCode == -201) {
    c.permanent = true;
    c.kind = ApiErrorKind::Payload;
    c.reachability = ApiReachability::Unknown;
    c.message = "JSON-payload genereren mislukt";
    return c;
  }

  // Negative transport / TLS errors.
  c.reachability = ApiReachability::Unreachable;
  if (statusCode == -100 || containsIgnoreCase(rawError, "tls") ||
      containsIgnoreCase(rawError, "ssl") || containsIgnoreCase(rawError, "cert") ||
      containsIgnoreCase(rawError, "handshake")) {
    c.kind = ApiErrorKind::Tls;
    c.permanent = false;
    c.message = tlsUsed ? "TLS/certificaatfout bij verbinding" : "Beveiligingsfout bij verbinding";
    return c;
  }
  if (statusCode == -11 || containsIgnoreCase(rawError, "time out") ||
      containsIgnoreCase(rawError, "timeout")) {
    c.kind = ApiErrorKind::Timeout;
    c.permanent = false;
    c.message = "Verbinding time-out";
    return c;
  }
  if (containsIgnoreCase(rawError, "dns") || containsIgnoreCase(rawError, "host") ||
      containsIgnoreCase(rawError, "getaddrinfo") || containsIgnoreCase(rawError, "resolve")) {
    c.kind = ApiErrorKind::Dns;
    c.permanent = false;
    c.message = "DNS-fout: servernaam niet op te lossen";
    return c;
  }

  c.kind = ApiErrorKind::Connect;
  c.permanent = false;
  c.message = "Verbinding met API-server mislukt";
  return c;
}

uint32_t computeRetryDelayMs(ApiErrorKind kind, uint8_t consecutiveFailures,
                             uint32_t intervalSec, uint32_t jitterSeed) {
  if (kind == ApiErrorKind::None) return 0;

  const uint32_t regularMs = std::max<uint32_t>(intervalSec, 300UL) * 1000UL;
  if (kind == ApiErrorKind::Auth || kind == ApiErrorKind::Endpoint ||
      kind == ApiErrorKind::Config || kind == ApiErrorKind::Payload) {
    // Do not hammer the server on permanent auth/endpoint/config errors.
    return std::min<uint32_t>(regularMs, 3600000UL);
  }

  static const uint32_t kTempScheduleMs[] = {5000UL, 15000UL, 30000UL, 60000UL, 300000UL};
  static const uint32_t kRateScheduleMs[] = {60000UL, 120000UL, 300000UL};
  static const uint32_t kNtpWaitScheduleMs[] = {30000UL, 60000UL, 120000UL, 300000UL};

  uint32_t baseMs = 5000UL;
  if (kind == ApiErrorKind::TimeNotSynced) {
    const size_t idx = (consecutiveFailures == 0)
                           ? 0
                           : std::min<size_t>(consecutiveFailures - 1, 3);
    baseMs = kNtpWaitScheduleMs[idx];
  } else if (kind == ApiErrorKind::RateLimit) {
    const size_t idx = (consecutiveFailures == 0)
                           ? 0
                           : std::min<size_t>(consecutiveFailures - 1, 2);
    baseMs = kRateScheduleMs[idx];
  } else {
    const size_t idx = (consecutiveFailures == 0)
                           ? 0
                           : std::min<size_t>(consecutiveFailures - 1, 4);
    baseMs = kTempScheduleMs[idx];
  }

  // Deterministic bounded jitter (0..25% of base, capped at +15s) to prevent retry storms.
  const uint32_t maxJitterMs = std::min<uint32_t>(baseMs / 4UL, 15000UL);
  const uint32_t jitterMs = (maxJitterMs > 0) ? (jitterSeed % (maxJitterMs + 1UL)) : 0;
  return baseMs + jitterMs;
}

uint32_t advanceScheduleTargetMs(uint32_t prevTargetMs, uint32_t nowMs, uint32_t intervalMs) {
  if (intervalMs == 0) {
    intervalMs = 1000UL;
  }
  const uint32_t next = prevTargetMs + intervalMs;
  if (static_cast<int32_t>(next - nowMs) <= 0) {
    // Behind by a full interval or more: avoid back-to-back catch-up bursts.
    return nowMs + intervalMs;
  }
  return next;
}

const char* apiErrorKindToString(ApiErrorKind kind) {
  switch (kind) {
    case ApiErrorKind::None: return "none";
    case ApiErrorKind::Temporary: return "temporary";
    case ApiErrorKind::Auth: return "auth";
    case ApiErrorKind::Endpoint: return "endpoint";
    case ApiErrorKind::RateLimit: return "rate_limit";
    case ApiErrorKind::Timeout: return "timeout";
    case ApiErrorKind::Dns: return "dns";
    case ApiErrorKind::Connect: return "connect";
    case ApiErrorKind::Tls: return "tls";
    case ApiErrorKind::Server: return "server";
    case ApiErrorKind::Config: return "config";
    case ApiErrorKind::Payload: return "payload";
    case ApiErrorKind::TimeNotSynced: return "time_not_synced";
  }
  return "unknown";
}

const char* apiReachabilityToString(ApiReachability reach) {
  switch (reach) {
    case ApiReachability::Reachable: return "reachable";
    case ApiReachability::Unreachable: return "unreachable";
    case ApiReachability::AuthError: return "auth_error";
    case ApiReachability::EndpointError: return "endpoint_error";
    default: return "unknown";
  }
}

}  // namespace otn
