#include "security/login_guard.h"

namespace otn {
namespace security {

namespace {

uint32_t remainingSec(uint32_t startMs, uint32_t durationMs, uint32_t nowMs) {
  const uint32_t elapsed = nowMs - startMs;
  return elapsed < durationMs ? (durationMs - elapsed + 999) / 1000 : 0;
}

}  // namespace

const LoginGuard::Client* LoginGuard::find(uint32_t ip) const {
  for (const Client& c : clients_) {
    if (c.ip == ip && ip != 0) return &c;
  }
  return nullptr;
}

LoginGuard::Client& LoginGuard::claim(uint32_t ip, uint32_t nowMs) {
  if (const Client* c = find(ip)) return const_cast<Client&>(*c);
  // A free place, else the stranger that was quiet longest, else the oldest known address
  Client* slot = &clients_[0];
  for (Client& c : clients_) {
    if (c.ip == 0) {
      slot = &c;
      break;
    }
    if (c.known != slot->known ? slot->known : nowMs - c.lastMs > nowMs - slot->lastMs) slot = &c;
  }
  *slot = Client{};
  slot->ip = ip;
  return *slot;
}

uint32_t LoginGuard::retryAfterSec(uint32_t ip, uint32_t nowMs) const {
  const Client* c = find(ip);
  if (c && c->lockMs > 0) {
    const uint32_t sec = remainingSec(c->lastMs, c->lockMs, nowMs);
    if (sec > 0) return sec;
  }
  if (globalLock_ && !(c && c->known)) return remainingSec(globalLockStartMs_, kGlobalLockMs, nowMs);
  return 0;
}

uint32_t LoginGuard::fail(uint32_t ip, uint32_t nowMs) {
  Client& c = claim(ip, nowMs);
  if (c.fails > 0 && nowMs - c.lastMs > kForgetMs) c.fails = 0;
  if (c.fails < 255) ++c.fails;
  c.lastMs = nowMs;
  c.lockMs = c.fails < 5 ? 0 : c.fails == 5 ? 15000 : c.fails == 6 ? 30000 : c.fails == 7 ? 60000 : 300000;

  if (windowFails_ == 0 || nowMs - windowStartMs_ > kGlobalWindowMs) {
    windowStartMs_ = nowMs;
    windowFails_ = 0;
  }
  if (++windowFails_ >= kGlobalLimit) {
    windowFails_ = 0;
    globalLock_ = true;
    globalLockStartMs_ = nowMs;
  }
  return retryAfterSec(ip, nowMs);
}

void LoginGuard::success(uint32_t ip, uint32_t nowMs) {
  Client& c = claim(ip, nowMs);
  c.fails = 0;
  c.lockMs = 0;
  c.lastMs = nowMs;
  c.known = true;
  // Also keeps the comparison with an old lock valid across the millis() rollover
  if (globalLock_ && nowMs - globalLockStartMs_ >= kGlobalLockMs) globalLock_ = false;
}

}  // namespace security
}  // namespace otn
