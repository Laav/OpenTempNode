#pragma once
// Host stand-in for the few Arduino functions used by AppController (see test_app_simulation).
#include <cstddef>
#include <cstdint>

uint32_t millis();
uint32_t micros();
void delay(uint32_t ms);

struct FakeSerial {
  void begin(unsigned long) {}
  int available() { return 0; }
  int read() { return -1; }
  void println(const char*) {}
  void print(const char*) {}
  template <typename... Args>
  void printf(const char*, Args...) {}
};
extern FakeSerial Serial;
