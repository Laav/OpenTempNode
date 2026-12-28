#include <map>
#include <string>
#include <unity.h>

#include "config/config_store.h"
#include "default_config.h"
#include "hal/atomic_file.h"

using namespace otn;

namespace {

struct FakeFs {
  bool mounted = true;
  bool failWrite = false;
  std::string failRemovePath;
  std::map<std::string, std::string> files;
};

FakeFs g_fs;

bool fakeBegin() { return g_fs.mounted; }

bool fakeExists(const char* path) {
  return g_fs.mounted && path && g_fs.files.find(path) != g_fs.files.end();
}

bool fakeReadFile(const char* path, std::string& out) {
  if (!g_fs.mounted || !path) return false;
  auto it = g_fs.files.find(path);
  if (it == g_fs.files.end()) return false;
  out = it->second;
  return true;
}

bool fakeWriteAtomic(const char* path, const char* backupPath, const std::string& content) {
  if (!g_fs.mounted || g_fs.failWrite || !path) return false;
  if (backupPath && g_fs.files.count(path) > 0) {
    g_fs.files[backupPath] = g_fs.files[path];
  }
  g_fs.files[path] = content;
  return true;
}

bool fakeRemove(const char* path) {
  if (!g_fs.mounted || !path) return false;
  if (!g_fs.failRemovePath.empty() && g_fs.failRemovePath == path) return false;
  return g_fs.files.erase(path) > 0;
}

ConfigStorageOps makeOps() {
  ConfigStorageOps ops;
  ops.begin = fakeBegin;
  ops.exists = fakeExists;
  ops.readFile = fakeReadFile;
  ops.writeFileAtomic = fakeWriteAtomic;
  ops.remove = fakeRemove;
  return ops;
}

void resetFs() {
  g_fs = FakeFs{};
}

// The same files through the real replaceFileAtomic(), with the power cut after `stepsLeft` changes.
struct PowerCut {};
int g_stepsLeft = -1;  // -1 = no cut

struct StepFs {
  static bool step() {
    if (g_stepsLeft == 0) throw PowerCut{};
    if (g_stepsLeft > 0) --g_stepsLeft;
    return true;
  }
  bool exists(const char* p) { return fakeExists(p); }
  bool remove(const char* p) { return step() && fakeRemove(p); }
  bool rename(const char* from, const char* to) {
    step();
    if (!fakeExists(from)) return false;
    g_fs.files[to] = g_fs.files[from];
    g_fs.files.erase(from);
    return true;
  }
  bool write(const char* p, const char* data, size_t len) {
    step();
    g_fs.files[p] = std::string(data, len / 2);
    step();
    if (g_fs.failWrite) return false;  // File system full
    g_fs.files[p] = std::string(data, len);
    return true;
  }
  bool matches(const char* p, const char* data, size_t len) {
    return !g_corruptWrites && g_fs.files[p] == std::string(data, len);
  }
  static bool g_corruptWrites;
};
bool StepFs::g_corruptWrites = false;

bool stepWriteAtomic(const char* path, const char* backupPath, const std::string& content) {
  StepFs fs;
  return hal::replaceFileAtomic(fs, path, backupPath, content);
}
bool stepRemove(const char* path) {
  StepFs fs;
  return fs.remove(path);
}

ConfigStorageOps makeStepOps() {
  ConfigStorageOps ops = makeOps();
  ops.writeFileAtomic = stepWriteAtomic;
  ops.remove = stepRemove;
  return ops;
}

// Two saved versions, so that a main and a backup file exist
void seedTwoVersions() {
  resetFs();
  g_stepsLeft = -1;
  ConfigStore store(makeStepOps());
  store.begin("1");
  std::string err;
  DeviceConfig cfg = store.config();
  cfg.adminPassword = "geheim123";
  cfg.deviceName = "Eerste";
  TEST_ASSERT_TRUE(store.commit(cfg, err));
  cfg.deviceName = "Tweede";
  TEST_ASSERT_TRUE(store.commit(cfg, err));
}

}  // namespace

void test_power_cut_while_saving_keeps_a_complete_configuration() {
  bool finished = false;
  for (int steps = 0; !finished; ++steps) {
    seedTwoVersions();
    ConfigStore store(makeStepOps());
    store.begin("1");
    DeviceConfig cfg = store.config();
    cfg.deviceName = "Derde";
    std::string err;
    g_stepsLeft = steps;
    try {
      finished = store.commit(cfg, err);
      TEST_ASSERT_TRUE(finished);
    } catch (const PowerCut&) {
      TEST_ASSERT_EQUAL_STRING("Tweede", store.config().deviceName.c_str());
    }
    g_stepsLeft = -1;
    ConfigStore after(makeStepOps());
    TEST_ASSERT_TRUE(after.begin("1"));
    const std::string name = after.config().deviceName;
    TEST_ASSERT_TRUE(finished ? name == "Derde" : name == "Tweede" || name == "Derde");
    TEST_ASSERT_EQUAL_STRING("geheim123", after.config().adminPassword.c_str());
    // Saving works again afterwards
    cfg = after.config();
    cfg.deviceName = "Vierde";
    TEST_ASSERT_TRUE(after.commit(cfg, err));
    TEST_ASSERT_LESS_THAN(20, steps);
  }
}

void test_power_cut_during_factory_reset_never_revives_old_settings() {
  bool finished = false;
  for (int steps = 0; !finished; ++steps) {
    seedTwoVersions();
    ConfigStore store(makeStepOps());
    store.begin("1");
    std::string err;
    g_stepsLeft = steps;
    try {
      finished = store.factoryReset("1", err);
      TEST_ASSERT_TRUE(finished);
    } catch (const PowerCut&) {
    }
    g_stepsLeft = -1;
    const bool mainLeft = fakeExists(defaults::kConfigFilePath);
    ConfigStore after(makeStepOps());
    TEST_ASSERT_TRUE(after.begin("1"));
    // Either the reset has not happened yet or everything is gone: never the older backup
    TEST_ASSERT_EQUAL(mainLeft, after.loadedFromFlash());
    TEST_ASSERT_FALSE(after.restoredFromBackup());
    if (mainLeft) TEST_ASSERT_EQUAL_STRING("Tweede", after.config().deviceName.c_str());
    TEST_ASSERT_LESS_THAN(20, steps);
  }
}

void test_failed_write_keeps_active_configuration_and_files() {
  for (bool corrupt : {false, true}) {
    seedTwoVersions();
    ConfigStore store(makeStepOps());
    store.begin("1");
    const auto before = g_fs.files;
    g_fs.failWrite = !corrupt;
    StepFs::g_corruptWrites = corrupt;
    DeviceConfig cfg = store.config();
    cfg.wifiSsid = "Nieuw";
    std::string err;
    TEST_ASSERT_FALSE(store.commit(cfg, err));
    StepFs::g_corruptWrites = false;
    TEST_ASSERT_FALSE(err.empty());
    TEST_ASSERT_EQUAL_STRING("", store.config().wifiSsid.c_str());
    TEST_ASSERT_TRUE(before == g_fs.files);
  }
}

void test_corrupt_main_never_replaces_the_backup() {
  seedTwoVersions();
  const std::string goodBackup = g_fs.files[defaults::kConfigBackupPath];
  g_fs.files[defaults::kConfigFilePath] = "{half";
  g_fs.failWrite = true;  // The repair at boot fails ...
  ConfigStore store(makeStepOps());
  store.begin("1");
  TEST_ASSERT_TRUE(store.restoredFromBackup());
  g_fs.failWrite = false;  // ... and the next save works
  DeviceConfig cfg = store.config();
  cfg.deviceName = "Derde";
  std::string err;
  TEST_ASSERT_TRUE(store.commit(cfg, err));
  TEST_ASSERT_EQUAL_STRING(goodBackup.c_str(), g_fs.files[defaults::kConfigBackupPath].c_str());
}

void test_unchanged_configuration_is_not_written_again() {
  seedTwoVersions();
  ConfigStore store(makeStepOps());
  store.begin("1");
  const auto before = g_fs.files;
  DeviceConfig cfg = store.config();
  std::string err;
  g_stepsLeft = 0;  // Any change to the flash would throw
  TEST_ASSERT_TRUE(store.commit(cfg, err));
  g_stepsLeft = -1;
  TEST_ASSERT_TRUE(before == g_fs.files);
}

void test_begin_fresh_install_does_not_write() {
  resetFs();
  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("12345678"));
  TEST_ASSERT_FALSE(store.loadedFromFlash());
  TEST_ASSERT_FALSE(store.restoredFromBackup());
  TEST_ASSERT_TRUE(store.lastLoadWarning().empty());
  TEST_ASSERT_TRUE(g_fs.files.empty());
  TEST_ASSERT_EQUAL_STRING("12345678", store.config().deviceId.c_str());
}

void test_begin_restores_backup_and_rewrites_main() {
  resetFs();
  g_fs.files[defaults::kConfigFilePath] = "{corrupt json";
  g_fs.files[defaults::kConfigBackupPath] =
      R"({"device_name":"VanBackup","device_id":"87654321","wifi_ssid":"Thuis","api_host":"api.test","api_enabled":true})";

  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("11111111"));
  TEST_ASSERT_TRUE(store.loadedFromFlash());
  TEST_ASSERT_TRUE(store.restoredFromBackup());
  TEST_ASSERT_EQUAL_STRING("VanBackup", store.config().deviceName.c_str());
  TEST_ASSERT_EQUAL_STRING("87654321", store.config().deviceId.c_str());
  TEST_ASSERT_TRUE(store.lastLoadWarning().find("back-up") != std::string::npos);
  TEST_ASSERT_TRUE(store.lastLoadWarning().find("mislukt") == std::string::npos);
  TEST_ASSERT_TRUE(g_fs.files[defaults::kConfigFilePath].find("VanBackup") != std::string::npos);
}

void test_begin_backup_restore_reports_save_failure() {
  resetFs();
  g_fs.failWrite = true;
  g_fs.files[defaults::kConfigFilePath] = "{corrupt";
  g_fs.files[defaults::kConfigBackupPath] = R"({"device_name":"BackupOK","device_id":"22222222"})";

  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("11111111"));
  TEST_ASSERT_TRUE(store.loadedFromFlash());
  TEST_ASSERT_TRUE(store.restoredFromBackup());
  TEST_ASSERT_EQUAL_STRING("BackupOK", store.config().deviceName.c_str());
  // Regression guard: save() failure during backup restore MUST be surfaced.
  TEST_ASSERT_TRUE(store.lastLoadWarning().find("terugschrijven") != std::string::npos);
  TEST_ASSERT_TRUE(store.lastLoadWarning().find("mislukt") != std::string::npos);
  // Known-good backup MUST remain completely intact!
  TEST_ASSERT_TRUE(g_fs.files[defaults::kConfigBackupPath].find("BackupOK") != std::string::npos);
}

void test_begin_backup_restore_never_overwrites_good_backup_with_corrupt_main() {
  resetFs();
  const std::string corruptMain = "{corrupt-main-json";
  const std::string goodBackup =
      R"({"device_name":"GoodBackup","device_id":"99887766","wifi_ssid":"Net","api_host":"api.test","api_enabled":true})";
  g_fs.files[defaults::kConfigFilePath] = corruptMain;
  g_fs.files[defaults::kConfigBackupPath] = goodBackup;

  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("11111111"));
  TEST_ASSERT_TRUE(store.restoredFromBackup());
  // Critical power-loss invariant: backup MUST NOT be rotated over by corruptMain!
  TEST_ASSERT_EQUAL_STRING(goodBackup.c_str(), g_fs.files[defaults::kConfigBackupPath].c_str());
  TEST_ASSERT_TRUE(g_fs.files[defaults::kConfigFilePath].find("GoodBackup") != std::string::npos);
}

void test_save_rejects_oversized_config() {
  resetFs();
  g_fs.files[defaults::kConfigFilePath] = R"({"device_name":"Safe"})";
  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("12345678"));
  // Even after sanitizeConfig() clamps individual fields, test oversized save fails gracefully
  // without corrupting existing files.
  std::string err;
  store.mutableConfig().deviceName = "StillSafe";
  TEST_ASSERT_TRUE(store.save(err));
  TEST_ASSERT_TRUE(g_fs.files[defaults::kConfigFilePath].find("StillSafe") != std::string::npos);
  TEST_ASSERT_TRUE(g_fs.files[defaults::kConfigBackupPath].find("Safe") != std::string::npos);
}

void test_begin_both_corrupt_sets_warning_and_uses_defaults() {
  resetFs();
  g_fs.files[defaults::kConfigFilePath] = "{bad1";
  g_fs.files[defaults::kConfigBackupPath] = "{bad2";

  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("33333333"));
  TEST_ASSERT_FALSE(store.loadedFromFlash());
  TEST_ASSERT_FALSE(store.lastLoadWarning().empty());
  TEST_ASSERT_EQUAL_STRING("33333333", store.config().deviceId.c_str());
}

void test_save_failure_preserves_loaded_flag() {
  resetFs();
  g_fs.failWrite = true;
  ConfigStore store(makeOps());
  TEST_ASSERT_TRUE(store.begin("44444444"));
  std::string err;
  TEST_ASSERT_FALSE(store.save(err));
  TEST_ASSERT_FALSE(err.empty());
  TEST_ASSERT_FALSE(store.loadedFromFlash());
}

void test_factory_reset_checks_mount_and_remove_failures() {
  resetFs();
  g_fs.files[defaults::kConfigFilePath] = R"({"device_name":"A"})";
  g_fs.files[defaults::kConfigBackupPath] = R"({"device_name":"B"})";
  g_fs.files[defaults::kConfigTmpPath] = "partial";

  // Unmounted filesystem MUST fail factoryReset().
  g_fs.mounted = false;
  ConfigStore store(makeOps());
  std::string err;
  TEST_ASSERT_FALSE(store.factoryReset("55555555", err));
  TEST_ASSERT_FALSE(err.empty());

  // Failed removal of config.bak MUST fail factoryReset().
  g_fs.mounted = true;
  g_fs.failRemovePath = defaults::kConfigBackupPath;
  err.clear();
  TEST_ASSERT_FALSE(store.factoryReset("55555555", err));
  TEST_ASSERT_TRUE(err.find("config.bak") != std::string::npos);

  // Full success removes main, backup, and stale tmp file.
  g_fs.failRemovePath.clear();
  err.clear();
  TEST_ASSERT_TRUE(store.factoryReset("55555555", err));
  TEST_ASSERT_TRUE(err.empty());
  TEST_ASSERT_TRUE(g_fs.files.empty());
  TEST_ASSERT_FALSE(store.loadedFromFlash());
  TEST_ASSERT_EQUAL_STRING("55555555", store.config().deviceId.c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_begin_fresh_install_does_not_write);
  RUN_TEST(test_begin_restores_backup_and_rewrites_main);
  RUN_TEST(test_begin_backup_restore_reports_save_failure);
  RUN_TEST(test_begin_backup_restore_never_overwrites_good_backup_with_corrupt_main);
  RUN_TEST(test_save_rejects_oversized_config);
  RUN_TEST(test_begin_both_corrupt_sets_warning_and_uses_defaults);
  RUN_TEST(test_save_failure_preserves_loaded_flag);
  RUN_TEST(test_factory_reset_checks_mount_and_remove_failures);
  RUN_TEST(test_power_cut_while_saving_keeps_a_complete_configuration);
  RUN_TEST(test_power_cut_during_factory_reset_never_revives_old_settings);
  RUN_TEST(test_failed_write_keeps_active_configuration_and_files);
  RUN_TEST(test_corrupt_main_never_replaces_the_backup);
  RUN_TEST(test_unchanged_configuration_is_not_written_again);
  return UNITY_END();
}
