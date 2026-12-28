#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace otn {
namespace ota {

// Technical preparation for ECDSA P-256 (SHA-256, ASN.1 DER) signed OTA manifests
// as specified in docs/ota-ondertekening-voorstel.md.
//
// IMPORTANT (OTN-1.5.1): Signature enforcement is intentionally NOT activated in
// this release (isSignatureEnforcementEnabled() returns false). Do not wire
// into performPullOta() until production signing keys and dual-manifest
// infrastructure (stable-v2.json) are provisioned for OTN-1.6.0.

enum class OtaSigStatus : uint8_t {
  Disabled = 0,
  Valid = 1,
  InvalidFormat = 2,
  UnknownKey = 3,
  RevokedKey = 4,
  InvalidSignature = 5,
  NotImplemented = 6,
};

struct TrustedPublicKey {
  const char* keyId = nullptr;
  uint8_t uncompressedPoint[65] = {};  // SEC1 uncompressed P-256 point (0x04 || X || Y)
  uint32_t notBeforeEpoch = 0;
  bool revoked = false;
};

struct SignedManifestBuildEntry {
  std::string hwName;
  std::string url;
  std::string sha256Hex;
  uint32_t sizeBytes = 0;
};

struct SignedManifestV2 {
  uint16_t schema = 2;
  std::string version;
  std::string channel;
  uint32_t issuedAtEpoch = 0;
  std::string keyId;
  std::vector<SignedManifestBuildEntry> builds;
  std::string signatureBase64;
};

// Always returns false in OTN-1.5.1 (preparatory release only).
bool isSignatureEnforcementEnabled();

// Builds the deterministic canonical JSON string covered by the ECDSA P-256 signature
// (excludes signature_ecdsa_p256_sha256). Builds are sorted by hwName.
std::string buildCanonicalManifestV2Payload(const SignedManifestV2& manifest);

// Strict RFC 4648 Base64 decoder (rejects whitespace, invalid characters, bad padding).
bool decodeBase64Strict(const std::string& input, std::vector<uint8_t>& out);

// Checks that bytes match the structural envelope of an ASN.1 DER ECDSA P-256 signature
// (SEQUENCE { INTEGER r (1..33B), INTEGER s (1..33B) }). Does NOT verify cryptographically.
bool validateEcdsaDerSignatureStructure(const uint8_t* der, size_t len);

// Looks up a trusted signing key by keyId; verifies it is not revoked and honors notBeforeEpoch.
OtaSigStatus findTrustedKey(const std::string& keyId, uint32_t nowEpoch,
                            const TrustedPublicKey* keys, size_t keyCount,
                            const TrustedPublicKey*& outKey);

// Preparatory verification entry point. In OTN-1.5.1 returns Disabled (or validates
// envelope/key structure when a caller passes an explicit keyring).
OtaSigStatus checkManifestV2Envelope(const SignedManifestV2& manifest, uint32_t nowEpoch,
                                     const TrustedPublicKey* keys, size_t keyCount);

}  // namespace ota
}  // namespace otn
