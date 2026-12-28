#pragma once

#include <cstdint>
#include <memory>

#include "hal/hal_interfaces.h"

#if defined(OTN_TARGET_ESP32)
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace otn {

// Runs one HTTP POST at a time.
//
// ESP32 / ESP32-S3: on a separate FreeRTOS task, so measuring and the web interface continue while
// DNS, TLS or a slow server takes its time. The task only sees its own HttpRequest/HttpResponse;
// all other state stays in the main loop. ESP8266 has one core and no spare RAM for a second TLS
// stack, so there start() blocks and the response is ready right away.
class HttpWorker {
 public:
  bool busy() const { return request_ != nullptr; }
  // Creates the task while memory is still plentiful. False when that failed: requests then run in
  // the main loop, and every start() tries again to create the task.
  bool begin();
  // Whether requests run beside the main loop right now
  bool isAsync() const;
  uint32_t busySinceMs() const { return startMs_; }

  // Takes ownership of the request. Must not be called while busy().
  void start(std::unique_ptr<HttpRequest> request);
  // Returns the response once it is ready (exactly once per request), otherwise nullptr.
  std::unique_ptr<HttpResponse> poll();

 private:
  std::unique_ptr<HttpRequest> request_;
  std::unique_ptr<HttpResponse> response_;
  uint32_t startMs_ = 0;
#if defined(OTN_TARGET_ESP32)
  bool ensureTask();
  static void taskMain(void* self);
  TaskHandle_t task_ = nullptr;
  std::atomic<bool> done_{false};
#endif
};

}  // namespace otn
