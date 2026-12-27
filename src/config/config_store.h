#pragma once

#include <string>

#include "config/config_schema.h"

namespace otn {

// Injectable filesystem hooks (defaults to hal::storage* on device; enables native unit tests).
struct ConfigStorageOps {
  bool (*begin)() = nullptr;
  bool (*exists)(const char* path) = nullptr;
  bool (*readFile)(const char* path, std::string& out) = nullptr;
  bool (*writeFileAtomic)(const char* path, const char* backupPath, const std::string& content) = nullptr;
  bool (*remove)(const char* path) = nullptr;
};

class ConfigStore {
 public:
  ConfigStore() = default;
  explicit ConfigStore(const ConfigStorageOps& ops);

  bool begin(const std::string& chipId);
  bool save(std::string& outError);
  bool factoryReset(const std::string& chipId, std::string& outError);

  DeviceConfig& mutableConfig() { return cfg_; }
  const DeviceConfig& config() const { return cfg_; }
  bool loadedFromFlash() const { return loadedFromFlash_; }
  bool restoredFromBackup() const { return restoredFromBackup_; }
  const std::string& lastLoadWarning() const { return lastLoadWarning_; }

 private:
  ConfigStorageOps ops_;
  DeviceConfig cfg_;
  bool loadedFromFlash_ = false;
  bool restoredFromBackup_ = false;
  std::string lastLoadWarning_;
};

}  // namespace otn
