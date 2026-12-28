#include "telemetry/http_worker.h"

#include <Arduino.h>

namespace otn {

#if defined(OTN_TARGET_ESP32)

namespace {
constexpr uint32_t kWorkerStackBytes = 12288;  // TLS handshake with certificate validation
constexpr BaseType_t kWorkerCore = 0;          // The Arduino loop runs on core 1
}  // namespace

bool HttpWorker::isAsync() const { return task_ != nullptr; }

bool HttpWorker::begin() { return ensureTask(); }

bool HttpWorker::ensureTask() {
  if (!task_ && xTaskCreatePinnedToCore(taskMain, "otn_http", kWorkerStackBytes, this, 1, &task_,
                                        kWorkerCore) != pdPASS) {
    task_ = nullptr;
  }
  return task_ != nullptr;
}

void HttpWorker::taskMain(void* self) {
  HttpWorker& w = *static_cast<HttpWorker*>(self);
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    *w.response_ = hal::httpPost(*w.request_);
    w.done_.store(true, std::memory_order_release);
  }
}

void HttpWorker::start(std::unique_ptr<HttpRequest> request) {
  request_ = std::move(request);
  response_.reset(new HttpResponse());
  startMs_ = millis();
  done_.store(false, std::memory_order_relaxed);
  if (ensureTask()) {
    xTaskNotifyGive(task_);
    return;
  }
  // Not enough memory for the task: send from the main loop rather than not at all.
  *response_ = hal::httpPost(*request_);
  done_.store(true, std::memory_order_relaxed);
}

std::unique_ptr<HttpResponse> HttpWorker::poll() {
  if (!request_ || !done_.load(std::memory_order_acquire)) return nullptr;
  request_.reset();
  return std::move(response_);
}

#else

bool HttpWorker::isAsync() const { return false; }

bool HttpWorker::begin() { return true; }

void HttpWorker::start(std::unique_ptr<HttpRequest> request) {
  request_ = std::move(request);
  startMs_ = millis();
  response_.reset(new HttpResponse(hal::httpPost(*request_)));
}

std::unique_ptr<HttpResponse> HttpWorker::poll() {
  if (!request_) return nullptr;
  request_.reset();
  return std::move(response_);
}

#endif

}  // namespace otn
