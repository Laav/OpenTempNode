#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "security/base64.h"
#include "security/ecdsa_p256.h"
#include "security/hmac_helper.h"

namespace otn {
namespace ota {

// ECDSA P-256 / SHA-256 signed OTA (enforced since OTN-1.5.3), see docs/ota-ondertekening.md.
//
//  - Pull-OTA: the "<channel>-v2.json" manifest carries a signature over its canonical JSON, which
//    covers version, channel, URL, SHA-256 and size of every build.
//  - Web upload: every OTA .bin ends with a fixed-size signature trailer that covers the hardware
//    target, version, size and SHA-256 of the image before it.

enum class OtaSigStatus : uint8_t {
  Valid = 1,
  InvalidFormat = 2,
  UnknownKey = 3,
  RevokedKey = 4,
  InvalidSignature = 5,
  WrongHardware = 6,
  WrongChannel = 7,
  Missing = 8,
  Unavailable = 9,  // Verifier could not run (e.g. out of memory)
};

std::string otaSigStatusMessage(OtaSigStatus status);

struct TrustedPublicKey {
  const char* keyId;
  const char* pointHex;  // SEC1 uncompressed P-256 point: "04" + X + Y (130 hex digits)
  bool revoked;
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

  const SignedManifestBuildEntry* findBuild(const std::string& hwName) const;
};

// Parses a v2 manifest strictly. Fields that are not covered by the signature are ignored.
bool parseSignedManifestV2(const std::string& json, SignedManifestV2& out);

// Builds the deterministic canonical JSON string covered by the signature: compact, fixed field
// order, builds sorted by hardware name, without signature_ecdsa_p256_sha256.
std::string buildCanonicalManifestV2Payload(const SignedManifestV2& manifest);

// Verifies structure, key and signature. A device on the stable channel also refuses manifests
// that were signed for another channel.
OtaSigStatus verifySignedManifestV2(const SignedManifestV2& manifest,
                                    const std::string& configuredChannel,
                                    const TrustedPublicKey* keys, size_t keyCount);

using security::decodeBase64Strict;

// Checks that bytes match the structural envelope of an ASN.1 DER ECDSA P-256 signature
// (SEQUENCE { INTEGER r (1..33B), INTEGER s (1..33B) }). Does NOT verify cryptographically.
bool validateEcdsaDerSignatureStructure(const uint8_t* der, size_t len);

// Converts a DER ECDSA P-256 signature to fixed-width r || s.
bool ecdsaDerToRaw(const uint8_t* der, size_t len, uint8_t out[security::kP256SignatureBytes]);

// Looks up a trusted signing key and decodes its public point.
OtaSigStatus findTrustedKey(const std::string& keyId, const TrustedPublicKey* keys, size_t keyCount,
                            uint8_t outPoint[security::kP256PointBytes]);

// --- Signature trailer at the end of an OTA .bin -----------------------------------------------
// Offset  Size  Field
//      0     8  magic "OTNSIG1\0"
//      8    24  key id           (NUL padded)
//     32    24  hardware target  (NUL padded)
//     56    32  firmware version (NUL padded)
//     88     4  image size in bytes, little endian (without this trailer)
//     92     4  reserved, zero
//     96    64  ECDSA P-256 signature r || s
// Signed message: the first 96 trailer bytes followed by the raw SHA-256 of the image.
constexpr size_t kFwTrailerBytes = 160;
constexpr size_t kFwTrailerSignedBytes = 96;

struct FirmwareTrailerInfo {
  std::string keyId;
  std::string hwName;
  std::string version;
  uint32_t imageSize = 0;
};

OtaSigStatus verifyFirmwareTrailer(const uint8_t trailer[kFwTrailerBytes],
                                   const uint8_t imageSha256[32], uint32_t imageSize,
                                   const std::string& targetHwName,
                                   const TrustedPublicKey* keys, size_t keyCount,
                                   FirmwareTrailerInfo& outInfo);

// Splits a firmware stream of unknown length into the image and its trailer. The last
// kFwTrailerBytes seen so far are always held back, so the trailer never reaches flash and the
// image is only complete after its signature has been verified.
class FirmwareTrailerSplitter {
 public:
  // Called with image bytes; return false to abort (e.g. flash write error).
  using Sink = std::function<bool(const uint8_t* data, size_t len)>;

  void reset();
  bool feed(const uint8_t* data, size_t len, const Sink& sink);
  // Verifies the held-back trailer against everything passed to the sink. Call once, at the end.
  OtaSigStatus finish(const std::string& targetHwName, const TrustedPublicKey* keys,
                      size_t keyCount, FirmwareTrailerInfo& outInfo);
  uint32_t imageBytes() const { return imageBytes_; }

 private:
  bool emit(const uint8_t* data, size_t len, const Sink& sink);

  uint8_t tail_[kFwTrailerBytes] = {};
  size_t tailLen_ = 0;
  uint32_t imageBytes_ = 0;
  security::Sha256 hasher_;
};

}  // namespace ota
}  // namespace otn
