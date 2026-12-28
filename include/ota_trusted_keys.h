#pragma once

#include "ota/ota_signature.h"

// =============================================================================
// Trusted OTA signing keys (PUBLIC keys only - never put a private key here).
//
// Firmware and OTA manifests are only accepted when signed by a key in this list that is not
// revoked. Generate keys offline with tools/ota-sleutelgenerator.html and see
// docs/ota-ondertekening.md for storage, rotation and revocation.
//
// tools/ota_sign.py parses this table: keep one entry per line in the form
//   {"key-id", "04<128 hex digits>", false},
// The last field is `revoked`.
//
// Without a usable key in this table every OTA install and web upload is refused (fail closed) and
// the release workflow stops.
// =============================================================================

namespace otn {
namespace ota {

constexpr TrustedPublicKey kTrustedOtaKeys[] = {
    // Active release key
    {"otn-2027-a", "04ad4ecf42f5ea079eea475132373e2462b532d87a7532157f671533bd559030d05767985b0ff9bd03fa6e6bc1c1f325e83584792feef3b1b7d7bb3463432263bb", false},
    // Standby key, kept offline: takes over when the active key is lost or leaked
    {"otn-2027-b", "04f03659193fb37eef9807d4542b5fe14db11306877ed7f06a329c99fc960c7d23b29eb26f9164a59b798fd038eef02d5d7a682541d7e0a67da14203be6ade71b7", false},
};
constexpr size_t kTrustedOtaKeyCount = sizeof(kTrustedOtaKeys) / sizeof(kTrustedOtaKeys[0]);

}  // namespace ota
}  // namespace otn
