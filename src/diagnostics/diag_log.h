#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "default_config.h"

namespace otn {

enum class LogLevel : uint8_t {
  Info = 0,
  Warn = 1,
  Error = 2,
};

struct LogEntry {
  uint32_t uptimeSec = 0;
  uint32_t epochSec = 0;  // 0 if NTP not synced
  uint16_t repeats = 0;   // How often the same message came before
  LogLevel level = LogLevel::Info;
  char message[defaults::kDiagLogLineMaxLen] = {};
};

// Fixed-size ring buffer: zero heap allocations during logging. A message that is still in the buffer
// moves to the end with a counter, so that a fault that keeps returning cannot push out the rest.
class DiagLog {
 public:
  void add(LogLevel level, const char* msg);
  void add(LogLevel level, const std::string& msg);
  size_t count() const { return count_; }
  // Returns entry in chronological order (0 = oldest).
  bool get(size_t index, LogEntry& out) const;
  const LogEntry* lastError() const;

 private:
  LogEntry& at(size_t index) { return entries_[(oldest() + index) % defaults::kDiagLogCapacity]; }
  size_t oldest() const {
    return (head_ + defaults::kDiagLogCapacity - count_) % defaults::kDiagLogCapacity;
  }
  uint16_t takeRepeats(LogLevel level, const char* message);

  LogEntry entries_[defaults::kDiagLogCapacity] = {};
  size_t head_ = 0;
  size_t count_ = 0;
  bool hasLastError_ = false;
  LogEntry lastErrorEntry_ = {};
};

}  // namespace otn
