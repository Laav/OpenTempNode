#include "ota/ota_signature.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>
#include <cstring>

#include "ota/fw_image_check.h"

namespace otn {
namespace ota {

namespace {

int base64CharValue(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return (c - 'a') + 26;
  if (c >= '0' && c <= '9') return (c - '0') + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

bool checkDerPositiveInt(const uint8_t* data, size_t totalLen, size_t& pos) {
  if (pos + 2 > totalLen || data[pos] != 0x02) return false;
  ++pos;
  const size_t intLen = data[pos++];
  if (intLen == 0 || intLen > 33 || pos + intLen > totalLen) return false;
  // Reject negative integers (MSB set) and non-minimal leading zero padding (DER rule).
  if ((data[pos] & 0x80) != 0) return false;
  if (intLen > 1 && data[pos] == 0x00 && (data[pos + 1] & 0x80) == 0) return false;
  pos += intLen;
  return true;
}

}  // namespace

bool isSignatureEnforcementEnabled() {
  return false;
}

std::string buildCanonicalManifestV2Payload(const SignedManifestV2& manifest) {
  std::vector<SignedManifestBuildEntry> sorted = manifest.builds;
  std::sort(sorted.begin(), sorted.end(),
            [](const SignedManifestBuildEntry& a, const SignedManifestBuildEntry& b) {
              return a.hwName < b.hwName;
            });

  JsonDocument doc;
  doc["schema"] = manifest.schema;
  doc["version"] = manifest.version;
  doc["channel"] = manifest.channel;
  doc["issued_at"] = manifest.issuedAtEpoch;
  doc["key_id"] = manifest.keyId;

  JsonObject builds = doc["builds"].to<JsonObject>();
  for (const auto& entry : sorted) {
    JsonObject b = builds[entry.hwName].to<JsonObject>();
    b["url"] = entry.url;
    b["sha256"] = entry.sha256Hex;
    b["size"] = entry.sizeBytes;
  }

  std::string out;
  serializeJson(doc, out);
  return out;
}

bool decodeBase64Strict(const std::string& input, std::vector<uint8_t>& out) {
  out.clear();
  if (input.empty() || (input.size() % 4) != 0) return false;

  const size_t n = input.size();
  out.reserve((n / 4) * 3);

  for (size_t i = 0; i < n; i += 4) {
    const char c0 = input[i];
    const char c1 = input[i + 1];
    const char c2 = input[i + 2];
    const char c3 = input[i + 3];

    const int v0 = base64CharValue(c0);
    const int v1 = base64CharValue(c1);
    if (v0 < 0 || v1 < 0) return false;

    const bool pad2 = (c2 == '=');
    const bool pad3 = (c3 == '=');
    if (pad2 && !pad3) return false;
    if ((pad2 || pad3) && (i + 4 != n)) return false;

    const int v2 = pad2 ? 0 : base64CharValue(c2);
    const int v3 = pad3 ? 0 : base64CharValue(c3);
    if (v2 < 0 || v3 < 0) return false;

    out.push_back(static_cast<uint8_t>((v0 << 2) | (v1 >> 4)));
    if (!pad2) {
      out.push_back(static_cast<uint8_t>(((v1 & 0x0F) << 4) | (v2 >> 2)));
    } else if ((v1 & 0x0F) != 0) {
      // Non-canonical trailing pad bits.
      out.clear();
      return false;
    }
    if (!pad3) {
      out.push_back(static_cast<uint8_t>(((v2 & 0x03) << 6) | v3));
    } else if (!pad2 && (v2 & 0x03) != 0) {
      // Non-canonical trailing pad bits.
      out.clear();
      return false;
    }
  }
  return true;
}

bool validateEcdsaDerSignatureStructure(const uint8_t* der, size_t len) {
  if (!der || len < 8 || len > 72) return false;
  if (der[0] != 0x30) return false;
  const size_t seqLen = der[1];
  if (seqLen + 2 != len) return false;
  size_t pos = 2;
  if (!checkDerPositiveInt(der, len, pos)) return false;
  if (!checkDerPositiveInt(der, len, pos)) return false;
  return pos == len;
}

OtaSigStatus findTrustedKey(const std::string& keyId, uint32_t nowEpoch,
                            const TrustedPublicKey* keys, size_t keyCount,
                            const TrustedPublicKey*& outKey) {
  outKey = nullptr;
  if (keyId.empty() || !keys || keyCount == 0) return OtaSigStatus::UnknownKey;
  for (size_t i = 0; i < keyCount; ++i) {
    if (keys[i].keyId && keyId == keys[i].keyId) {
      if (keys[i].revoked) return OtaSigStatus::RevokedKey;
      if (keys[i].notBeforeEpoch > 0 && nowEpoch < keys[i].notBeforeEpoch) {
        return OtaSigStatus::UnknownKey;
      }
      if (keys[i].uncompressedPoint[0] != 0x04) return OtaSigStatus::InvalidFormat;
      outKey = &keys[i];
      return OtaSigStatus::Valid;
    }
  }
  return OtaSigStatus::UnknownKey;
}

OtaSigStatus checkManifestV2Envelope(const SignedManifestV2& manifest, uint32_t nowEpoch,
                                     const TrustedPublicKey* keys, size_t keyCount) {
  if (manifest.schema != 2 || manifest.version.empty() || manifest.keyId.empty() ||
      manifest.builds.empty() || manifest.signatureBase64.empty()) {
    return OtaSigStatus::InvalidFormat;
  }
  for (const auto& b : manifest.builds) {
    if (b.hwName.empty() || b.url.rfind("https://", 0) != 0 ||
        !isValidSha256Hex(b.sha256Hex) || b.sizeBytes == 0) {
      return OtaSigStatus::InvalidFormat;
    }
  }
  std::vector<uint8_t> derSig;
  if (!decodeBase64Strict(manifest.signatureBase64, derSig) ||
      !validateEcdsaDerSignatureStructure(derSig.data(), derSig.size())) {
    return OtaSigStatus::InvalidFormat;
  }
  const TrustedPublicKey* key = nullptr;
  const OtaSigStatus keySt = findTrustedKey(manifest.keyId, nowEpoch, keys, keyCount, key);
  if (keySt != OtaSigStatus::Valid) {
    return keySt;
  }
  // Cryptographic ECDSA P-256 verify (BearSSL / mbedTLS) will be enabled in OTN-1.6.0.
  return OtaSigStatus::NotImplemented;
}

}  // namespace ota
}  // namespace otn
