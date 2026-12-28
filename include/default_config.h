#pragma once

#include <cstddef>
#include <cstdint>

#ifndef OTN_DEFAULT_OW_PIN
#define OTN_DEFAULT_OW_PIN 13
#endif

#ifndef OTN_DEFAULT_SDA_PIN
#define OTN_DEFAULT_SDA_PIN 4
#endif

#ifndef OTN_DEFAULT_SCL_PIN
#define OTN_DEFAULT_SCL_PIN 5
#endif

namespace otn {
namespace defaults {

// No domains, server addresses, API paths, or API keys are hardcoded.
// Everything is configured via the local web interface and stored in LittleFS.
constexpr const char* kEmpty = "";
constexpr const char* kDefaultDeviceNamePrefix = "OpenTempNode";
constexpr const char* kDefaultApPrefix = "OpenTempNode-";
constexpr const char* kDefaultNtp1 = "ntppool.time.nl";
constexpr const char* kDefaultNtp2 = "time.cloudflare.com";
constexpr const char* kDefaultApiPath = "/api/ingest";
constexpr uint16_t kDefaultHttpPort = 80;
constexpr uint16_t kDefaultHttpsPort = 443;
constexpr uint32_t kDefaultIntervalSec = 900;     // 15 minutes
constexpr uint32_t kMinIntervalSec = 30;
constexpr uint32_t kMaxIntervalSec = 86400;       // 24 hours
constexpr uint16_t kDefaultTimeoutSec = 15;
constexpr uint16_t kMinTimeoutSec = 3;
constexpr uint16_t kMaxTimeoutSec = 60;
constexpr float kMinTempOffsetC = -10.0f;
constexpr float kMaxTempOffsetC = 10.0f;
constexpr float kMinHumOffsetPct = -20.0f;
constexpr float kMaxHumOffsetPct = 20.0f;
constexpr float kMinPresOffsetHpa = -50.0f;
constexpr float kMaxPresOffsetHpa = 50.0f;
constexpr uint16_t kConfigExportVersion = 1;
constexpr uint8_t kDefaultWifiTxPowerDbm = 0;  // 0 = default/max (ESP32/ESP32-S3 only)
constexpr uint8_t kDefaultOneWirePin = OTN_DEFAULT_OW_PIN;
constexpr uint8_t kDefaultSdaPin = OTN_DEFAULT_SDA_PIN;
constexpr uint8_t kDefaultSclPin = OTN_DEFAULT_SCL_PIN;

// Legacy Sensor.Community compatibility pin numbers sent in X-PIN header.
constexpr const char* kCompatXPin = "13";       // DS18B20
constexpr const char* kCompatXPinDht22 = "7";   // DHT22 / AM2302
constexpr const char* kCompatXPinBmp280 = "3";  // BMP280 / BMP180

// OTA update check defaults (check & notify only — never auto-install).
constexpr const char* kDefaultOtaManifestUrl = "https://laav.github.io/OpenTempNode/ota";
constexpr bool kDefaultOtaCheckEnabled = true;
constexpr uint8_t kDefaultOtaCheckDays = 21;
constexpr uint8_t kMinOtaCheckDays = 1;
constexpr uint8_t kMaxOtaCheckDays = 93;
constexpr const char* kDefaultOtaChannel = "stable";
constexpr bool kDefaultOtaReportHeader = false;

// WiFi recovery & AP portal behavior
constexpr uint32_t kWifiConnectTimeoutMs = 20000;
constexpr uint32_t kWifiRetryBaseMs = 10000;
constexpr uint32_t kWifiRetryMaxMs = 300000;      // 5 minutes
constexpr uint32_t kApClientRetryPauseCapMs = 300000;  // Pause STA retries while a user is on the AP (max 5 min)
constexpr uint32_t kApPortalIdleTimeoutMs = 0;    // 0 = keep AP active when unconfigured
constexpr uint8_t kMaxConsecutiveFailuresBeforeRestart = 24;

// Measurement & telemetry planning
constexpr uint32_t kSensorRetryMs = 30000;           // Extra attempt after a sensor error
constexpr uint32_t kMaxLiveSampleAgeSec = 10;        // Re-measure before sending without measured_at
constexpr uint32_t kHttpWorkerHangMs = 420000;       // Restart when one request never returns (7 min)

// Optional offline telemetry buffer (RAM ring, allocated only when enabled, 20 bytes each)
#if defined(OTN_TARGET_ESP32)
constexpr size_t kTelemetryBufferCapacity = 288;     // 72 hours at the default 15 minute interval
constexpr uint32_t kBacklogSpacingMs = 2000;
#elif defined(OTN_DISABLE_OTA)
constexpr size_t kTelemetryBufferCapacity = 24;      // ESP8266 1 MB: 6 hours
constexpr uint32_t kBacklogSpacingMs = 5000;
#else
constexpr size_t kTelemetryBufferCapacity = 96;      // ESP8266 4 MB: 24 hours
constexpr uint32_t kBacklogSpacingMs = 5000;
#endif
constexpr const char* kTelemetryBufferPath = "/telemetry.buf";

// Largest free block that still fits a TLS session (ESP32 update health check)
constexpr uint32_t kOtaHealthMinMaxAlloc = 32768;

// Diagnostics ring buffer capacity (kept compact to protect ESP8266 TLS heap headroom).
#if defined(OTN_DEBUG_LOG) && OTN_DEBUG_LOG
constexpr size_t kDiagLogCapacity = 24;
constexpr size_t kDiagLogLineMaxLen = 104;
#else
constexpr size_t kDiagLogCapacity = 10;
constexpr size_t kDiagLogLineMaxLen = 88;
#endif

// LittleFS paths & size limits
constexpr const char* kConfigFilePath = "/config.json";
constexpr const char* kConfigBackupPath = "/config.bak";
constexpr const char* kConfigTmpPath = "/config.json.tmp";
constexpr const char* kCertStoreIdxPath = "/certs.idx";
constexpr const char* kCertStoreArPath = "/certs.ar";
constexpr const char* kPrevDiagLogPath = "/diag_prev.log";
constexpr size_t kMaxConfigFileBytes = 4096;
constexpr size_t kMaxImportBodyBytes = 2048;
constexpr size_t kMaxSetupBodyBytes = 512;
constexpr uint32_t kMinFirmwareSizeBytes = 65536UL;
constexpr uint32_t kEsp32MaxOtaSlotBytes = 0x180000UL;  // 1.5 MB (matches esp32_ota_littlefs.csv)

// BearSSL buffer defaults on ESP8266 (conserves ~28 KB heap vs 16K/16K defaults)
constexpr uint16_t kBearSslRxBuf = 2048;
constexpr uint16_t kBearSslTxBuf = 512;

// Minimum valid Unix timestamp for NTP sync check (2025-01-01T00:00:00Z)
constexpr uint32_t kMinValidEpoch = 1735689600UL;

}  // namespace defaults
}  // namespace otn
