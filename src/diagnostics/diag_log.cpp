#include "diagnostics/diag_log.h"

#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include <time.h>

#include "app/uptime_clock.h"

namespace otn {

// Removes an earlier entry with the same text and returns its count for the new one.
uint16_t DiagLog::takeRepeats(LogLevel level, const char* message) {
  for (size_t i = 0; i < count_; ++i) {
    const LogEntry& e = at(i);
    if (e.level != level || std::strncmp(e.message, message, sizeof(e.message) - 1) != 0) continue;
    const uint16_t repeats = e.repeats < 0xFFFF ? e.repeats + 1 : e.repeats;
    for (size_t j = i; j + 1 < count_; ++j) at(j) = at(j + 1);
    // Free the newest place; the entries keep their order around the ring.
    head_ = (head_ + defaults::kDiagLogCapacity - 1) % defaults::kDiagLogCapacity;
    --count_;
    return repeats;
  }
  return 0;
}

void DiagLog::add(LogLevel level, const char* msg) {
  const uint16_t repeats = takeRepeats(level, msg ? msg : "");
  LogEntry& e = entries_[head_];
  e.uptimeSec = uptime::nowSeconds32();
  time_t now = time(nullptr);
  e.epochSec = (static_cast<uint32_t>(now) >= defaults::kMinValidEpoch)
                   ? static_cast<uint32_t>(now)
                   : 0;
  e.level = level;
  e.repeats = repeats;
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
  out = entries_[(oldest() + index) % defaults::kDiagLogCapacity];
  return true;
}

const LogEntry* DiagLog::lastError() const {
  return hasLastError_ ? &lastErrorEntry_ : nullptr;
}

}  // namespace otn
