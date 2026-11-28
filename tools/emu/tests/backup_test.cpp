#include "Arduino.h"
#include "FS.h"
#include "Preferences.h"
#include "backupsd.h"
#include <cstdio>
#include <cstring>

FakeSerial Serial;
bool sdReady = false;

static int failures = 0;
static void check(bool ok, const char *message) {
  std::printf("%s  %s\n", ok ? "PASS" : "FAIL", message);
  if (!ok) failures++;
}

static uint32_t savedCoins() {
  Preferences prefs;
  prefs.begin("tamapoke", true);
  const uint32_t coins = prefs.getUInt("coin", 0);
  prefs.end();
  return coins;
}

static void setCoins(uint32_t value) {
  Preferences prefs;
  prefs.begin("tamapoke", false);
  prefs.putUInt("coin", value);
  prefs.end();
}

static void clearSave() {
  Preferences prefs;
  prefs.begin("tamapoke", false);
  prefs.clear();
  prefs.end();
}

int main() {
  fakeSdState() = FakeSdState{};
  setCoins(101);
  check(!sdBackupWrite(), "backup is refused when the SD card is unavailable");
  check(fakeSdState().files.empty(), "missing SD does not create backup files");

  sdReady = true;
  check(sdBackupWrite(), "a valid save writes to the SD backup");
  check(fakeSdState().files.count("/backup/save.bin") == 1,
        "the newest backup is stored at the documented path");

  setCoins(202);
  check(sdBackupWrite(), "a later save rotates the previous backup");
  check(fakeSdState().files.count("/backup/save.old") == 1,
        "rotation retains the previous generation");

  // The production importer validates the entire blob before it writes NVS.
  fakeSdState().files["/backup/save.bin"][0] ^= 0xFF;
  clearSave();
  check(sdBackupRestoreFresh(), "a corrupt newest backup falls back to the previous one");
  check(savedCoins() == 101, "fallback restores the previous save without merging");

  // Re-establish two good generations, then prove a partial write cannot
  // disturb either one.
  setCoins(202);
  check(sdBackupWrite(), "the newest generation can be repaired after fallback");
  setCoins(101);
  check(sdBackupWrite(), "a second good generation is retained before fault injection");
  setCoins(303);
  const auto newestBefore = fakeSdState().files["/backup/save.bin"];
  const auto previousBefore = fakeSdState().files["/backup/save.old"];
  fakeSdState().writeLimit = 4;
  check(!sdBackupWrite(), "a short SD write is reported as a failed backup");
  check(fakeSdState().files["/backup/save.bin"] == newestBefore &&
        fakeSdState().files["/backup/save.old"] == previousBefore,
        "a short write preserves both last-known-good generations");
  fakeSdState().writeLimit = static_cast<size_t>(-1);

  fakeSdState().failRenameFrom = "/backup/save.tmp";
  fakeSdState().failRenameTo = "/backup/save.bin";
  check(!sdBackupWrite(), "a failed final rename is reported to the caller");
  clearSave();
  check(fakeSdState().files.count("/backup/save.bin") == 1 && sdBackupRestoreFresh(),
        "a failed final rename restores the prior backup path");
  check(savedCoins() == 101, "the prior save remains recoverable after rename failure");

  check(sdBackupWrite(), "backup succeeds again after transient SD failures");
  check(fakeSdState().files.count("/backup/save.bin") == 1,
        "the recovered backup is again the newest generation");

  setCoins(202);
  check(sdBackupWrite(), "two valid generations are available for NVS import fallback");
  clearSave();
  nvsFailNextWriteTo("coin");
  check(sdBackupRestoreFresh(),
        "a failed field write while importing the newest backup falls back to the previous one");
  check(savedCoins() == 101, "the previous backup restores after the newest import fails");

  clearSave();
  nvsFailNextWriteTo("__clear__");
  check(sdBackupRestoreFresh(),
        "a failed NVS clear while importing the newest backup falls back to the previous one");
  check(savedCoins() == 101, "the previous save is intact after a clear failure");

  fakeSdState().files["/notes/keep.txt"] = { 'k', 'e', 'e', 'p' };
  sdBackupDelete();
  check(fakeSdState().files.count("/backup/save.bin") == 0 &&
        fakeSdState().files.count("/backup/save.old") == 0 &&
        fakeSdState().files.count("/backup/save.tmp") == 0,
        "explicit backup deletion removes only its managed files");
  check(fakeSdState().files.count("/notes/keep.txt") == 1,
        "backup deletion does not remove unrelated SD data");

  std::printf("%s\n", failures ? "FAILURES" : "all good");
  return failures ? 1 : 0;
}
