#include "app/portal_config.h"

#include <ArduinoJson.h>

#include "default_config.h"
#include "ota/portal_update.h"

namespace otn {

namespace {

// Text or a positive number; empty when missing or not usable
std::string readId(JsonVariantConst v) {
  std::string id;
  if (v.is<const char*>()) {
    id = v.as<const char*>();
  } else if (v.is<uint32_t>()) {
    id = std::to_string(v.as<uint32_t>());
  }
  return ota::isPlainToken(id, PortalConfig::kMaxIdLen) ? id : std::string();
}

}  // namespace

PortalConfig::Action PortalConfig::reject(const char* error, const char* field) {
  error_ = error;
  detail_ = std::string(field).substr(0, kMaxIdLen);
  return Action::None;
}

PortalConfig::Action PortalConfig::onAnswer(const std::string& body, bool verified, uint32_t uptimeSec,
                                            PortalSettings& settings) {
  if (body.find("\"config\"") == std::string::npos && body.find("\"restart\"") == std::string::npos) {
    return Action::None;
  }
  JsonDocument doc;
  if (deserializeJson(doc, body)) return Action::None;

  const JsonObjectConst config = doc["config"];
  const std::string id = readId(config["id"]);
  if (!id.empty() && id != id_ &&
      (!appliedNow_ || static_cast<uint32_t>(uptimeSec - appliedAtSec_) >= kMinGapSec)) {
    id_ = id;
    error_.clear();
    detail_.clear();
    if (!verified) return reject("https_required", "");
    PortalSettings next = settings;
    // All or nothing: a half applied request would be hard to explain
    for (const JsonPairConst p : config) {
      const std::string key = p.key().c_str();
      const JsonVariantConst v = p.value();
      if (key == "id") continue;
      if (key == "interval_s") {
        next.intervalSec = v.as<uint32_t>();
        if (!v.is<uint32_t>() || next.intervalSec < defaults::kMinIntervalSec ||
            next.intervalSec > defaults::kMaxIntervalSec) {
          return reject("invalid_value", "interval_s");
        }
      } else {
        return reject("unknown_field", ota::isPlainToken(key, kMaxIdLen) ? key.c_str() : "");
      }
    }
    settings = next;
    return Action::Apply;
  }

  pendingRestartId_ = readId(doc["restart"]["id"]);
  if (pendingRestartId_.empty() || pendingRestartId_ == restartId_ || !verified || uptimeSec < kMinGapSec) {
    return Action::None;
  }
  return Action::Restart;
}

bool PortalConfig::learnAccepts(const std::string& body) {
  if (body.find("\"accepts\"") == std::string::npos) return false;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  const uint8_t before = accepts_;
  for (const JsonVariantConst v : doc["accepts"].as<JsonArrayConst>()) {
    if (v == "health") accepts_ |= kHealth;
    if (v == "config") accepts_ |= kConfig;
    if (v == "update") accepts_ |= kUpdate;
  }
  return accepts_ != before;
}

bool PortalConfig::forgetAccepts() {
  const bool known = accepts_ != 0;
  accepts_ = 0;
  return known;
}

void PortalConfig::applied(uint32_t uptimeSec) {
  appliedAtSec_ = uptimeSec;
  appliedNow_ = true;
}

void PortalConfig::failed(const char* error) { reject(error, ""); }

const char* PortalConfig::status() const {
  return id_.empty() ? "ready" : (error_.empty() ? "applied" : "rejected");
}

std::string PortalConfig::serialize() const {
  JsonDocument doc;
  doc["config"] = id_;
  doc["error"] = error_;
  doc["detail"] = detail_;
  doc["restart"] = restartId_;
  doc["accepts"] = accepts_;
  std::string out;
  serializeJson(doc, out);
  return out;
}

void PortalConfig::restore(const std::string& json) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return;
  id_ = readId(doc["config"]);
  restartId_ = readId(doc["restart"]);
  accepts_ = doc["accepts"] | 0;
  error_ = std::string(doc["error"] | "").substr(0, kMaxIdLen);
  detail_ = std::string(doc["detail"] | "").substr(0, kMaxIdLen);
}

}  // namespace otn
