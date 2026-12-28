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
  // Stores `candidate` and only then makes it the active configuration. After an error both the
  // active configuration and the files are unchanged.
  bool commit(DeviceConfig& candidate, std::string& outError);
  // Stores the active configuration (boot-time corrections).
  bool save(std::string& outError) { return write(cfg_, outError); }
  bool factoryReset(const std::string& chipId, std::string& outError);

  DeviceConfig& mutableConfig() { return cfg_; }
  const DeviceConfig& config() const { return cfg_; }
  bool loadedFromFlash() const { return loadedFromFlash_; }
  bool restoredFromBackup() const { return restoredFromBackup_; }
  const std::string& lastLoadWarning() const { return lastLoadWarning_; }

 private:
  bool write(DeviceConfig& cfg, std::string& outError);

  ConfigStorageOps ops_;
  DeviceConfig cfg_;
  bool loadedFromFlash_ = false;
  bool restoredFromBackup_ = false;
  bool mainFileValid_ = false;  // Only a readable main file may replace the backup
  std::string lastLoadWarning_;
};

}  // namespace otn
