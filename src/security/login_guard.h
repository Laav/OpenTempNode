#pragma once

#include <cstddef>
#include <cstdint>

namespace otn {
namespace security {

// Slows down password guessing without letting one client lock everybody else out.
//  - Every address has its own failure count and waiting time.
//  - Many failures from many addresses together also block unknown addresses for a while. An address
//    that logged in before keeps access, and a single address can never cause this.
class LoginGuard {
 public:
  // Seconds until this client may try again; 0 = now.
  uint32_t retryAfterSec(uint32_t ip, uint32_t nowMs) const;
  // Returns the waiting time that starts now, or 0.
  uint32_t fail(uint32_t ip, uint32_t nowMs);
  void success(uint32_t ip, uint32_t nowMs);

 private:
  static constexpr size_t kClients = 8;
  static constexpr uint32_t kForgetMs = 3600000;      // Forget failures after an hour of rest
  static constexpr uint32_t kGlobalWindowMs = 600000;
  static constexpr uint8_t kGlobalLimit = 20;
  static constexpr uint32_t kGlobalLockMs = 60000;

  struct Client {
    uint32_t ip = 0;  // 0 = free
    uint32_t lastMs = 0;
    uint32_t lockMs = 0;  // Counted from lastMs
    uint8_t fails = 0;
    bool known = false;   // Logged in since boot
  };

  const Client* find(uint32_t ip) const;
  Client& claim(uint32_t ip, uint32_t nowMs);

  Client clients_[kClients];
  uint32_t windowStartMs_ = 0;
  uint32_t globalLockStartMs_ = 0;
  uint8_t windowFails_ = 0;
  bool globalLock_ = false;
};

}  // namespace security
}  // namespace otn
