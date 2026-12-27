#include "diagnostics/diag_log.h"

#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include <time.h>

#include "app/uptime_clock.h"

namespace otn {

void DiagLog::add(LogLevel level, const char* msg) {
  LogEntry& e = entries_[head_];
  e.uptimeSec = uptime::nowSeconds32();
  time_t now = time(nullptr);
  e.epochSec = (static_cast<uint32_t>(now) >= defaults::kMinValidEpoch)
                   ? static_cast<uint32_t>(now)
                   : 0;
  e.level = level;
  if (msg) {
    std::strncpy(e.message, msg, sizeof(e.message) - 1);
    e.message[sizeof(e.message) - 1] = '\0';
  } else {
    e.message[0] = '\0';
  }

  if (level == LogLevel::Error) {
    lastErrorEntry_ = e;
    hasLastError_ = true;
  }

  head_ = (head_ + 1) % defaults::kDiagLogCapacity;
  if (count_ < defaults::kDiagLogCapacity) {
    ++count_;
  }

  const char* lvl = (level == LogLevel::Error) ? "ERR" : (level == LogLevel::Warn ? "WRN" : "INF");
  Serial.printf("[%lu][%s] %s\n", static_cast<unsigned long>(e.uptimeSec), lvl, e.message);
}

void DiagLog::add(LogLevel level, const std::string& msg) {
  add(level, msg.c_str());
}

bool DiagLog::get(size_t index, LogEntry& out) const {
  if (index >= count_) return false;
  const size_t oldest = (count_ == defaults::kDiagLogCapacity) ? head_ : 0;
  const size_t pos = (oldest + index) % defaults::kDiagLogCapacity;
  out = entries_[pos];
  return true;
}

const LogEntry* DiagLog::lastError() const {
  return hasLastError_ ? &lastErrorEntry_ : nullptr;
}

}  // namespace otn
