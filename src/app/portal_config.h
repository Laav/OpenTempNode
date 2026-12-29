#pragma once

#include <cstdint>
#include <string>

namespace otn {

// The settings a server may change
struct PortalSettings {
  uint32_t intervalSec = 0;
  bool limitsEnabled = false;
  float limitMinC = 0.0f;
  float limitMaxC = 0.0f;
};

// Settings and a restart that the server asks for in its answer to a measurement:
//   {"config":{"id":"23","interval_s":600},"restart":{"id":"24"}}
// Every request has an id and is carried out once. The ids are stored, so that a repeated request
// neither undoes a later change on the device itself nor restarts it again. Pure C++.
class PortalConfig {
 public:
  enum class Action : uint8_t { None, Apply, Restart };

  // Between two requests, and between a start and a restart: a server that keeps inventing new ids
  // cannot wear out the flash or keep the device in a restart loop.
  static constexpr uint32_t kMinGapSec = 300;
  static constexpr size_t kMaxIdLen = 32;

  // `verified`: the answer came over HTTPS with a valid certificate. With Apply, `settings` holds
  // the new settings; the caller stores them and calls applied() or failed().
  Action onAnswer(const std::string& body, bool verified, uint32_t uptimeSec, PortalSettings& settings);
  void applied(uint32_t uptimeSec);
  void failed(const char* error);
  // Call and store right before the restart
  void restarting() { restartId_ = pendingRestartId_; }

  std::string serialize() const;
  void restore(const std::string& json);

  const char* status() const;  // "ready", "applied" or "rejected"
  const std::string& id() const { return id_; }
  const std::string& error() const { return error_; }    // Fixed codes, see docs/portal-koppeling.md
  const std::string& detail() const { return detail_; }  // Name of the refused field
  const std::string& restartId() const { return restartId_; }

 private:
  Action reject(const char* error, const char* field);

  std::string id_;
  std::string error_;
  std::string detail_;
  std::string restartId_;
  std::string pendingRestartId_;
  uint32_t appliedAtSec_ = 0;
  bool appliedNow_ = false;  // appliedAtSec_ is valid
};

}  // namespace otn
