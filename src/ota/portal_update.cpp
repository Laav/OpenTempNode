#include "ota/portal_update.h"

#include <ArduinoJson.h>
#include <cctype>

#include "ota/semver.h"

namespace otn {
namespace ota {

namespace {

bool sameVersion(const std::string& a, const std::string& b) {
  const SemVer va = parseSemVer(a);
  const SemVer vb = parseSemVer(b);
  return va.valid && vb.valid && compareSemVer(va, vb) == 0;
}

}  // namespace

bool isPlainToken(const std::string& s, size_t maxLen) {
  if (s.size() > maxLen) return false;
  for (const char c : s) {
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.' && c != '-' && c != '_') return false;
  }
  return true;
}

const char* portalUpdateStateName(PortalUpdate::State state) {
  switch (state) {
    case PortalUpdate::State::Downloading:
    case PortalUpdate::State::Retrying: return "retrying";
    case PortalUpdate::State::Installing: return "installing";
    case PortalUpdate::State::Installed: return "installed";
    case PortalUpdate::State::Failed: return "failed";
    case PortalUpdate::State::RolledBack: return "rolled_back";
    default: return "ready";
  }
}

void PortalUpdate::refuse(const char* error) {
  state_ = State::Failed;
  error_ = error;
  detail_.clear();
}

void PortalUpdate::onAnswer(const std::string& body, bool verified, const std::string& current,
                            uint32_t nowSec) {
  due_ = false;  // The server withdraws a request by leaving it out
  if (body.find("\"update\"") == std::string::npos) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  const JsonVariantConst update = doc["update"];
  if (!update["version"].is<const char*>()) return;
  const std::string version = update["version"].as<const char*>();
  std::string id;
  if (update["id"].is<const char*>()) {
    id = update["id"].as<const char*>();
  } else if (update["id"].is<uint32_t>()) {
    id = std::to_string(update["id"].as<uint32_t>());
  }
  if (version.empty() || !isPlainToken(version, kMaxVersionLen) || !isPlainToken(id, kMaxIdLen)) return;

  if (version != version_ || id != id_) {
    version_ = version;
    id_ = id;
    state_ = State::Ready;
    error_.clear();
    detail_.clear();
    attempts_ = 0;
  }
  if (state_ == State::Installing) return;
  if (sameVersion(version, current)) {
    confirmed();
    return;
  }
  if (state_ == State::RolledBack || (state_ == State::Failed && attempts_ > 0)) return;
  if (!verified) {
    refuse("https_required");
    return;
  }
  if (!isNewerVersion(current, version)) {
    refuse("not_newer");
    return;
  }
  due_ = attempts_ == 0 || nowSec >= retryAtSec_;
}

void PortalUpdate::begin() {
  due_ = false;
  if (attempts_ < 255) ++attempts_;
  state_ = State::Downloading;
  error_.clear();
  detail_.clear();
}

void PortalUpdate::failed(const char* error, const std::string& detail, uint32_t nowSec) {
  due_ = false;
  state_ = attempts_ >= kMaxAttempts ? State::Failed : State::Retrying;
  error_ = error;
  detail_ = detail.substr(0, kMaxDetailLen);
  // Never cut a UTF-8 character in half
  while (detail_.size() < detail.size() && !detail_.empty() &&
         (static_cast<unsigned char>(detail[detail_.size()]) & 0xC0) == 0x80) {
    detail_.pop_back();
  }
  retryAtSec_ = nowSec + kRetrySec;
}

void PortalUpdate::written() { state_ = State::Installing; }

void PortalUpdate::confirmed() {
  state_ = State::Installed;
  error_.clear();
  detail_.clear();
}

std::string PortalUpdate::serialize() const {
  JsonDocument doc;
  doc["version"] = version_;
  doc["id"] = id_;
  doc["state"] = static_cast<uint8_t>(state_);
  doc["attempts"] = attempts_;
  doc["error"] = error_;
  doc["detail"] = detail_;
  std::string out;
  serializeJson(doc, out);
  return out;
}

void PortalUpdate::restore(const std::string& json, const std::string& current, bool pendingVerify) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return;
  const std::string version = doc["version"] | "";
  const std::string id = doc["id"] | "";
  const uint8_t state = doc["state"] | uint8_t{255};
  if (version.empty() || !isPlainToken(version, kMaxVersionLen) || !isPlainToken(id, kMaxIdLen) ||
      state > static_cast<uint8_t>(State::RolledBack)) {
    return;
  }
  version_ = version;
  id_ = id;
  state_ = static_cast<State>(state);
  attempts_ = doc["attempts"] | uint8_t{0};
  error_ = std::string(doc["error"] | "").substr(0, kMaxDetailLen);
  detail_ = std::string(doc["detail"] | "").substr(0, kMaxDetailLen);
  retryAtSec_ = kRetrySec;  // Counted from the restart

  if (sameVersion(version_, current)) {
    if (state_ != State::Installing || !pendingVerify) confirmed();
  } else if (state_ == State::Installing) {
    state_ = State::RolledBack;
    error_ = "not_started";
  } else if (state_ == State::Downloading) {
    failed("interrupted", "", 0);
  }
}

}  // namespace ota
}  // namespace otn
