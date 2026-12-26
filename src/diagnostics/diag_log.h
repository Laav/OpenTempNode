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
  LogLevel level = LogLevel::Info;
  char message[defaults::kDiagLogLineMaxLen] = {};
};

// Fixed-size ring buffer: zero heap allocations during logging.
class DiagLog {
 public:
  void add(LogLevel level, const char* msg);
  void add(LogLevel level, const std::string& msg);
  size_t count() const { return count_; }
  // Returns entry in chronological order (0 = oldest).
  bool get(size_t index, LogEntry& out) const;
  const LogEntry* lastError() const;

 private:
  LogEntry entries_[defaults::kDiagLogCapacity] = {};
  size_t head_ = 0;
  size_t count_ = 0;
  bool hasLastError_ = false;
  LogEntry lastErrorEntry_ = {};
};

}  // namespace otn
