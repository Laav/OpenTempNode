#pragma once
// Host stand-in with the Print/Stream contract of the ESP8266 Arduino core 3.1.2.
#include <cstddef>
#include <cstdint>

class Stream {
 public:
  virtual ~Stream() = default;
  virtual size_t write(uint8_t b) = 0;
  virtual size_t write(const uint8_t* data, size_t len) = 0;
  virtual int availableForWrite() { return 0; }
  virtual bool outputCanTimeout() { return true; }
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
};
