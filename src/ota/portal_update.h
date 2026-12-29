#pragma once

#include <cstdint>
#include <string>

namespace otn {
namespace ota {

// Keeps track of an update that the server asks for in its answer to a measurement:
//   {"update":{"version":"OTN-2.0.1","id":"17"}}
// The server only names a version. Where the firmware comes from and whether it is genuine is
// decided by the signed manifest of the update channel configured on the device.
//
// The state is stored before every attempt and before the restart, so that an update that crashes the
// device is not tried forever and the result can be reported afterwards. Pure C++.
class PortalUpdate {
 public:
  enum class State : uint8_t {
    Ready = 0,    // Nothing asked for yet
    Downloading,  // Only seen after an unexpected restart
    Retrying,     // The last attempt failed; the next one follows while the server keeps asking
    Installing,   // Written; the new version has not proven itself yet
    Installed,
    Failed,
    RolledBack,   // The device came back with the previous version
  };

  static constexpr uint8_t kMaxAttempts = 3;
  static constexpr uint32_t kRetrySec = 3600;
  static constexpr size_t kMaxVersionLen = 32;
  static constexpr size_t kMaxIdLen = 32;
  static constexpr size_t kMaxDetailLen = 80;

  // Handles the answer to a measurement. `verified`: it came over HTTPS with a valid certificate.
  void onAnswer(const std::string& body, bool verified, const std::string& current, uint32_t nowSec);
  bool due() const { return due_; }  // An attempt may start now
  void cancel() { due_ = false; }

  void begin();
  void failed(const char* error, const std::string& detail, uint32_t nowSec);
  void written();
  void confirmed();  // The new version works

  std::string serialize() const;
  // After a restart. `pendingVerify`: the running version still has to pass its health check.
  void restore(const std::string& json, const std::string& current, bool pendingVerify);

  State state() const { return state_; }
  const std::string& version() const { return version_; }
  const std::string& id() const { return id_; }
  const std::string& error() const { return error_; }
  const std::string& detail() const { return detail_; }

 private:
  void refuse(const char* error);

  State state_ = State::Ready;
  std::string version_;
  std::string id_;      // Optional; a new one makes the same version a new request
  std::string error_;   // Fixed codes, see docs/portal-koppeling.md
  std::string detail_;  // For people
  uint8_t attempts_ = 0;
  uint32_t retryAtSec_ = 0;
  bool due_ = false;
};

// Letters, digits, dot, hyphen and underscore only; empty is allowed
bool isPlainToken(const std::string& s, size_t maxLen);

const char* portalUpdateStateName(PortalUpdate::State state);

}  // namespace ota
}  // namespace otn
