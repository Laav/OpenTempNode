#pragma once

#include <cstdint>

namespace otn {
namespace ota {

enum class OtaHealthDecision : uint8_t { Wait = 0, Confirm = 1, Reject = 2 };

struct OtaHealthInput {
  uint32_t elapsedMs = 0;       // Since boot
  bool storageOk = false;       // LittleFS mounted
  bool heapOk = false;          // Largest free block still fits a TLS session
  bool wifiConfigured = false;
  bool wifiConnected = false;
  bool adminSeen = false;       // Administrator logged in to the web interface since boot
};

constexpr uint32_t kOtaConfirmAfterMs = 60000UL;
constexpr uint32_t kOtaRejectAfterMs = 300000UL;

// Decides whether freshly installed ESP32 firmware may replace the previous version for good.
// Crashes, watchdog resets and power loss before Confirm make the bootloader roll back by itself.
// A login proves that the device can be managed, so an update installed through the hotspot while
// the WiFi network is down is not rolled back. Sensor and API failures never cause a rollback.
inline OtaHealthDecision evaluateOtaHealth(const OtaHealthInput& in) {
  const bool reachable = in.wifiConnected || !in.wifiConfigured || in.adminSeen;
  if (in.storageOk && in.heapOk && reachable) {
    return in.elapsedMs >= kOtaConfirmAfterMs ? OtaHealthDecision::Confirm : OtaHealthDecision::Wait;
  }
  return in.elapsedMs >= kOtaRejectAfterMs ? OtaHealthDecision::Reject : OtaHealthDecision::Wait;
}

}  // namespace ota
}  // namespace otn
