// Living Companion V1 -- creative-review clips.
//
// Drives the REAL sketch (real render(), loop(), onTap(), real sprite pack) on
// a hand-driven clock and writes raw RGB frames, so the motion can be judged as
// motion. Deterministic: the same arguments always produce the same frames.
//
//   companion_clips <scenario> find            -> prints the frame of the key event
//   companion_clips <scenario> rec <a> <b> <fps> <outfile>
//
// make_gifs.py turns the raw files into animated GIFs. Nothing here is part of
// the firmware or the regression suite.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "sdmon.h"
#include "companion.h"
#include "audio.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
uint32_t g_seed = 91; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t); void startBattle(int16_t, uint8_t);
void emuSetCaptureTime(uint32_t); void emuSetSpriteDir(const char *);
uint8_t emuBehMode(); uint8_t emuBehAct(); uint8_t emuBehFx();
extern uint8_t g_emuSfxLog[64]; extern uint32_t g_emuSfxCount;
extern Arduino_Canvas *gfx;
extern Pet pet; extern PmdMon pmd;
extern companion::Overlay cmpOv; extern companion::Greeter cmpGreet; extern companion::Director cmpDir;
extern uint32_t lastInteract, bathUntil, feedMenuUntil;
extern bool menuOpen, battleOpen, gameOpen, sackOpen;
extern uint8_t choiceKind;

static uint32_t T = 3000000;
static FILE *out = nullptr;
static int frameNo = 0, recA = 0, recB = 0, frameMs = 66;
static bool recording = false;
static int eventFrame = -1;

static void writeFrame() {
  const uint16_t *fb = gfx->buffer();
  static uint8_t row[466 * 3];
  for (int y = 0; y < 466; y++) {
    for (int x = 0; x < 466; x++) {
      const uint16_t c = fb[y * 466 + x];
      uint8_t r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
      const int dx = x - 233, dy = y - 233;
      if (dx * dx + dy * dy > 233 * 233) r = g = b = 0;          // the real panel is round
      row[x * 3] = r; row[x * 3 + 1] = g; row[x * 3 + 2] = b;
    }
    fwrite(row, 1, sizeof row, out);
  }
}
// One frame of game time. Frames run at frameMs; recording keeps [recA, recB).
static void frame(uint32_t extraKeep = 0) {
  (void)extraKeep;
  T += frameMs; emuSetCaptureTime(T); loop(); render();
  if (recording && frameNo >= recA && frameNo < recB) writeFrame();
  frameNo++;
}
static void frames(int n) { for (int i = 0; i < n; i++) frame(); }
static void jump(uint32_t ms) { T += ms; emuSetCaptureTime(T); loop(); }      // time passes unseen
static void calm() {
  pet.fullness = pet.joy = pet.energy = pet.hygiene = 100; pet.poops = 0;
  pet.sleeping = false; pet.sleepAuto = SLEEP_NONE;
  menuOpen = battleOpen = gameOpen = sackOpen = false; bathUntil = 0; feedMenuUntil = 0; choiceKind = 0;
}
static void mark() { if (eventFrame < 0) eventFrame = frameNo; }

static void prepare() {
  emuSetSpriteDir(getenv("SPRITES") ? getenv("SPRITES") : SPRITE_DIR);   // SPRITES=<dir> records another pack (A3 vs A3.1)
  emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(1);
  // SPECIES=<dex> records another premium species (default Bulbasaur)
  pet.dbgHatchAs(getenv("SPECIES") ? atoi(getenv("SPECIES")) : 1, false); pet.newMedal = 0;
  pet.ageMinutes = 7UL * MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.dbgSetSeen(13UL * 3600);     // midday: a consistent scene
  calm(); frames(10);
}

// ------------------------------------------------------------------ scenarios
static void sIdle() {                                // 30 s of ordinary life
  for (int i = 0; i < 30 * 15; i++) { frame(); calm(); if (emuBehMode() == 2) mark(); }
}
static void sGreeting() {                            // come home after an hour
  for (int i = 0; i < 30; i++) { frame(); calm(); }
  lastInteract = T; jump(35 * 60 * 1000UL); calm();  // 35 minutes away...
  pet.dbgSetSeen(13UL * 3600); pet.newMedal = 0;       // (same midday scene, no medal banner over the creature)
  lastInteract = T;                                  // ...and the first touch back
  mark();
  for (int i = 0; i < 6 * 15; i++) { frame(); calm(); }
}
static void sPetting() {                             // two pats
  for (int i = 0; i < 25; i++) { frame(); calm(); }
  mark(); lastInteract = T; onTap(233, 200);
  for (int i = 0; i < 55; i++) { frame(); calm(); }
  lastInteract = T; onTap(233, 200);
  for (int i = 0; i < 60; i++) { frame(); calm(); }
}
static void sHungry() {                              // hungry: starts when the berry first appears
  while (((T + 1500) % 11000) >= 50) T += 50;      // so the berry first appears about 1.5 s in
  for (int i = 0; i < 16 * 15; i++) {
    frame(); calm(); pet.fullness = 20;
    if (companion::cuePhase(T, 11000, 2600) >= 0) mark();
  }
}
static void sSleepy() {                              // sleepy: run until it nods off, show the lead-up
  for (int i = 0; i < 45 * 15; i++) {
    frame(); calm(); pet.energy = 20;
    if (emuBehMode() == 2 && emuBehAct() == PMD_SLEEP) mark();
  }
}
static void sDirty() {
  for (int i = 0; i < 45 * 15; i++) {
    frame(); calm(); pet.hygiene = 20;
    if (emuBehMode() == 2 && emuBehFx() == companion::FX_SHAKE) mark();
  }
}
static void sReturnWin() {                           // a battle won, back home
  calm(); startBattle(19, 8);
  for (int i = 0; i < 22; i++) { frame(); }
  pet.noteActivity(true); battleOpen = false; calm();
  mark();
  for (int i = 0; i < 6 * 15; i++) { frame(); calm(); }
}
static void sReturnLoss() {                          // a battle lost, back home
  calm(); startBattle(19, 8);
  for (int i = 0; i < 22; i++) { frame(); }
  pet.noteActivity(false); battleOpen = false; calm();
  mark();
  for (int i = 0; i < 6 * 15; i++) { frame(); calm(); }
}


// Power-on after a long absence, from a saved game: the real boot path
// (setup -> Pet::syncClock -> Greeter::bootAway), then the first frames.
static void loadNvs(const char *path) {
  FILE *f = fopen(path, "rb"); if (!f) return;
  uint32_t n = 0; if (fread(&n, 4, 1, f) != 1) { fclose(f); return; }
  for (uint32_t i = 0; i < n; i++) {
    uint32_t kl = 0, vl = 0;
    if (fread(&kl, 4, 1, f) != 1 || kl > 64) break;
    std::string k(kl, 0); if (fread(&k[0], 1, kl, f) != kl) break;
    if (fread(&vl, 4, 1, f) != 1 || vl > 4096) break;
    std::vector<uint8_t> v(vl); if (vl && fread(v.data(), 1, vl, f) != vl) break;
    nvs()[k] = v;
  }
  fclose(f);
}
// Premium-review scenarios (they work with the PMD sprite too, for comparison).
void startBath(); void emuWalkPilot(int, bool, uint32_t);
static void sSleep() {                               // bedtime, a few breaths, waking
  for (int i = 0; i < 15; i++) { frame(); calm(); }
  mark(); pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER;
  for (int i = 0; i < 6 * 15; i++) { frame(); pet.sleeping = true; }
  pet.sleeping = false; pet.sleepAuto = SLEEP_NONE;
  for (int i = 0; i < 3 * 15; i++) { frame(); calm(); }
}
static void sEat() {
  for (int i = 0; i < 15; i++) { frame(); calm(); }
  mark(); pet.fullness = 40; pet.feedBerry(0);
  for (int i = 0; i < 6 * 15; i++) frame();
}
static void sBath() {
  for (int i = 0; i < 15; i++) { frame(); calm(); }
  mark(); pet.hygiene = 30; startBath();
  for (int i = 0; i < 7 * 15; i++) frame();
}
static void sWalk() {                                // across the room and back
  for (int i = 0; i < 10; i++) { frame(); calm(); }
  mark(); emuWalkPilot(170, true, 0);
  for (int i = 0; i < 7 * 15; i++) { frame(); calm(); }
  emuWalkPilot(300, false, 0);
  for (int i = 0; i < 7 * 15; i++) { frame(); calm(); }
}
static void sBattle() {
  calm(); startBattle(19, 8);
  mark();
  for (int i = 0; i < 12 * 15; i++) frame();
}
static void sNight() {                               // the same idle in the night room
  pet.dbgSetSeen(22UL * 3600);
  mark();
  for (int i = 0; i < 12 * 15; i++) { frame(); calm(); pet.dbgSetSeen(22UL * 3600); }
}

// The real evolve action: the flash with both forms, then the new form's first moments.
void startEvolution();
static void sEvolve() {
  for (int i = 0; i < 15; i++) { frame(); calm(); }
  pet.ageMinutes = (uint32_t)(DEX_TBL[pet.speciesId].evolveLevel + 2) * MINUTES_PER_LEVEL;
  pet.careMistakes = 0; pet.newMedal = 0;
  while (pet.hasLearnOffer()) pet.declineLearn();
  mark(); startEvolution();
  while (pet.evolving()) { pet.newMedal = 0; while (pet.hasLearnOffer()) pet.declineLearn(); frame(); }
  for (int i = 0; i < 4 * 15; i++) { pet.newMedal = 0; while (pet.hasLearnOffer()) pet.declineLearn(); frame(); calm(); }
}

static void sBootAway() {
  for (int i = 0; i < 6 * 15; i++) {
    frame();
    if (cmpOv.active(T) && cmpOv.cur.kind == companion::RX_GREET) mark();
  }
}
// ------------------------------------------------------------------ playable seeds
// Writes an emulator save (the same format main_sdl.cpp reads) holding a Lv8
// Bulbasaur in a chosen state, so the playable build can start straight at the
// behaviour under review:  calm | hungry | sleepy | dirty | away (2 h absence).
#include <ctime>
static int seedSave(const char *state, const char *path) {
  prepare();
  calm();
  if (!strcmp(state, "hungry")) pet.fullness = 20;
  else if (!strcmp(state, "sleepy")) pet.energy = 20;
  else if (!strcmp(state, "dirty")) pet.hygiene = 20;
  else if (!strcmp(state, "evolve") && DEX_TBL[pet.speciesId].evolveLevel) {
    // old enough to evolve and well cared for: the evolution starts soon after launch
    pet.ageMinutes = (uint32_t)DEX_TBL[pet.speciesId].evolveLevel * MINUTES_PER_LEVEL;
    pet.careMistakes = 0;
    while (pet.hasLearnOffer()) pet.declineLearn();
  }
  else if (strcmp(state, "calm") && strcmp(state, "away") && strcmp(state, "awayhost")) return 2;
  const bool awayHost = !strcmp(state, "awayhost");     // for the host-test clock (epoch = seconds since start)
  const bool away = !strcmp(state, "away") || awayHost;
  // the sketch seeds a virgin RTC to 2026-01-01 00:00 UTC (1767225600), so "two hours
  // ago" is measured from there
  pet.setClock(awayHost ? 100UL : away ? 1767225600UL - 2 * 3600 : 13UL * 3600);   // saves the pet
  if (!away) nvs().erase("seen");     // no clock yet: the first launch applies no offline time
  FILE *f = fopen(path, "wb");
  if (!f) return 3;
  uint32_t n = nvs().size();
  fwrite(&n, 4, 1, f);
  for (auto &kv : nvs()) {
    uint32_t kl = kv.first.size(), vl = kv.second.size();
    fwrite(&kl, 4, 1, f); fwrite(kv.first.data(), 1, kl, f);
    fwrite(&vl, 4, 1, f); if (vl) fwrite(kv.second.data(), 1, vl, f);
  }
  fclose(f);
  return 0;
}
int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "usage: %s scenario find | rec a b fps outfile\n", argv[0]); return 2; }
  const char *name = argv[1];
  extern bool g_emuFailPremiumAlloc;
  g_emuFailPremiumAlloc = getenv("NOPREMIUM") != nullptr;   // record the PMD sprite for comparison
  if (!strcmp(name, "seed") && argc >= 4) return seedSave(argv[2], argv[3]);
  const bool rec = !strcmp(argv[2], "rec");
  if (rec) {
    recA = atoi(argv[3]); recB = atoi(argv[4]);
    frameMs = 1000 / atoi(argv[5]);
    out = fopen(argv[6], "wb"); if (!out) return 3;
    recording = true;
  }
  if (!strcmp(name, "bootaway")) {                       // a saved game, powered on after 2 hours off
    T = 10000000;                                        // the host RTC counts seconds since start: 10000 s
    emuSetSpriteDir(getenv("SPRITES") ? getenv("SPRITES") : SPRITE_DIR); emuSetCaptureTime(T);
    loadNvs(getenv("SEED") ? getenv("SEED") : "away.nvs");
    setup();
  } else prepare();
  frameNo = 0; eventFrame = -1;
  if (!strcmp(name, "idle")) sIdle();
  else if (!strcmp(name, "greeting")) sGreeting();
  else if (!strcmp(name, "petting")) sPetting();
  else if (!strcmp(name, "hungry")) sHungry();
  else if (!strcmp(name, "sleepy")) sSleepy();
  else if (!strcmp(name, "dirty")) sDirty();
  else if (!strcmp(name, "return_win")) sReturnWin();
  else if (!strcmp(name, "return_loss")) sReturnLoss();
  else if (!strcmp(name, "bootaway")) sBootAway();
  else if (!strcmp(name, "sleep")) sSleep();
  else if (!strcmp(name, "eat")) sEat();
  else if (!strcmp(name, "bath")) sBath();
  else if (!strcmp(name, "walk")) sWalk();
  else if (!strcmp(name, "battle")) sBattle();
  else if (!strcmp(name, "night")) sNight();
  else if (!strcmp(name, "evolve")) sEvolve();
  else { fprintf(stderr, "unknown scenario %s\n", name); return 2; }
  if (rec) fclose(out);
  else printf("%d %d\n", eventFrame, frameNo);
  return 0;
}
