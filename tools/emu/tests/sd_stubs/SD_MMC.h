#pragma once

#include "FS.h"

class FakeSdMmc {
public:
  bool exists(const char *path) const {
    const std::string value(path);
    return fakeSdState().files.count(value) || fakeSdState().directories.count(value);
  }
  bool mkdir(const char *path) { return fakeSdState().directories.insert(path).second; }
  bool remove(const char *path) { return fakeSdState().files.erase(path) != 0; }
  File open(const char *path, int mode) {
    const std::string value(path);
    if (mode == FILE_READ) {
      if (!fakeSdState().files.count(value)) return File();
      return File(value, false);
    }
    fakeSdState().files[value].clear();
    return File(value, true);
  }
  bool rename(const char *from, const char *to) {
    if (fakeSdState().failRenameFrom == from && fakeSdState().failRenameTo == to) {
      fakeSdState().failRenameFrom.clear();
      fakeSdState().failRenameTo.clear();
      return false;
    }
    auto &files = fakeSdState().files;
    auto it = files.find(from);
    if (it == files.end() || files.count(to)) return false;
    files[to] = std::move(it->second);
    files.erase(it);
    return true;
  }
};

inline FakeSdMmc SD_MMC;
