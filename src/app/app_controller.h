#pragma once

#include <cstdint>
#include <string>

#include "app/interval_scheduler.h"
#include "app/portal_config.h"
#include "app/serial_cmd.h"
#include "app/status_led.h"
#include "config/config_store.h"
#include "diagnostics/diag_log.h"
#include "network/network_manager.h"
#include "ota/portal_update.h"
#include "sensors/reading_history.h"
#include "sensors/temp_service.h"
#include "telemetry/http_worker.h"
#include "telemetry/telemetry_buffer.h"
#include "telemetry/telemetry_client.h"
#include "web/web_server_app.h"

namespace otn {

class AppController {
 public:
  AppController();
  void begin();
  void loop();

 private:
  // Status: a sign of life without a measurement, while the sensor fails
  enum class TxKind : uint8_t { Live, Test, Backlog, Status };

  // Measuring: runs on its own fixed schedule, independent of the network.
  bool readSensor();
  bool measure(std::string& outError);
  void runScheduledMeasurement();
  void queueLiveSample();

  // Sending: at most one request at a time; the newest measurement goes before the backlog.
  void sendNext();
  void startRequest(TxKind kind, const TelemetrySample& sample);
  void pollTransfer();
  void finishTransfer(HttpResponse& res);
  void finishTestSend(const SendAttemptResult& result);
  void finishObsoleteTransfer(const HttpResponse& res);
  void requeueInFlightSample();
  void keepForLater(const TelemetrySample& sample);

  // Offline buffer
  bool radioReserved() const;
  void onWifiAccepted(const std::string& ssid, const std::string& password);
  void ensureApPassword();
  void applyBufferConfig();
  void restoreBuffer();
  void persistBuffer();
  void restoreHistory();
  void persistHistory();
  void restartControlled(const std::string& reason, LogLevel level = LogLevel::Error);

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
  bool installUpdate(const OtaUpdateInfo& info, std::string& outError);
  void addReports(CompatMeasurement& m) const;

  // Settings and restart requested by the server
  void handlePortalAnswer(const HttpResponse& res);
  bool storePortalConfig();
  void maybeRestartForPortal();

  void updateLed();
  bool findBoard();

  // Update requested by the server
  uint8_t serverAccepts() const;
#if OTN_PORTAL_UPDATES
  void maybeInstallPortalUpdate();
  bool storePortalUpdate();
  bool portalUpdateDue() const { return portalUpdate_.due(); }
#else
  bool portalUpdateDue() const { return false; }
#endif

  DiagLog diag_;
  ConfigStore configStore_;
  NetworkManager network_;
  TempService tempService_;
  TelemetryClient telemetry_;
  WebServerApp web_;

  OtaUpdateInfo otaInfo_;
  uint32_t nextOtaCheckEpoch_ = 0;
  uint32_t nextOtaCheckMs_ = 0;
#if OTN_PORTAL_UPDATES
  ota::PortalUpdate portalUpdate_;
#endif
  PortalConfig portalConfig_;
  bool portalRestartDue_ = false;

  StatusLed led_;
  uint8_t ledPin_ = 0;
  bool ledActive_ = false;  // ledPin_ is in use as an output
  bool ledLit_ = false;

  bool pendingTestSend_ = false;
  bool testSendHasResult_ = false;
  SendAttemptResult lastTestSendResult_;

  IntervalScheduler schedule_;
  TelemetryBuffer buffer_;
  ReadingHistory history_;
  bool historyOnFlash_ = false;  // Saved before the restart; waits for the clock
  HttpWorker http_;

  // Newest measurement that still has to be sent
  bool livePending_ = false;
  TelemetrySample live_;
  uint32_t liveTakenMs_ = 0;
  uint32_t nextLiveMs_ = 0;
  uint32_t nextBacklogMs_ = 0;

  bool statusPending_ = false;
  bool statusQueued_ = false;  // lastStatusMs_ is valid
  uint32_t lastStatusMs_ = 0;

  // Request handed to http_
  TxKind txKind_ = TxKind::Live;
  TelemetrySample txSample_;
  uint32_t txTakenMs_ = 0;
  uint32_t txBufferSeq_ = 0;
  uint32_t txHeapBefore_ = 0;
  bool txSampleObsolete_ = false;  // Device id changed while the request was running

  bool txSettingsObsolete_ = false;  // Server or credentials changed while the request was running

  std::string apiFingerprint_;
  std::string activeDeviceId_;
  bool wifiMissingLogged_ = false;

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
  bool otaRolledBack_ = false;
  uint32_t bootMs_ = 0;
  uint32_t lastHeapSampleMs_ = 0;
  uint32_t minFreeHeap_ = 0xFFFFFFFFUL;
  uint32_t minMaxAlloc_ = 0xFFFFFFFFUL;
};

}  // namespace otn
