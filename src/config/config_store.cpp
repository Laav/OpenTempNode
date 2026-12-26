#include "config/config_store.h"

#include "default_config.h"
#include "hal/hal_interfaces.h"

namespace otn {

bool ConfigStore::begin(const std::string& chipId) {
  initDefaultConfig(cfg_, chipId);
  loadedFromFlash_ = false;
  lastLoadWarning_.clear();

  if (!hal::storageBegin()) {
    return false;
  }

  std::string raw;
  std::string err;
  std::string warn;
  // Use strictValidation = false when loading from flash so legacy configs with deprecated pins
  // keep WiFi/API/device_id intact and only sanitize the invalid field with a warning.
  if (hal::storageReadFile(defaults::kConfigFilePath, raw) &&
      deserializeConfigJson(raw, cfg_, false, err, false, &warn)) {
    if (cfg_.otaManifestUrl.empty()) {
      cfg_.otaManifestUrl = defaults::kDefaultOtaManifestUrl;
    }
    loadedFromFlash_ = true;
    lastLoadWarning_ = warn;
    return true;
  }

  // Try backup file if main config is corrupt/missing.
  warn.clear();
  if (hal::storageReadFile(defaults::kConfigBackupPath, raw) &&
      deserializeConfigJson(raw, cfg_, false, err, false, &warn)) {
    if (cfg_.otaManifestUrl.empty()) {
      cfg_.otaManifestUrl = defaults::kDefaultOtaManifestUrl;
    }
    loadedFromFlash_ = true;
    lastLoadWarning_ = warn;
    save(err);  // Restore main file
    return true;
  }

  // Fresh install defaults (do not force unnecessary write on first boot).
  initDefaultConfig(cfg_, chipId);
  return true;
}

bool ConfigStore::save(std::string& outError) {
  sanitizeConfig(cfg_);
  std::string json;
  if (!serializeConfigJson(cfg_, json, true)) {
    outError = "Configuratie serialiseren mislukt";
    return false;
  }
  if (!hal::storageWriteFileAtomic(defaults::kConfigFilePath, defaults::kConfigBackupPath, json)) {
    outError = "Schrijven naar LittleFS mislukt";
    return false;
  }
  loadedFromFlash_ = true;
  return true;
}

bool ConfigStore::factoryReset(const std::string& chipId, std::string& outError) {
  hal::storageRemove(defaults::kConfigFilePath);
  hal::storageRemove(defaults::kConfigBackupPath);
  initDefaultConfig(cfg_, chipId);
  loadedFromFlash_ = false;
  outError.clear();
  return true;
}

}  // namespace otn
