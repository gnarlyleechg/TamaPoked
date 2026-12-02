// Host versions of the three hardware modules. The sprite loader is the real
// TPK2/TPTH parser, just reading from a directory instead of the SD card.
#include "Arduino.h"
#include "sdmon.h"
#include "premium.h"
#include "rtcbat.h"
#include "audio.h"
#include "linknow.h"
#include <cstdio>
#include <string>

// Baked in by build.sh from the repo location; --sprites <dir> overrides it.
#ifndef SPRITE_DIR
#define SPRITE_DIR "../sdcard/mons"
#endif
static std::string g_spriteDir = SPRITE_DIR;
void emuSetSpriteDir(const char *d) { g_spriteDir = d; }

bool sdReady = true;
bool sdDirty = false;
// The firmware rescans region art when a pack lands over PUT. There is no card
// here and no PUT path, so the flag never sets and the scan is a no-op -- but both
// symbols are referenced from loop(), so they have to exist to link.
bool sdArtDirty = false;
void sdScanRegionArt(bool) {}
SdThumbs thumbs;

static uint8_t *slurp(const std::string &path, uint32_t *size) {
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) return nullptr;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n <= 0) { fclose(f); return nullptr; }
  uint8_t *b = (uint8_t *)malloc(n);
  if (!b || fread(b, 1, n, f) != (size_t)n) { free(b); fclose(f); return nullptr; }
  fclose(f);
  *size = (uint32_t)n;
  return b;
}

// Tests flip this to prove an out-of-memory PSRAM allocation falls back cleanly.
bool g_emuFailPremiumAlloc = false;
static void *premAlloc(size_t n) { return g_emuFailPremiumAlloc ? nullptr : malloc(n); }

bool loadPremium(premium::Pack &p, int16_t dex) {
  p.unload();
  if (dex < 1 || dex > 999) return false;
  char name[24];
  snprintf(name, sizeof(name), "/q%03u.bin", (unsigned)dex);
  uint32_t size = 0;
  uint8_t *b = slurp(g_spriteDir + name, &size);
  if (!b) return false;
  if (!p.parse(b, size, premAlloc) || p.dex != dex) { p.unload(); return false; }
  return true;
}

bool PmdMon::load(int16_t dexNum, bool shiny) {
  if (dexNum < 1 || dexNum > 999) return false;
  unload();
  // CI checkout paths can exceed 64 bytes. Format only the basename.
  char name[24];
  snprintf(name, sizeof(name), "/p%s%03u.bin", shiny ? "s" : "", (unsigned)dexNum);
  uint32_t size = 0;
  blob = slurp(g_spriteDir + name, &size);
  if (!blob && shiny) {
    snprintf(name, sizeof(name), "/p%03u.bin", (unsigned)dexNum);
    blob = slurp(g_spriteDir + name, &size);
  }
  if (!blob) return false;
  if (size < 7 || memcmp(blob, "TPK2", 4) != 0) { unload(); return false; }

  uint8_t nActs = blob[4];
  memcpy(&palCount, blob + 5, 2);
  if (palCount > 256 || (uint32_t)7 + palCount * 2 > size) { unload(); return false; }
  memcpy(pal, blob + 7, palCount * 2);

  const uint8_t *q = blob + 7 + palCount * 2, *end = blob + size;
  for (uint8_t i = 0; i < nActs && q + 4 <= end; i++) {
    uint8_t id = q[0], w = q[1], h = q[2], nf = q[3];
    q += 4;
    if (id >= PMD_NACTS || nf > 24) { unload(); return false; }
    uint32_t bytes = (uint32_t)nf * 2 + (uint32_t)w * h * nf;
    if (w == 0 || h == 0 || nf == 0 || q + bytes > end) { unload(); return false; }
    PmdAct &a = acts[id];
    a.w = w; a.h = h; a.frames = nf;
    for (uint8_t k = 0; k < nf; k++) { a.ms[k] = q[0] | (q[1] << 8); q += 2; }
    a.data = q;
    q += (uint32_t)w * h * nf;
    uint8_t base = 1;
    for (uint8_t f = 0; f < nf; f++) {
      const uint8_t *fr = a.data + (uint32_t)f * w * h;
      for (int r = h - 1; r >= 0; r--) {
        bool any = false;
        for (int c = 0; c < w && !any; c++) if (fr[r * w + c] != 0xFF) any = true;
        if (any) { if (r + 1 > base) base = r + 1; break; }
      }
    }
    a.base = base;
  }
  dex = dexNum;
  loaded = true;
  return true;
}

void PmdMon::unload() {
  if (blob) { free(blob); blob = nullptr; }
  for (auto &a : acts) { a.w = a.h = a.frames = a.base = 0; a.data = nullptr; }
  loaded = false;
}

bool SdPortrait::load(int16_t dexNum, bool shiny) {
  unload();
  if (!sdReady || dexNum < 1 || dexNum > DEX_COUNT) return false;
  char name[32];
  snprintf(name, sizeof(name), "/a%s%03u.tpa", shiny ? "s" : "", (unsigned)dexNum);
  const std::string path = g_spriteDir + name;
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) return false;
  if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
  const long n = ftell(f);
  if (n < (long)PortraitView::Header || n > (long)PortraitView::MaxBytes ||
      fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }
  blob = (uint8_t *)malloc(n);
  const bool ok = blob && fread(blob, 1, n, f) == (size_t)n &&
                  view.parse(blob, n, dexNum, shiny);
  fclose(f);
  if (!ok) unload();
  return ok;
}

bool SdThumbs::load() {
  uint32_t size = 0;
  data = slurp(g_spriteDir + "/thumbs.bin", &size);
  if (!data) { Serial.println("emu: no thumbs.bin"); return false; }
  if (memcmp(data, "TPTH", 4) != 0) { free(data); data = nullptr; return false; }
  memcpy(&count, data + 4, 2);
  loaded = true;
  Serial.printf("emu: thumbnails loaded: %u\n", count);
  return true;
}

const uint8_t *SdThumbs::get(int16_t dex) const {
  if (!loaded || dex < 1 || dex > count) return nullptr;
  uint32_t off;
  memcpy(&off, data + 6 + 4 * (dex - 1), 4);
  return data + off;
}

bool SdMon::load(int16_t, bool) { return false; }   // legacy TPK1 path unused
void SdMon::unload() { if (data) { free(data); data = nullptr; } loaded = false; }
bool sdBegin() {
  Serial.printf("emu: sprites from %s\n", g_spriteDir.c_str());
  return true;
}
bool sdSerialCommand(const String &) { return false; }

// --- RTC / battery / PMU ---
static uint32_t g_epoch = 0;
bool rtcBegin() { return true; }
uint32_t rtcEpoch() { return g_epoch + millis() / 1000; }
void rtcSetEpoch(uint32_t e) { g_epoch = e - millis() / 1000; }
bool batBegin() { return true; }
void pmuEnablePanel() {}
int batPercent() { return 87; }
bool batCharging() { return false; }
bool usbPresent() { return true; }
void pwrSetup() {}
bool pwrShortPressed() { return false; }

// --- audio (silent) ---
void audioBegin() {}
// Records what the firmware asked to play so a test can assert on it. The real
// sfxPlay() also drops everything while muted; that gate is in audio.cpp.
uint8_t g_emuSfxLog[64]; uint32_t g_emuSfxCount = 0;
void sfxPlay(uint8_t id) { g_emuSfxLog[g_emuSfxCount++ % 64] = id; }
void audioHold(bool) {}
// no radio here; the protocol itself is exercised by tests/link_test.cpp
struct Link;
// No radio here at all, which is why lossy_test drives Link directly instead
// of going through this.
bool linkNowBegin(Link *) { return false; }
void linkNowEnd() {}
bool linkNowUp() { return false; }
void linkNowPoll() {}
static LinkNowStats gNoStats;
const LinkNowStats &linkNowStats() { return gNoStats; }
// audio is silent here, but the sketch calls these, so they have to exist
static uint8_t g_emuVol = 7, g_emuMusic = 0;
void audioMusic(uint8_t id) { g_emuMusic = (id < MUS_COUNT) ? id : (uint8_t)MUS_NONE; }
uint8_t emuMusic() { return g_emuMusic; }
uint8_t audioMusicNow() { return g_emuMusic; }
void audioSetVolume(uint8_t v) { g_emuVol = v > 10 ? 10 : v; }
uint8_t audioVolume() { return g_emuVol; }
static bool g_emuSnd = true, g_emuMus = true;
void audioSetEnabled(bool on) { g_emuSnd = on; }
bool audioEnabled() { return g_emuSnd; }
void audioSetMusicOn(bool on) { g_emuMus = on; }
bool audioMusicOn() { return g_emuMus; }

// Why the last run ended. The tests link this file but not main_sdl.cpp, so the
// state lives here and the GUI sets it after reading a simulated crash.
static int g_resetReason = ESP_RST_POWERON;
esp_reset_reason_t emuResetReason() { return g_resetReason; }
void emuSetResetReason(int r) { g_resetReason = r; }
// Step counter stubs: the emulator has no accelerometer.
#include "imustep.h"
void imuStepsBegin() {}
void imuStepsPump(uint32_t) {}
uint16_t imuStepsTake() { return 0; }
bool imuStepsOk() { return false; }

// SD daily backup: no card in the emulator, so these do nothing.
void sdBackupDelete() {}
bool sdBackupRestoreFresh() { return false; }
void sdBackupTick(uint32_t, uint32_t) {}

uint32_t premiumFileSize(int16_t dex) {
  if (dex < 1 || dex > 999) return 0;
  char name[24];
  snprintf(name, sizeof(name), "/q%03u.bin", (unsigned)dex);
  FILE *f = fopen((g_spriteDir + name).c_str(), "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  const long n = ftell(f);
  fclose(f);
  return n > 0 ? (uint32_t)n : 0;
}
