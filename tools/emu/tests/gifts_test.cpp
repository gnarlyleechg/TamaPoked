// Daily discoveries: the rules (gifts.h) and the real thing in the sketch -- a
// gift box waits beside the companion once a day, opening it pays through the
// existing systems and the box is gone until tomorrow; a day away is simply no
// gift (nothing missed, no streak); treasures collect on the shelf from rare
// exploration finds and gifts; a favourite activity cheers. Saves survive a
// reboot. GIFT_SHOTS=<dir> keeps pictures.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "gifts.h"
#include "explore.h"
#include <cstdio>
#include <cstdlib>
uint32_t g_seed = 7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool actOpen, menuOpen;
extern uint8_t actState, expPhase;
extern char giftMsg[40];
bool giftWaiting();
void openGift();
uint32_t rtcEpoch();
void rtcSetEpoch(uint32_t);
void emuSetSpriteDir(const char *);
void emuSetCaptureTime(uint32_t);
static uint32_t T = 300000;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)
static void shot(const char *name) {
  gfx->frameReady = false; render();
  const char *dir = getenv("GIFT_SHOTS");
  if (!dir) return;
  char path[256]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (FILE *f = fopen(path, "wb")) {
    const uint16_t *fb = gfx->buffer(); fprintf(f, "P6\n466 466\n255\n");
    for (int i = 0; i < 466 * 466; i++) { uint16_t c = fb[i];
      fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
  }
}
static void tick(int n) { for (int i = 0; i < n; i++) { T += 100; emuSetCaptureTime(T); loop(); } }

int main() {
  // ---------------------------------------------------------------- the rules
  {
    CK(gifts::waiting(100, 99) && !gifts::waiting(100, 100) && !gifts::waiting(0, 5), "a gift waits once a day (and never without a clock)");
    CK(!gifts::waiting(99, 100) && !gifts::waiting(80, 100), "setting the clock back does not hand out another gift");
    CK(gifts::waiting(100, 400), "a clock corrected from a wrong far-future date is forgiven");
    bool stable = true; int kinds[gifts::GIFT_KINDS] = {};
    for (uint32_t d = 1; d < 2000; d++) { if (gifts::giftFor(d, 0) != gifts::giftFor(d, 0)) stable = false; kinds[gifts::giftFor(d, 0)]++; }
    CK(stable, "a day's gift is the same whenever it is opened");
    CK(kinds[gifts::G_TREASURE] > 250 && kinds[gifts::G_BERRY] > 350 && kinds[gifts::G_COINS] > 550 && kinds[gifts::G_POTION] > 250,
       "gifts vary: berries, coins, potions and now and then a treasure");
    int treasureWhenFull = 0; for (uint32_t d = 1; d < 500; d++) treasureWhenFull += gifts::giftFor(d, 0xFFFFFFu) == gifts::G_TREASURE;
    CK(treasureWhenFull == 0, "no treasure gifts once the collection is complete");
    uint32_t m = 0; bool fill = true;
    for (int i = 0; i < 4; i++) { uint8_t t = gifts::newTreasure(m, 3, i * 7); if (t == 0xFF || gifts::treasureBiome(t) != 3 || gifts::has(m, t)) fill = false; m |= 1u << t; }
    CK(fill && gifts::newTreasure(m, 3, 1) == 0xFF, "each place has four treasures, found one at a time, never twice");
    CK(gifts::count(0x00FFFFFFu) == gifts::TREASURES, "24 treasures in all");
    CK(gifts::favourite(2) == gifts::FAV_PENALTY && gifts::favourite(4) == gifts::FAV_EXPLORE && gifts::favourite(5) == gifts::FAV_BATTLE,
       "each personality has a favourite activity");
  }

  // ---------------------------------------------------------------- the sketch
  emuSetSpriteDir(SPRITE_DIR); emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  pet.dbgHatchAs(25, false); while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.sleeping = false; pet.newMedal = 0; pet.giftDay = 0;
  rtcSetEpoch(1767225600UL + 13 * 3600);   // a set clock: 2026-01-01 13:00
  tick(8);
  const uint32_t today = rtcEpoch() / 86400;
  printf("      (diag) epoch %u today %u giftDay %u sleeping %d egg %d evolving %d ceremony %d\n", (unsigned)rtcEpoch(), (unsigned)today,
         (unsigned)pet.giftDay, pet.sleeping, pet.isEgg(), pet.evolving(), pet.ceremony);
  CK(giftWaiting(), "a gift box waits beside the companion"); shot("01_gift_waiting");
  const uint32_t coins = pet.coins; const uint8_t items = pet.battleItems[0], full = pet.fullness, joy = pet.joy; const uint32_t tr = pet.treasures;
  onTap(128, 254);                                   // the box
  tick(3);
  CK(pet.giftDay == today && !giftWaiting(), "tapping it opens it, and it is gone for today");
  CK(pet.coins > coins || pet.battleItems[0] > items || pet.fullness > full || pet.treasures != tr || pet.joy > joy,
     "the gift pays through the existing systems");
  printf("      gift: %s\n", giftMsg);
  shot("02_gift_opened");
  // reboot: still opened today
  setup(); tick(4);
  CK(pet.giftDay == today && !giftWaiting(), "an opened gift stays opened after a restart (saved)");
  // three days later: one gift waiting, nothing lost for the days away
  const uint32_t c2 = pet.coins; const uint8_t j2 = pet.joy;
  rtcSetEpoch(rtcEpoch() + 3 * 86400); tick(4);
  CK(giftWaiting() && pet.coins >= c2, "after days away there is simply a new gift, nothing missed or taken");
  (void)j2;
  // the treasure shelf
  pet.treasures = (1u << 0) | (1u << 5) | (1u << 13) | (1u << 22); pet.flushSave();
  actOpen = true; actState = 4; expPhase = 0; shot("03_destinations");
  onTap(233, 330); CK(expPhase == 3, "TREASURES opens the shelf"); shot("04_shelf");
  onTap(233 - 105 + 70, 104 + 46); shot("05_shelf_pick");
  onTap(233, 412); CK(expPhase == 0, "BACK from the shelf returns to the destinations");
  // a rare find on a trip becomes a treasure from that place
  {
    explore::Trip t; int tries = 0;
    for (uint32_t s = 0; s < 4000 && tries < 1; s++) { t.begin(1, s); for (uint8_t i = 0; i < 3; i++) if (t.visit(i) == explore::F_RARE) tries++; }
    CK(tries > 0, "(setup) rare finds exist");
  }
  // a favourite activity cheers (energetic Pikachu loves penalty kicks)
  actState = 0; render(); pet.joy = 50;
  onTap(233, 303);
  CK(actState == 3 && pet.joy > 50, "starting its favourite activity makes it happier");
  shot("06_favourite");
  // A9 reliability: the collection is saved and comes back after a restart
  { const uint32_t had = pet.treasures; pet.saveNow(); setup(); tick(4);
    CK(pet.treasures == had && had != 0, "the treasure collection survives a restart"); }
  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
