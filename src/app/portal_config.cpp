#include "app/portal_config.h"

#include <ArduinoJson.h>
#include <cmath>

#include "config/config_schema.h"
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
      } else if (key == "limits_enabled") {
        if (!v.is<bool>()) return reject("invalid_value", "limits_enabled");
        next.limitsEnabled = v.as<bool>();
      } else if (key == "limit_min" || key == "limit_max") {
        if (!v.is<float>()) return reject("invalid_value", key.c_str());
        (key == "limit_min" ? next.limitMinC : next.limitMaxC) = std::round(v.as<float>() * 10.0f) / 10.0f;
      } else {
        return reject("unknown_field", ota::isPlainToken(key, kMaxIdLen) ? key.c_str() : "");
      }
    }
    if (!areValidLimits(next.limitMinC, next.limitMaxC)) return reject("invalid_value", "limit_min");
    settings = next;
    return Action::Apply;
  }

  pendingRestartId_ = readId(doc["restart"]["id"]);
  if (pendingRestartId_.empty() || pendingRestartId_ == restartId_ || !verified || uptimeSec < kMinGapSec) {
    return Action::None;
  }
  return Action::Restart;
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
  std::string out;
  serializeJson(doc, out);
  return out;
}

void PortalConfig::restore(const std::string& json) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return;
  id_ = readId(doc["config"]);
  restartId_ = readId(doc["restart"]);
  error_ = std::string(doc["error"] | "").substr(0, kMaxIdLen);
  detail_ = std::string(doc["detail"] | "").substr(0, kMaxIdLen);
}

}  // namespace otn
