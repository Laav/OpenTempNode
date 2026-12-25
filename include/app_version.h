#pragma once

#ifndef FW_VERSION
#define FW_VERSION "OTN-1.0.0"
#endif

#ifndef OTN_HW_NAME
#define OTN_HW_NAME "unknown"
#endif

#ifndef OTN_CONFIG_SCHEMA_VERSION
#define OTN_CONFIG_SCHEMA_VERSION 1
#endif

namespace otn {

constexpr const char* kFirmwareVersion = FW_VERSION;
constexpr const char* kHardwareName = OTN_HW_NAME;
constexpr uint16_t kConfigSchemaVersion = OTN_CONFIG_SCHEMA_VERSION;

}  // namespace otn
