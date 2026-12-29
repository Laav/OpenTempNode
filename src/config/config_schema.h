#pragma once

#include <cstdint>
#include <string>

#include "default_config.h"

namespace otn {

struct DeviceConfig {
  uint16_t schemaVersion = 1;  // Synced with kConfigSchemaVersion in init/sanitize
  uint16_t configVersion = defaults::kConfigExportVersion;

  // Device settings
  std::string deviceName;
  std::string deviceId;                // Configurable ID (defaults to numeric chip ID)
  std::string sensorType = "ds18b20";  // "ds18b20", "dht22", or "bmp280"
  uint8_t oneWirePin = defaults::kDefaultOneWirePin;
  uint8_t i2cSdaPin = defaults::kDefaultSdaPin;
  uint8_t i2cSclPin = defaults::kDefaultSclPin;

  // 1-Wire address of an optional second DS18B20 on the same wire (16 hex digits, empty = none)
  std::string sensor2Id;

  // Status LED on the board (off by default)
  bool ledEnabled = false;
  uint8_t ledPin = defaults::kDefaultLedPin;

  // Sensor calibration offsets (applied only to valid readings, step 0.1)
  float tempOffsetC = 0.0f;     // DS18B20, DHT22, BMP280 (-10.0 .. +10.0)
  float humOffsetPct = 0.0f;    // DHT22 only (-20.0 .. +20.0)
  float presOffsetHpa = 0.0f;   // BMP280 only (-50.0 .. +50.0)

  // WiFi settings
  std::string wifiSsid;
  std::string wifiPassword;
  // Optional second network, used while the first one is out of reach
  bool wifi2Enabled = false;
  std::string wifi2Ssid;
  std::string wifi2Password;
  uint8_t wifiTxPower = defaults::kDefaultWifiTxPowerDbm;  // 0=default/max; 8,11,13,15,17,19 dBm (ESP32 only)
  // Setup AP WPA2 password: flash-only, random via hardware RNG (never exposed via web API).
  std::string apPassword;

  // API settings (no hardcoded domains or keys)
  bool apiEnabled = false;
  bool apiUseHttps = true;
  std::string apiHost;
  std::string apiPath = defaults::kDefaultApiPath;
  uint16_t apiPort = defaults::kDefaultHttpsPort;
  std::string apiKey;       // Bearer / X-API-Key token (write-only in Web UI)
  std::string hmacSecret;   // Optional separate HMAC-SHA256 secret (write-only in Web UI)
  std::string authMode = "bearer";  // "bearer" (default/compat) or "hmac_only"
  bool apiUseHmac = false;  // Optional HMAC-SHA256 request signing in bearer mode
  uint32_t intervalSec = defaults::kDefaultIntervalSec;
  uint16_t timeoutSec = defaults::kDefaultTimeoutSec;
  // Keep unsent measurements in RAM and deliver them later with `measured_at` (server must support it)
  bool bufferEnabled = false;

  // Optional admin protection for local web interface
  std::string adminUser = "admin";
  std::string adminPassword;  // Empty = open local UI (e.g. initial AP setup)

  // Self-hosted OTA update check settings (the check itself never installs)
  std::string otaManifestUrl;  // Base URL (e.g. https://domein.nl/ota) or direct .json URL
  bool otaCheckEnabled = defaults::kDefaultOtaCheckEnabled;
  uint8_t otaCheckDays = defaults::kDefaultOtaCheckDays;  // Strictly 1..93
  std::string otaChannel = defaults::kDefaultOtaChannel;  // "stable" or "beta"
  bool otaReportHeader = defaults::kDefaultOtaReportHeader;  // Send X-Update-Available (default OFF)

  // NTP servers
  std::string ntpServer1 = defaults::kDefaultNtp1;
  std::string ntpServer2 = defaults::kDefaultNtp2;

  // Use only these DNS servers and ignore those of the router (IPv4 addresses, off by default)
  bool dnsExternal = false;
  std::string dnsServer1 = defaults::kDefaultDns1;
  std::string dnsServer2 = defaults::kDefaultDns2;  // May be empty

  // Answer to http://<device name>.local (ESP32 only)
  bool mdnsEnabled = defaults::kDefaultMdnsEnabled;

  // GET /api/reading for home automation (login required)
  bool readingApiEnabled = false;

  // Send a measurement right away when the temperature leaves or re-enters this range
  bool limitsEnabled = false;
  float limitMinC = defaults::kDefaultLimitMinC;
  float limitMaxC = defaults::kDefaultLimitMaxC;

  // Add memory, reset reason and sensor state to the measurements (server must support it)
  bool healthEnabled = false;
  // Carry out a signed update that the server asks for in its answer to a measurement
  bool portalUpdatesEnabled = false;
  // Accept a measuring interval, temperature limits and a restart from the server
  bool portalConfigEnabled = false;
};

void initDefaultConfig(DeviceConfig& cfg, const std::string& chipId);
void sanitizeConfig(DeviceConfig& cfg);

// Full serialization for flash persistence (includes secrets).
bool serializeConfigJson(const DeviceConfig& cfg, std::string& outJson, bool includeSecrets);

// Safe export serialization (NEVER includes passwords, API keys, HMAC secrets, or AP password).
bool serializeConfigExportJson(const DeviceConfig& cfg, std::string& outJson);

// Strict import validation from an exported JSON file:
// - validates config_version (rejects incompatible future versions > kConfigExportVersion)
// - validates datatypes and bounds for every known field
// - ignores unknown fields and NEVER overwrites secrets (preserves existing secrets)
bool deserializeConfigImportJson(const std::string& json, DeviceConfig& cfg,
                                 std::string& outError, std::string* outWarning = nullptr);

// Parse JSON from flash or web UI update.
// When preserveExistingSecrets is true, empty secret fields keep the existing value.
// When strictValidation is false (loading from flash), invalid pins/ranges are corrected
// via sanitizeConfig() instead of rejecting the entire configuration (prevents wipe on upgrade).
bool deserializeConfigJson(const std::string& json, DeviceConfig& cfg,
                           bool preserveExistingSecrets, std::string& outError,
                           bool strictValidation = true, std::string* outWarning = nullptr);

enum class PinProfile : uint8_t {
  Esp8266 = 0,
  Esp32 = 1,
  Esp32S3 = 2,
};

PinProfile currentPinProfile();
bool isValidGpioPin(uint8_t pin, PinProfile profile = currentPinProfile(), bool forI2c = false);

// Helper: validates hostname or IPv4 string (no scheme/path/whitespace).
bool isValidHost(const std::string& host);

// Range and distance of the temperature limits
bool areValidLimits(float minC, float maxC);

// The LED cannot share a pin with the sensor in use
bool isLedPinFree(const DeviceConfig& cfg);

// Helper: validates ESP32 WiFi TX power limit (0 = default/max, or 8/11/13/15/17/19 dBm).
bool isValidWifiTxPower(uint8_t dbm);

}  // namespace otn
