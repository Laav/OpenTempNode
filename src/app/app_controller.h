#pragma once

#include <cstdint>
#include <string>

#include "app/serial_cmd.h"
#include "config/config_store.h"
#include "diagnostics/diag_log.h"
#include "network/network_manager.h"
#include "sensors/temp_service.h"
#include "telemetry/telemetry_client.h"
#include "web/web_server_app.h"

namespace otn {

class AppController {
 public:
  AppController();
  void begin();
  void loop();

 private:
  SendAttemptResult performMeasurementAndMaybeSend(bool forceSend);
  __attribute__((noinline)) void writePreTxSnapshot(const DeviceConfig& cfg,
                                                    const std::string& deviceId,
                                                    uint32_t heapBefore);
  __attribute__((noinline)) void logTxDiag(const HttpResponse& res, uint32_t txDurMs,
                                           uint32_t heapBefore, uint32_t minContFree);
  void applyRuntimeConfig();
  void checkEsp32OtaHealth();
  void resetLoopStats();
  void sampleHeapWatermarks();
  void maybeCheckForUpdate();
  void pollSerialCommands();
  OtaUpdateInfo runUpdateCheck();

  DiagLog diag_;
  ConfigStore configStore_;
  NetworkManager network_;
  TempService tempService_;
  TelemetryClient telemetry_;
  WebServerApp web_;

  OtaUpdateInfo otaInfo_;
  uint32_t nextOtaCheckEpoch_ = 0;
  uint32_t nextOtaCheckMs_ = 0;

  bool pendingTestSend_ = false;
  bool testSendHasResult_ = false;
  SendAttemptResult lastTestSendResult_;

  uint32_t lastIntervalStartMs_ = 0;
  uint32_t nextSendMs_ = 0;
  uint32_t lastLoopStartUs_ = 0;
  uint32_t loopSamples_ = 0;
  uint32_t minLoopMicros_ = 0xFFFFFFFFUL;
  uint32_t maxLoopMicros_ = 0;
  SerialCommandReader serialCmd_;
#if defined(OTN_TARGET_ESP32S3)
  SerialCommandReader serialCmdUart0_;
#endif
  bool initialReadDone_ = false;
  bool otaPendingVerify_ = false;
  uint32_t bootMs_ = 0;
  uint32_t lastHeapSampleMs_ = 0;
  uint32_t minFreeHeap_ = 0xFFFFFFFFUL;
  uint32_t minMaxAlloc_ = 0xFFFFFFFFUL;
};

}  // namespace otn
