#pragma once

#include <cstdint>
#include <string>

#include "default_config.h"

namespace otn {

struct HttpResponse {
  int statusCode = 0;        // HTTP status (>0) or negative transport error code
  bool ok = false;           // true for 2xx responses
  bool tlsUsed = false;
  bool mflnNegotiated = false;
  uint16_t rxBuf = 0;
  uint32_t maxBlockBefore = 0;
  uint32_t tlsStackMax = 0;
  uint32_t retryAfterSec = 0;  // From a 429 or 503 response, limited; 0 = not given
  std::string body;
  std::string error;
};

struct HttpRequest {
  bool useHttps = false;
  std::string host;
  uint16_t port = 80;
  std::string path;
  uint16_t timeoutSec = defaults::kDefaultTimeoutSec;
  std::string payload;
  std::string contentType = "application/json";
  std::string bearerToken;
  std::string apiKeyHeader;  // Sent as X-API-Key fallback for servers that strip Authorization
  std::string sensorHeader;
  std::string macHeader;
  std::string pinHeader;
  std::string fwVersionHeader;
  std::string hwTypeHeader;
  std::string timestampHeader;
  std::string signatureHeader;
  std::string updateAvailableHeader;  // Optional X-Update-Available (opt-in, default OFF)
};

namespace hal {

// System & diagnostics
void initWatchdog();
#if defined(OTN_TARGET_ESP32S3)
void resumeUsbSerialReceive();  // Call right after Serial.begin()
#endif
void feedWatchdog();
std::string getChipIdString();
std::string getMacString();
std::string getHardwareType();
uint32_t getFreeHeap();
uint32_t getMaxAllocBlock();
uint8_t getHeapFragmentation();  // 0 on targets without fragmentation metric
void resetFreeContStack();       // ESP8266 cont-stack high-water mark reset (no-op on ESP32)
uint32_t getFreeContStack();     // Minimum free bytes left in ESP8266 cont-stack (0 on ESP32)
std::string getResetReason();
std::string getResetInfo();
void restartDevice();
// Ensures the WiFi/RF entropy source is active before sampling fillRandomBytes().
void enableEntropySource();
void fillRandomBytes(uint8_t* out, size_t len);

// Status LED on the board. Off means dark, also on boards where the LED is active low.
void ledWrite(uint8_t pin, bool on);
void ledRelease(uint8_t pin);  // Input again

// Zero-wear RTC crash breadcrumb (survives Software/System restart, exceptions, WDT).
struct CrashBreadcrumb {
  bool valid = false;
  uint32_t bootCount = 0;
  uint32_t freeHeap = 0;
  uint32_t maxBlock = 0;
  char stage[24] = {};
};
void setCrashBreadcrumb(const char* stage);
CrashBreadcrumb getPreviousCrashBreadcrumb();

// Filesystem (LittleFS)
bool storageBegin();
bool storageExists(const char* path);
bool storageReadFile(const char* path, std::string& out, size_t maxBytes = 8192);
bool storageWriteFileAtomic(const char* path, const char* backupPath, const std::string& content);
bool storageRemove(const char* path);

// HTTP / HTTPS client (strict TLS certificate verification — never insecure)
HttpResponse httpPost(const HttpRequest& req);
HttpResponse httpGet(bool useHttps, const std::string& url, uint16_t timeoutSec);

// OTA helpers (ESP32 supports native dual-slot rollback; ESP8266 returns no-op)
bool hasPendingOtaVerify();
bool confirmOtaValid();
// Reboots into the previous firmware. Only returns when no valid previous firmware exists.
void rejectOtaAndRollback();
// True when the inactive slot holds an update that failed its health check or crashed.
bool wasOtaRolledBack();
bool supportsOta();
bool supportsHardwareRollback();
std::string getActivePartitionName();

// Pull-OTA from an HTTPS URL (verified TLS). SHA-256 and size must come from a manifest whose
// signature has been verified; the image is only activated when both match.
bool performPullOta(const std::string& url, const std::string& expectedSha256Hex,
                    uint32_t expectedSizeBytes, uint16_t timeoutSec, std::string& outError);

}  // namespace hal
}  // namespace otn
