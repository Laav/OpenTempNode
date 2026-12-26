#pragma once

// =============================================================================
// Auto-generated Root CA Trust Anchors (fail-closed placeholder)
//
// Run `python certs/update_certs.py` to download the official Let's Encrypt
// Generation X & Generation Y root certificates (ISRG Root X1, X2, YR, YE)
// and populate this file before building HTTPS-enabled release firmware.
//
// Because no root CAs are bundled in this placeholder, HTTPS connections will
// FAIL CLOSED (refuse to connect) unless a LittleFS BearSSL CertStore
// (/certs.idx + /certs.ar) is present or this file is populated.
// We intentionally NEVER fall back to setInsecure().
// =============================================================================

#if defined(ARDUINO)
#include <Arduino.h>
#define OTN_PROGMEM PROGMEM
#else
#define OTN_PROGMEM
#endif
#include <cstddef>
#include <cstdint>

#define OTN_CERTS_POPULATED 0

namespace otn {
namespace certs {

static const char kRootCaBundlePem[] OTN_PROGMEM = "";
constexpr const char* kRootCaArSha256 = "";
constexpr size_t kRootCaArSize = 0;
static const uint8_t kRootCaAr[] OTN_PROGMEM = {0};

}  // namespace certs
}  // namespace otn
