#include "config/config_store.h"

#include "default_config.h"
#include "flash_string.h"

#if !defined(OTN_NATIVE_TEST)
#include "hal/hal_interfaces.h"
#endif

namespace otn {

namespace {

void appendWarning(std::string& target, const std::string& msg) {
  if (msg.empty()) return;
  if (!target.empty()) target += "; ";
  target += msg;
}

bool readConfigFile(const ConfigStorageOps& ops, const char* path, std::string& out) {
  if (ops.readFile) return ops.readFile(path, out);
#if !defined(OTN_NATIVE_TEST)
  return hal::storageReadFile(path, out, defaults::kMaxConfigFileBytes);
#else
  (void)path;
  out.clear();
  return false;
#endif
}

bool storageBeginOp(const ConfigStorageOps& ops) {
  if (ops.begin) return ops.begin();
#if !defined(OTN_NATIVE_TEST)
  return hal::storageBegin();
#else
  return false;
#endif
}

bool storageExistsOp(const ConfigStorageOps& ops, const char* path) {
  if (ops.exists) return ops.exists(path);
#if !defined(OTN_NATIVE_TEST)
  return hal::storageExists(path);
#else
  (void)path;
  return false;
#endif
}

bool storageWriteAtomicOp(const ConfigStorageOps& ops, const char* path,
                          const char* backupPath, const std::string& content) {
  if (ops.writeFileAtomic) return ops.writeFileAtomic(path, backupPath, content);
#if !defined(OTN_NATIVE_TEST)
  return hal::storageWriteFileAtomic(path, backupPath, content);
#else
  (void)path;
  (void)backupPath;
  (void)content;
  return false;
#endif
}

bool storageRemoveOp(const ConfigStorageOps& ops, const char* path) {
  if (ops.remove) return ops.remove(path);
#if !defined(OTN_NATIVE_TEST)
  return hal::storageRemove(path);
#else
  (void)path;
  return false;
#endif
}

}  // namespace

ConfigStore::ConfigStore(const ConfigStorageOps& ops) : ops_(ops) {}

bool ConfigStore::begin(const std::string& chipId) {
  initDefaultConfig(cfg_, chipId);
  loadedFromFlash_ = false;
  restoredFromBackup_ = false;
  mainFileValid_ = false;
  lastLoadWarning_.clear();

  if (!storageBeginOp(ops_)) {
    lastLoadWarning_ = OTN_STR("LittleFS mount mislukt");
    return false;
  }

  const bool mainExists = storageExistsOp(ops_, defaults::kConfigFilePath);
  const bool backupExists = storageExistsOp(ops_, defaults::kConfigBackupPath);

  std::string raw;
  std::string err;
  std::string warn;
  // Use strictValidation = false when loading from flash so legacy configs with deprecated pins
  // keep WiFi/API/device_id intact and only sanitize the invalid field with a warning.
  if (mainExists && readConfigFile(ops_, defaults::kConfigFilePath, raw) &&
      deserializeConfigJson(raw, cfg_, false, err, false, &warn)) {
    if (cfg_.otaManifestUrl.empty()) {
      cfg_.otaManifestUrl = defaults::kDefaultOtaManifestUrl;
    }
    loadedFromFlash_ = true;
    mainFileValid_ = true;
    lastLoadWarning_ = warn;
    return true;
  }

  const std::string mainErr = err;

  // Try backup file if main config is corrupt/missing.
  // Reset cfg_ first so nothing from a failed main parse can linger.
  initDefaultConfig(cfg_, chipId);
  raw.clear();
  err.clear();
  warn.clear();
  if (backupExists && readConfigFile(ops_, defaults::kConfigBackupPath, raw) &&
      deserializeConfigJson(raw, cfg_, false, err, false, &warn)) {
    if (cfg_.otaManifestUrl.empty()) {
      cfg_.otaManifestUrl = defaults::kDefaultOtaManifestUrl;
    }
    loadedFromFlash_ = true;
    restoredFromBackup_ = true;
    appendWarning(lastLoadWarning_,
                  mainExists ? "hoofdconfiguratie beschadigd, hersteld vanuit back-up"
                             : "hoofdconfiguratie ontbrak, hersteld vanuit back-up");
    appendWarning(lastLoadWarning_, warn);

    // Rewrite /config.json WITHOUT rotating the corrupt main file onto the verified /config.bak.
    sanitizeConfig(cfg_);
    std::string restoreJson;
    if (!serializeConfigJson(cfg_, restoreJson, true) ||
        restoreJson.size() > defaults::kMaxConfigFileBytes ||
        !storageWriteAtomicOp(ops_, defaults::kConfigFilePath, nullptr, restoreJson)) {
      appendWarning(lastLoadWarning_,
                    OTN_STR("terugschrijven naar /config.json mislukt (back-up behouden)"));
    } else {
      mainFileValid_ = true;
    }
    return true;
  }

  // Fresh install defaults (do not force unnecessary write on first boot).
  initDefaultConfig(cfg_, chipId);
  if (mainExists || backupExists) {
    if (mainExists) {
      appendWarning(lastLoadWarning_,
                    mainErr.empty() ? "hoofdconfiguratie onleesbaar"
                                    : ("hoofdconfiguratie ongeldig: " + mainErr));
    }
    if (backupExists) {
      appendWarning(lastLoadWarning_,
                    err.empty() ? "back-upconfiguratie onleesbaar"
                                : ("back-upconfiguratie ongeldig: " + err));
    }
    appendWarning(lastLoadWarning_, OTN_STR("standaardinstellingen actief"));
  }
  return true;
}

bool ConfigStore::commit(DeviceConfig& candidate, std::string& outError) {
  if (!write(candidate, outError)) return false;
  cfg_ = candidate;
  return true;
}

bool ConfigStore::write(DeviceConfig& cfg, std::string& outError) {
  sanitizeConfig(cfg);
  std::string json;
  if (!serializeConfigJson(cfg, json, true)) {
    outError = OTN_STR("Configuratie serialiseren mislukt");
    return false;
  }
  if (json.size() > defaults::kMaxConfigFileBytes) {
    outError = OTN_STR("Configuratie te groot om veilig op te slaan");
    return false;
  }
  if (mainFileValid_) {
    // Nothing changed: spare the flash, and keep the backup one real change behind.
    std::string stored;
    if (readConfigFile(ops_, defaults::kConfigFilePath, stored) && stored == json) {
      outError.clear();
      return true;
    }
  }
  if (!storageWriteAtomicOp(ops_, defaults::kConfigFilePath,
                            mainFileValid_ ? defaults::kConfigBackupPath : nullptr, json)) {
    outError = OTN_STR("Opslaan in het flashgeheugen mislukt; de vorige instellingen blijven actief");
    return false;
  }
  mainFileValid_ = true;
  loadedFromFlash_ = true;
  outError.clear();
  return true;
}

bool ConfigStore::factoryReset(const std::string& chipId, std::string& outError) {
  outError.clear();
  if (!storageBeginOp(ops_)) {
    outError = OTN_STR("Bestandssysteem niet beschikbaar; fabrieksreset niet uitgevoerd");
    return false;
  }

  // The main file goes last. In any other order, an interruption would leave a backup behind that
  // the next boot restores, including the passwords that the user wanted to erase.
  // /config.tmp is a leftover of OTN-1.4.0 and earlier.
  for (const char* path : {defaults::kConfigBackupPath, defaults::kConfigTmpPath, "/config.tmp",
                           defaults::kConfigFilePath}) {
    if (!storageExistsOp(ops_, path)) continue;
    if (!storageRemoveOp(ops_, path) || storageExistsOp(ops_, path)) {
      outError = OTN_STR("Fabrieksreset niet voltooid: verwijderen van ") + path + " mislukt";
      return false;
    }
  }

  initDefaultConfig(cfg_, chipId);
  loadedFromFlash_ = false;
  restoredFromBackup_ = false;
  mainFileValid_ = false;
  lastLoadWarning_.clear();
  return true;
}

}  // namespace otn
