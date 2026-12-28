#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace otn {
namespace hal {

// Replaces `path` so that a power cut at any moment leaves either the old or the new content:
// write a temporary file, read it back, optionally keep the old file as `backupPath`, then rename.
// Between the two renames only the backup exists; ConfigStore::begin() restores from it.
//
// Fs: bool exists(p), remove(p), rename(from, to) (replaces an existing target),
//     bool write(p, data, len) (true when every byte reached the file system),
//     bool matches(p, data, len) (true when the stored file is identical).
template <typename Fs>
bool replaceFileAtomic(Fs& fs, const char* path, const char* backupPath, const std::string& content) {
  const std::string tmp = std::string(path) + ".tmp";
  if (!fs.write(tmp.c_str(), content.data(), content.size()) ||
      !fs.matches(tmp.c_str(), content.data(), content.size())) {
    fs.remove(tmp.c_str());
    return false;
  }
  bool moved = false;
  if (backupPath && fs.exists(path)) {
    if ((fs.exists(backupPath) && !fs.remove(backupPath)) || !fs.rename(path, backupPath)) {
      fs.remove(tmp.c_str());
      return false;
    }
    moved = true;
  }
  if (fs.rename(tmp.c_str(), path)) return true;
  if (moved) fs.rename(backupPath, path);
  fs.remove(tmp.c_str());
  return false;
}

// Fs for the Arduino LittleFS object of both platforms
template <typename LittleFs>
struct ArduinoFs {
  LittleFs& fs;

  bool exists(const char* path) { return fs.exists(path); }
  bool remove(const char* path) { return fs.remove(path); }
  bool rename(const char* from, const char* to) { return fs.rename(from, to); }
  bool write(const char* path, const char* data, size_t len) {
    auto f = fs.open(path, "w");
    if (!f) return false;
    const size_t written = f.write(reinterpret_cast<const uint8_t*>(data), len);
    const int error = f.getWriteError();
    f.flush();
    f.close();
    return written == len && error == 0;
  }
  bool matches(const char* path, const char* data, size_t len) {
    auto f = fs.open(path, "r");
    if (!f) return false;
    bool same = static_cast<size_t>(f.size()) == len;
    uint8_t buf[64];
    for (size_t pos = 0; same && pos < len;) {
      const size_t want = std::min(sizeof(buf), len - pos);
      same = static_cast<size_t>(f.read(buf, want)) == want && std::memcmp(buf, data + pos, want) == 0;
      pos += want;
    }
    f.close();
    return same;
  }
};

}  // namespace hal
}  // namespace otn
