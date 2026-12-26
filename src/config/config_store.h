#pragma once

#include <string>

#include "config/config_schema.h"

namespace otn {

class ConfigStore {
 public:
  bool begin(const std::string& chipId);
  bool save(std::string& outError);
  bool factoryReset(const std::string& chipId, std::string& outError);

  DeviceConfig& mutableConfig() { return cfg_; }
  const DeviceConfig& config() const { return cfg_; }
  bool loadedFromFlash() const { return loadedFromFlash_; }
  const std::string& lastLoadWarning() const { return lastLoadWarning_; }

 private:
  DeviceConfig cfg_;
  bool loadedFromFlash_ = false;
  std::string lastLoadWarning_;
};

}  // namespace otn
