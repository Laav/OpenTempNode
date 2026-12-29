#pragma once

#include <ArduinoJson.h>
#include <functional>
#include <memory>
#include <string>

#if defined(OTN_TARGET_ESP8266)
#include <ESP8266WebServer.h>
using PlatformWebServer = ESP8266WebServer;
#else
#include <WebServer.h>
using PlatformWebServer = WebServer;
#endif

#include "config/config_store.h"
#include "diagnostics/diag_log.h"
#include "network/network_manager.h"
#include "ota/fw_image_check.h"
#include "ota/ota_signature.h"
#include "security/http_auth.h"
#include "security/login_guard.h"
#include "sensors/limit_guard.h"
#include "sensors/temp_service.h"
#include "telemetry/telemetry_client.h"

namespace otn {

struct SendAttemptResult {
  bool ok = false;
  int httpStatus = 0;
  std::string message;
};

struct TestSendStatus {
  bool pending = false;
  bool hasResult = false;
  SendAttemptResult result;
};

struct OtaUpdateInfo {
  bool checkSucceeded = false;
  bool updateAvailable = false;
  std::string latestVersion;
  std::string channel;
  std::string downloadUrl;
  std::string sha256Hex;
  uint32_t sizeBytes = 0;
  std::string message;
  uint32_t lastCheckEpoch = 0;

  // The manifest offers a build for this hardware
  bool installable() const {
    return downloadUrl.rfind("https://", 0) == 0 && ota::isValidSha256Hex(sha256Hex);
  }
};

// Planning, buffer and update state shown on the status page
struct RuntimeInfo {
  uint32_t nextMeasurementSec = 0;
  uint32_t missedMeasurements = 0;
  bool sending = false;
  bool sendsInBackground = false;  // False: the web interface waits during a request
  uint32_t bufferCount = 0;
  uint32_t bufferCapacity = 0;
  uint32_t bufferDropped = 0;
  uint32_t bufferWithoutTime = 0;
  LimitGuard::State limitState = LimitGuard::State::Ok;
  bool otaPendingVerify = false;
  bool otaRolledBack = false;
};

class WebServerApp {
 public:
  using ActionCallback = std::function<void()>;
  using RequestTestSendCallback = std::function<bool()>;
  using TestSendStatusProvider = std::function<TestSendStatus()>;
  using OtaCheckCallback = std::function<OtaUpdateInfo()>;
  using OtaInstallCallback = std::function<bool(const OtaUpdateInfo&, std::string& outError)>;
  using OtaInfoProvider = std::function<OtaUpdateInfo()>;
  using RuntimeInfoProvider = std::function<RuntimeInfo()>;
  using HistoryProvider = std::function<std::string()>;
  using HeapWatermarkProvider = std::function<void(uint32_t&, uint32_t&)>;

  WebServerApp(ConfigStore& configStore, NetworkManager& network, TempService& tempService,
               TelemetryClient& telemetry, DiagLog& diag);

  void begin();
  void loop();

  void setOnConfigChanged(ActionCallback cb) { onConfigChanged_ = cb; }
  void setOnManualRead(ActionCallback cb) { onManualRead_ = cb; }
  void setOnRequestTestSend(RequestTestSendCallback cb) { onRequestTestSend_ = cb; }
  void setTestSendStatusProvider(TestSendStatusProvider cb) { testSendStatusProvider_ = cb; }
  void setOnOtaCheck(OtaCheckCallback cb) { onOtaCheck_ = cb; }
  // Installs a checked update; the restart is up to the caller
  void setOnOtaInstall(OtaInstallCallback cb) { onOtaInstall_ = cb; }
  void setOtaInfoProvider(OtaInfoProvider cb) { otaInfoProvider_ = cb; }
  // Called right before a planned restart, except after a factory reset
  void setOnBeforeRestart(ActionCallback cb) { onBeforeRestart_ = cb; }
  void setRuntimeInfoProvider(RuntimeInfoProvider cb) { runtimeInfoProvider_ = cb; }
  // Flashes the LED on the board; false when its pin belongs to the sensor
  void setOnFindBoard(RequestTestSendCallback cb) { onFindBoard_ = cb; }
  void setHistoryProvider(HistoryProvider cb) { historyProvider_ = cb; }
  void setHeapWatermarkProvider(HeapWatermarkProvider cb) { heapWatermarkProvider_ = cb; }

  // True once an administrator has logged in since boot
  bool adminSeen() const { return adminSeen_; }
  bool restartPending() const { return pendingReboot_; }
  // Tested WiFi settings were stored, or could not be stored.
  void onWifiStored(bool ok) { wifiStoreFailed_ = !ok; }

 private:
  bool needsInitialSetup() const;
  bool requireConfiguredAndAuth();
  bool checkAuth();
  // Checks the credentials without sending a response. Call once per request: every digest counter
  // is only accepted once.
  bool authenticateRequest();
  void sendAuthFailure();
  uint32_t clientIp();
  bool isViaHotspot();
  // Blocks DNS rebinding while there is no password yet that would protect the device.
  bool requireOwnHostDuringSetup();
  void sendToPortal();
  // One TLS connection at a time: answers 409 while a measurement is being sent.
  bool requireIdleNetwork();
  // Stores new settings. Changed WiFi settings are tried first when there is a network to return to.
  bool storeConfig(DeviceConfig& candidate, bool forceWifi, std::string& outError);
  void applyStoredConfig();
  void sendStored(const std::string& message);
  bool checkSameOrigin();
  bool writeOtaImage(const uint8_t* data, size_t len);
  void finishOtaUpload();
  void abortActiveOta();
  void scheduleRestart();
  void sendJson(int code, const std::string& json);
  void sendMessage(int code, bool ok, const std::string& msg);
  void registerRoutes();

  void handleIndex();
  void handlePortal();
  void handleNotFound();
  void handleGetSetupStatus();
  void handlePostSetup();
  void handleGetStatus();
  void handleGetReading();
  void handleGetHistory();
  void addWifiDetails(JsonDocument& doc);
  void handleGetConfig();
  void handlePostConfig();
  void handleExportConfig();
  void handleImportConfig();
  void handleWifiScan();
  void handleManualRead();
  void handleTestSend();
  void handleFindBoard();
  void handleGetTestSendStatus();
  void handleReboot();
  void handleFactoryReset();
  void handleOtaCheck();
  void handleOtaInstall();
  void handleOtaUploadResult();
  void handleOtaUploadChunk();

  PlatformWebServer server_{80};
  ConfigStore& configStore_;
  NetworkManager& network_;
  TempService& tempService_;
  TelemetryClient& telemetry_;
  DiagLog& diag_;

  ActionCallback onConfigChanged_;
  ActionCallback onManualRead_;
  RequestTestSendCallback onRequestTestSend_;
  RequestTestSendCallback onFindBoard_;
  TestSendStatusProvider testSendStatusProvider_;
  OtaCheckCallback onOtaCheck_;
  OtaInstallCallback onOtaInstall_;
  OtaInfoProvider otaInfoProvider_;
  HeapWatermarkProvider heapWatermarkProvider_;
  ActionCallback onBeforeRestart_;
  RuntimeInfoProvider runtimeInfoProvider_;
  HistoryProvider historyProvider_;

  bool pendingReboot_ = false;
  uint32_t rebootAtMs_ = 0;
  enum class WifiChange : uint8_t { None, Test, Replace };
  WifiChange wifiChange_ = WifiChange::None;
  std::string newWifiSsid_;
  std::string newWifiPassword_;
  bool wifiStoreFailed_ = false;
  bool scanStartedByList_ = false;
  bool pendingConfigApply_ = false;
  uint32_t applyConfigAtMs_ = 0;
  security::HttpAuthenticator authenticator_;
  security::HttpAuthResult authResult_ = security::HttpAuthResult::Missing;
  bool adminSeen_ = false;
  security::LoginGuard loginGuard_;
  bool otaAuthorized_ = false;
  bool otaOk_ = false;
  bool otaStarted_ = false;
  bool otaHeaderChecked_ = false;
  size_t otaHeaderLen_ = 0;
  uint8_t otaHeaderBuf_[ota::kFwHeaderCheckBytes] = {};
  uint32_t otaMaxImageBytes_ = 0;
  std::unique_ptr<ota::FirmwareTrailerSplitter> otaSplitter_;  // Only allocated during an upload
  std::string otaError_;
};

}  // namespace otn
