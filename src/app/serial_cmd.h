#pragma once

#include <cstddef>
#include <string>

namespace otn {

// Non-blocking line collector for USB serial commands (zero heap allocations).
class SerialCommandReader {
 public:
  // Feeds one received byte. Returns true when a complete line equals "OTN?AP".
  bool feedByte(char c);
  void reset();

 private:
  static constexpr size_t kMaxLineLen = 32;
  char buf_[kMaxLineLen + 1] = {};
  size_t len_ = 0;
  bool overflow_ = false;
};

// Formats the single-line JSON response emitted over USB serial:
//   OTN:AP {"ssid":"...","password":"...","url":"http://192.168.4.1/","fw":"..."}
std::string formatApInfoSerialLine(const std::string& ssid,
                                   const std::string& password,
                                   const std::string& fwVersion);

}  // namespace otn
