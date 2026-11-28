#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

enum { FILE_READ, FILE_WRITE };

struct FakeSdState {
  std::map<std::string, std::vector<uint8_t>> files;
  std::set<std::string> directories;
  size_t writeLimit = static_cast<size_t>(-1);
  std::string failRenameFrom;
  std::string failRenameTo;
};

inline FakeSdState &fakeSdState() {
  static FakeSdState state;
  return state;
}

class File {
public:
  File() = default;
  File(const std::string &path, bool writable) : path_(path), open_(true), writable_(writable) {}
  explicit operator bool() const { return open_; }
  void close() { open_ = false; }
  size_t size() const {
    const auto it = fakeSdState().files.find(path_);
    return it == fakeSdState().files.end() ? 0 : it->second.size();
  }
  size_t write(const uint8_t *data, size_t length) {
    if (!open_ || !writable_) return 0;
    const size_t written = std::min(length, fakeSdState().writeLimit);
    auto &out = fakeSdState().files[path_];
    out.insert(out.end(), data, data + written);
    return written;
  }
  size_t read(uint8_t *out, size_t length) {
    if (!open_ || writable_) return 0;
    const auto it = fakeSdState().files.find(path_);
    if (it == fakeSdState().files.end()) return 0;
    const size_t count = std::min(length, it->second.size());
    std::memcpy(out, it->second.data(), count);
    return count;
  }

private:
  std::string path_;
  bool open_ = false;
  bool writable_ = false;
};
