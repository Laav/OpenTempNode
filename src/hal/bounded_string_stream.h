#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include <Stream.h>

namespace otn {
namespace hal {

// Collects an HTTP response body in a string of at most maxBytes.
//
// The ESP8266 core only copies data to a stream that reports free space: availableForWrite() is 0 by
// default, and HTTPClient then waits for its complete time-out and delivers an empty body.
class BoundedStringStream : public Stream {
 public:
  BoundedStringStream(std::string& target, size_t maxBytes, bool failOnOverflow)
      : target_(target), maxBytes_(maxBytes), failOnOverflow_(failOnOverflow) {}

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }

  int availableForWrite() override { return failed() ? 0 : 1024; }
#if !defined(OTN_TARGET_ESP32)
  // ESP8266 core: stop right away instead of waiting for free space after an overflow.
  bool outputCanTimeout() override { return false; }
#endif

  size_t write(uint8_t b) override { return write(&b, 1); }

  size_t write(const uint8_t* data, size_t len) override {
    if (!data || len == 0 || failed()) return 0;
    if (target_.size() + len > maxBytes_) {
      overflowed_ = true;
      if (failOnOverflow_) {
        target_.clear();
        return 0;
      }
      target_.append(reinterpret_cast<const char*>(data), maxBytes_ - target_.size());
      return len;  // Accept the rest silently when only a preview of the body is needed
    }
    target_.append(reinterpret_cast<const char*>(data), len);
    return len;
  }

  bool failed() const { return overflowed_ && failOnOverflow_; }

 private:
  std::string& target_;
  size_t maxBytes_;
  bool failOnOverflow_;
  bool overflowed_ = false;
};

}  // namespace hal
}  // namespace otn
