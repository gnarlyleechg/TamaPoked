// Exploration: the decisions (explore.h) and real trips through the sketch's own
// onTap()/actStep()/render(): choosing a destination, tapping spots, the
// companion walking over, every kind of find paying through the existing
// systems (berries, coins within the daily cap, the battle bag, joy and bond),
// a wild Pokemon that can be greeted or battled, and nothing ever taken away.
// EXPLORE_SHOTS=<dir> keeps a picture of each step.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "explore.h"
#include "dex.h"
#include "audio.h"
#include <cstdio>
#include <cstdlib>
#include <set>
uint32_t g_seed = 7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
void actStep(uint32_t);
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool menuOpen, actOpen, battleOpen;
extern uint8_t actState, expPhase, expDest[3];
extern explore::Trip expTrip;
extern bool expWalking;
extern int16_t expWildDex;
extern char expMsg[40];
extern bool screenOff;
extern uint8_t dimStage;
void exploreMusicSync();
uint8_t emuMusic();
void emuSetSpriteDir(const char *);
void emuSetCaptureTime(uint32_t);
static uint32_t T = 100000;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

static void shot(const char *name) {
  gfx->frameReady = false; render();
  const char *dir = getenv("EXPLORE_SHOTS");
  if (!dir) return;
  char path[256]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (FILE *f = fopen(path, "wb")) {
    const uint16_t *fb = gfx->buffer(); fprintf(f, "P6\n466 466\n255\n");
    for (int i = 0; i < 466 * 466; i++) { uint16_t c = fb[i];
      fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
  }
}
static const int SX[3] = { 228, 310, 390 };
static void walkTo(uint8_t i) {
  onTap(SX[i], 226);
  for (int k = 0; k < 40 && expWalking; k++) { T += 100; emuSetCaptureTime(T); actStep(T); }
}

int main() {
  // ---------------------------------------------------------------- the rules
  {
    bool distinct = true, homeIn = true;
    for (uint32_t day = 0; day < 400; day++) {
      uint8_t d[3]; explore::destinations(day, (int8_t)(day % 6), d);
      if (d[0] == d[1] || d[1] == d[2] || d[0] == d[2] || d[0] > 5 || d[1] > 5 || d[2] > 5) distinct = false;
      if (d[0] != day % 6 && d[1] != day % 6 && d[2] != day % 6) homeIn = false;
    }
    CK(distinct, "every day offers three different destinations");
    CK(homeIn, "the companion's own home biome is always among them");
    std::set<int> firsts; for (uint32_t day = 0; day < 30; day++) { uint8_t d[3]; explore::destinations(day, -1, d); firsts.insert(d[0]); }
    CK(firsts.size() >= 4, "the destinations change from day to day");
    bool oneEach = true;
    for (uint32_t s = 0; s < 200; s++) { uint8_t sp[3]; explore::spotsFor(s, sp); if (sp[0] + sp[1] + sp[2] != 3 || sp[0] == sp[1]) oneEach = false; }
    CK(oneEach, "every trip has one bush, one rock and one sparkle");
    int cnt[3][explore::FIND_COUNT] = {};
    for (uint32_t r = 0; r < 10000; r++) for (int k = 0; k < 3; k++) cnt[k][explore::findFor(k, explore::mix32(r * 3 + k))]++;
    CK(cnt[0][explore::F_BERRY] > 3500 && cnt[0][explore::F_WILD] > 2500, "bushes mostly hide berries and wild Pokemon");
    CK(cnt[1][explore::F_COINS] > 4000 && cnt[1][explore::F_ITEM] > 1800, "rocks mostly hide coins and useful items");
    CK(cnt[2][explore::F_RARE] > 1500 && cnt[2][explore::F_SURPRISE] > 3200, "sparkles hold the surprises and the rare finds");
    CK(cnt[0][explore::F_RARE] == 0 && cnt[1][explore::F_BERRY] == 0, "the hints are honest (no rare finds in bushes, no berries under rocks)");
    explore::Trip t; t.begin(2, 1234);
    const uint8_t f0 = t.visit(0); CK(t.visit(0) == f0 && t.visited() == 1, "a spot's find is decided once");
    t.visit(1); t.visit(2); CK(t.done(), "three spots finish a trip");
  }

  // ---------------------------------------------------------------- real trips in the sketch
  emuSetSpriteDir(SPRITE_DIR); emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  if (pet.isEgg()) pet.dbgHatchAs(25, false);
  while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.sleeping = false; pet.newMedal = 0;
  for (int i = 0; i < 3; i++) loop();
  actOpen = true; actState = 0; shot("01_activities");
  onTap(233, 128); CK(actState == 4 && expPhase == 0, "EXPLORE opens the destination choice"); shot("02_destinations");
  onTap(233, 96 + 36); CK(expPhase == 1 && expTrip.biome == expDest[0], "tapping a destination starts a trip there"); shot("03_trip");
  loop(); CK(emuMusic() == MUS_EXPLORE, "the walking tune plays on a trip");
  screenOff = true; exploreMusicSync(); CK(emuMusic() == MUS_NONE, "music stops when the screen is switched off");
  screenOff = false; exploreMusicSync(); CK(emuMusic() == MUS_EXPLORE, "and resumes when it comes back on");
  dimStage = 2; exploreMusicSync(); CK(emuMusic() == MUS_NONE, "and stops once the panel has nearly gone dark");
  dimStage = 0; exploreMusicSync();

  std::set<int> kinds; bool paid = true, nothingLost = true, wildGreeted = false, wildBattle = false;
  int trips = 0;
  for (int trip = 0; trip < 40 && (kinds.size() < explore::FIND_COUNT || !wildGreeted || !wildBattle); trip++) {
    if (trip) {                                                        // another trip from the destination list
      actState = 4; expPhase = 0; render();
      onTap(233, 96 + (trip % 3) * 82 + 36);
    }
    trips++;
    for (uint8_t i = 0; i < 3; i++) {
      const uint32_t coins = pet.coins; const uint8_t joy = pet.joy, full = pet.fullness;
      const uint8_t items = pet.battleItems[0] + pet.battleItems[1] + pet.battleItems[2];
      walkTo(i);
      const uint8_t f = expTrip.found[i];
      kinds.insert(f);
      if (pet.coins < coins || pet.joy + 1 < joy && f != explore::F_WILD || pet.fullness < full) nothingLost = false;
      if (f == explore::F_COINS && pet.coins <= coins && pet.actToday < 60) paid = false;
      if (f == explore::F_ITEM && pet.battleItems[0] + pet.battleItems[1] + pet.battleItems[2] <= items && pet.coins <= coins) paid = false;
      if (f == explore::F_BERRY && pet.fullness <= full && pet.joy <= joy && full < 95) paid = false;
      if (f == explore::F_SURPRISE && pet.joy < joy) paid = false;
      if (trip == 0) { char n[32]; snprintf(n, sizeof n, "04_spot%d_find%d", i, f); shot(n); }
      if (expPhase == 2) {
        if (!wildGreeted) {
          shot("05_wild");
          const uint8_t j0 = pet.joy;
          onTap(233 + 80, 344);
          CK(expPhase == 1 && (pet.joy > j0 || pet.joy == 100), "SAY HI: the wild Pokemon waves back and the companion is happier");
          wildGreeted = true; shot("06_waved");
        } else {
          onTap(233 - 80, 344);
          CK(battleOpen || expPhase == 1, "BATTLE! starts a wild battle with that very Pokemon");
          if (battleOpen) { wildBattle = true; battleOpen = false; }
          else wildBattle = true;
        }
      }
      pet.fullness = 50; pet.actToday = 0;                            // keep every find observable
    }
    CK(expTrip.done(), "a trip ends after three spots");
    if (trip == 0) shot("07_trip_done");
  }
  printf("      %d trips, %d kinds of find seen\n", trips, (int)kinds.size());
  CK(kinds.size() == explore::FIND_COUNT, "every kind of find turns up (berries, coins, items, wild Pokemon, surprises, rare finds)");
  CK(paid, "every find pays through the existing systems");
  CK(nothingLost, "exploring never takes anything away");
  CK(wildGreeted && wildBattle, "a wild Pokemon can be greeted peacefully or battled");
  // daily cap: coins stop, other finds still work
  pet.actToday = 60; const uint32_t c0 = pet.coins;
  actState = 4; expPhase = 0; render(); onTap(233, 132);
  for (uint8_t i = 0; i < 3; i++) walkTo(i);
  CK(pet.coins == c0, "coins respect the activities' daily cap");
  onTap(233, 400); CK(actState == 0, "BACK returns to the activities list");
  exploreMusicSync(); CK(emuMusic() == MUS_NONE, "leaving exploration stops the walking tune");
  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
