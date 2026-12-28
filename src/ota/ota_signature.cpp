#include "ota/ota_signature.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cstring>

#include "ota/fw_image_check.h"
#include "ota/semver.h"
#include "flash_string.h"

namespace otn {
namespace ota {

namespace {

constexpr char kTrailerMagic[8] = {'O', 'T', 'N', 'S', 'I', 'G', '1', '\0'};
constexpr size_t kMaxManifestBuilds = 8;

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

// Signed strings are limited to printable ASCII without '"' and '\\', so the canonical JSON never
// needs escaping and the firmware and tools/ota_sign.py always produce the same bytes.
bool isCanonicalSafe(const std::string& s, size_t maxLen) {
  if (s.empty() || s.size() > maxLen) return false;
  for (char c : s) {
    if (c < 0x21 || c > 0x7E || c == '"' || c == '\\') return false;
  }
  return true;
}

// Reads a NUL-padded field; rejects missing terminators, non-zero padding and unsafe characters.
bool readPaddedField(const uint8_t* p, size_t width, std::string& out) {
  size_t len = 0;
  while (len < width && p[len] != 0) ++len;
  if (len == width) return false;
  for (size_t i = len; i < width; ++i) {
    if (p[i] != 0) return false;
  }
  out.assign(reinterpret_cast<const char*>(p), len);
  return isCanonicalSafe(out, width);
}

int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

OtaSigStatus toSigStatus(security::EcdsaResult result) {
  switch (result) {
    case security::EcdsaResult::Valid: return OtaSigStatus::Valid;
    case security::EcdsaResult::Unavailable: return OtaSigStatus::Unavailable;
    default: return OtaSigStatus::InvalidSignature;
  }
}

}  // namespace

std::string otaSigStatusMessage(OtaSigStatus status) {
  switch (status) {
    case OtaSigStatus::Valid: return "Handtekening geldig";
    case OtaSigStatus::InvalidFormat: return OTN_STR("Handtekening of manifest heeft een ongeldig formaat");
    case OtaSigStatus::UnknownKey: return OTN_STR("Ondertekend met een onbekende sleutel");
    case OtaSigStatus::RevokedKey: return OTN_STR("Ondertekend met een ingetrokken sleutel");
    case OtaSigStatus::InvalidSignature: return OTN_STR("Digitale handtekening klopt niet");
    case OtaSigStatus::WrongHardware: return OTN_STR("Firmware is ondertekend voor ander hardwaretype");
    case OtaSigStatus::WrongChannel: return OTN_STR("Manifest is ondertekend voor een ander updatekanaal");
    case OtaSigStatus::Missing:
      return OTN_STR("Geen digitale handtekening gevonden (firmware ouder dan OTN-1.5.3 kan alleen via USB)");
    case OtaSigStatus::Unavailable: return OTN_STR("Handtekening kon niet worden gecontroleerd (te weinig geheugen)");
  }
  return OTN_STR("Handtekening ongeldig");
}

const SignedManifestBuildEntry* SignedManifestV2::findBuild(const std::string& hwName) const {
  for (const auto& b : builds) {
    if (b.hwName == hwName) return &b;
  }
  return nullptr;
}

bool parseSignedManifestV2(const std::string& json, SignedManifestV2& out) {
  out = SignedManifestV2{};
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonObject>()) return false;
  if (!doc["schema"].is<uint16_t>() || !doc["version"].is<const char*>() ||
      !doc["channel"].is<const char*>() || !doc["issued_at"].is<uint32_t>() ||
      !doc["key_id"].is<const char*>() || !doc["builds"].is<JsonObject>() ||
      !doc["signature_ecdsa_p256_sha256"].is<const char*>()) {
    return false;
  }
  out.schema = doc["schema"].as<uint16_t>();
  out.version = doc["version"].as<const char*>();
  out.channel = doc["channel"].as<const char*>();
  out.issuedAtEpoch = doc["issued_at"].as<uint32_t>();
  out.keyId = doc["key_id"].as<const char*>();
  out.signatureBase64 = doc["signature_ecdsa_p256_sha256"].as<const char*>();
  const JsonObject builds = doc["builds"].as<JsonObject>();
  if (builds.size() == 0 || builds.size() > kMaxManifestBuilds) return false;
  for (JsonPair kv : builds) {
    const JsonObject b = kv.value().as<JsonObject>();
    if (b.isNull() || !b["url"].is<const char*>() || !b["sha256"].is<const char*>() ||
        !b["size"].is<uint32_t>()) {
      return false;
    }
    SignedManifestBuildEntry entry;
    entry.hwName = kv.key().c_str();
    entry.url = b["url"].as<const char*>();
    entry.sha256Hex = b["sha256"].as<const char*>();
    entry.sizeBytes = b["size"].as<uint32_t>();
    out.builds.push_back(entry);
  }
  return true;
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

bool ecdsaDerToRaw(const uint8_t* der, size_t len, uint8_t out[security::kP256SignatureBytes]) {
  if (!validateEcdsaDerSignatureStructure(der, len)) return false;
  std::memset(out, 0, security::kP256SignatureBytes);
  size_t pos = 2;
  for (size_t part = 0; part < 2; ++part) {
    size_t intLen = der[pos + 1];
    const uint8_t* value = der + pos + 2;
    pos += 2 + intLen;
    if (value[0] == 0x00) {
      ++value;
      --intLen;
    }
    if (intLen > 32) return false;
    std::memcpy(out + part * 32 + (32 - intLen), value, intLen);
  }
  return true;
}

OtaSigStatus findTrustedKey(const std::string& keyId, const TrustedPublicKey* keys, size_t keyCount,
                            uint8_t outPoint[security::kP256PointBytes]) {
  if (keyId.empty() || !keys) return OtaSigStatus::UnknownKey;
  for (size_t i = 0; i < keyCount; ++i) {
    if (!keys[i].keyId || keyId != keys[i].keyId) continue;
    if (keys[i].revoked) return OtaSigStatus::RevokedKey;
    const char* hex = keys[i].pointHex;
    if (!hex || std::strlen(hex) != security::kP256PointBytes * 2) return OtaSigStatus::InvalidFormat;
    for (size_t b = 0; b < security::kP256PointBytes; ++b) {
      const int hi = hexNibble(hex[b * 2]);
      const int lo = hexNibble(hex[b * 2 + 1]);
      if (hi < 0 || lo < 0) return OtaSigStatus::InvalidFormat;
      outPoint[b] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return outPoint[0] == 0x04 ? OtaSigStatus::Valid : OtaSigStatus::InvalidFormat;
  }
  return OtaSigStatus::UnknownKey;
}

OtaSigStatus verifySignedManifestV2(const SignedManifestV2& manifest,
                                    const std::string& configuredChannel,
                                    const TrustedPublicKey* keys, size_t keyCount) {
  if (manifest.signatureBase64.empty()) return OtaSigStatus::Missing;
  if (manifest.schema != 2 || !isCanonicalSafe(manifest.version, 31) ||
      !parseSemVer(manifest.version).valid || !isCanonicalSafe(manifest.keyId, 23) ||
      (manifest.channel != "stable" && manifest.channel != "beta") ||
      manifest.builds.empty() || manifest.builds.size() > kMaxManifestBuilds) {
    return OtaSigStatus::InvalidFormat;
  }
  for (const auto& b : manifest.builds) {
    if (!isCanonicalSafe(b.hwName, 23) || !isCanonicalSafe(b.url, 192) ||
        b.url.rfind("https://", 0) != 0 || !isValidSha256Hex(b.sha256Hex) || b.sizeBytes == 0) {
      return OtaSigStatus::InvalidFormat;
    }
  }

  std::vector<uint8_t> der;
  uint8_t raw[security::kP256SignatureBytes];
  if (!decodeBase64Strict(manifest.signatureBase64, der) ||
      !ecdsaDerToRaw(der.data(), der.size(), raw)) {
    return OtaSigStatus::InvalidFormat;
  }
  uint8_t point[security::kP256PointBytes];
  const OtaSigStatus keyStatus = findTrustedKey(manifest.keyId, keys, keyCount, point);
  if (keyStatus != OtaSigStatus::Valid) return keyStatus;

  uint8_t digest[32];
  security::Sha256 hasher;
  hasher.update(buildCanonicalManifestV2Payload(manifest));
  hasher.final(digest);
  const OtaSigStatus sig = toSigStatus(security::verifyEcdsaP256(point, digest, raw));
  if (sig != OtaSigStatus::Valid) return sig;

  // Beta devices may follow a promoted stable release, but never the other way around.
  if (manifest.channel == "beta" && configuredChannel != "beta") return OtaSigStatus::WrongChannel;
  return OtaSigStatus::Valid;
}

OtaSigStatus verifyFirmwareTrailer(const uint8_t trailer[kFwTrailerBytes],
                                   const uint8_t imageSha256[32], uint32_t imageSize,
                                   const std::string& targetHwName,
                                   const TrustedPublicKey* keys, size_t keyCount,
                                   FirmwareTrailerInfo& outInfo) {
  outInfo = FirmwareTrailerInfo{};
  if (std::memcmp(trailer, kTrailerMagic, sizeof(kTrailerMagic)) != 0) return OtaSigStatus::Missing;
  if (!readPaddedField(trailer + 8, 24, outInfo.keyId) ||
      !readPaddedField(trailer + 32, 24, outInfo.hwName) ||
      !readPaddedField(trailer + 56, 32, outInfo.version)) {
    return OtaSigStatus::InvalidFormat;
  }
  outInfo.imageSize = static_cast<uint32_t>(trailer[88]) | (static_cast<uint32_t>(trailer[89]) << 8) |
                      (static_cast<uint32_t>(trailer[90]) << 16) |
                      (static_cast<uint32_t>(trailer[91]) << 24);
  if ((trailer[92] | trailer[93] | trailer[94] | trailer[95]) != 0 || outInfo.imageSize != imageSize) {
    return OtaSigStatus::InvalidFormat;
  }

  uint8_t point[security::kP256PointBytes];
  const OtaSigStatus keyStatus = findTrustedKey(outInfo.keyId, keys, keyCount, point);
  if (keyStatus != OtaSigStatus::Valid) return keyStatus;

  uint8_t digest[32];
  security::Sha256 hasher;
  hasher.update(trailer, kFwTrailerSignedBytes);
  hasher.update(imageSha256, 32);
  hasher.final(digest);
  const OtaSigStatus sig =
      toSigStatus(security::verifyEcdsaP256(point, digest, trailer + kFwTrailerSignedBytes));
  if (sig != OtaSigStatus::Valid) return sig;
  return outInfo.hwName == targetHwName ? OtaSigStatus::Valid : OtaSigStatus::WrongHardware;
}

void FirmwareTrailerSplitter::reset() {
  tailLen_ = 0;
  imageBytes_ = 0;
  hasher_ = security::Sha256();
}

bool FirmwareTrailerSplitter::emit(const uint8_t* data, size_t len, const Sink& sink) {
  if (len == 0) return true;
  hasher_.update(data, len);
  imageBytes_ += static_cast<uint32_t>(len);
  return sink(data, len);
}

bool FirmwareTrailerSplitter::feed(const uint8_t* data, size_t len, const Sink& sink) {
  if (len >= kFwTrailerBytes) {
    // Everything held back so far plus all but the last kFwTrailerBytes of this chunk is image.
    if (!emit(tail_, tailLen_, sink) || !emit(data, len - kFwTrailerBytes, sink)) return false;
    std::memcpy(tail_, data + (len - kFwTrailerBytes), kFwTrailerBytes);
    tailLen_ = kFwTrailerBytes;
    return true;
  }
  const size_t total = tailLen_ + len;
  const size_t release = total > kFwTrailerBytes ? total - kFwTrailerBytes : 0;
  if (!emit(tail_, release, sink)) return false;
  std::memmove(tail_, tail_ + release, tailLen_ - release);
  tailLen_ -= release;
  if (len > 0) std::memcpy(tail_ + tailLen_, data, len);
  tailLen_ += len;
  return true;
}

OtaSigStatus FirmwareTrailerSplitter::finish(const std::string& targetHwName,
                                             const TrustedPublicKey* keys, size_t keyCount,
                                             FirmwareTrailerInfo& outInfo) {
  if (tailLen_ != kFwTrailerBytes || imageBytes_ == 0) return OtaSigStatus::Missing;
  uint8_t digest[32];
  hasher_.final(digest);
  return verifyFirmwareTrailer(tail_, digest, imageBytes_, targetHwName, keys, keyCount, outInfo);
}

}  // namespace ota
}  // namespace otn
