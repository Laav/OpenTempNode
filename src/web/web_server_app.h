#pragma once

#include <functional>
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
#include "sensors/temp_service.h"
#include "telemetry/telemetry_client.h"

namespace otn {

class WebServerApp {
 public:
  using ActionCallback = std::function<void()>;

  WebServerApp(ConfigStore& configStore, NetworkManager& network, TempService& tempService,
               TelemetryClient& telemetry, DiagLog& diag);

  void begin();
  void loop();

  void setOnConfigChanged(ActionCallback cb) { onConfigChanged_ = cb; }
  void setOnManualRead(ActionCallback cb) { onManualRead_ = cb; }
  void setOnTestSend(ActionCallback cb) { onTestSend_ = cb; }

 private:
  bool checkAuth();
  bool checkSameOrigin();
  void sendJson(int code, const std::string& json);
  void sendMessage(int code, bool ok, const std::string& msg);
  void registerRoutes();

  void handleIndex();
  void handleGetStatus();
  void handleGetConfig();
  void handlePostConfig();
  void handleWifiScan();
  void handleManualRead();
  void handleTestSend();
  void handleReboot();
  void handleFactoryReset();
  void handleOtaCheck();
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
  ActionCallback onTestSend_;

  bool pendingReboot_ = false;
  uint32_t rebootAtMs_ = 0;
  bool otaOk_ = false;
  std::string otaError_;
};

}  // namespace otn
