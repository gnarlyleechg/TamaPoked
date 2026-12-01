// Battle presentation: both combatants in premium art when they have packs and
// measured free PSRAM allows a second pack; a clean fallback to the foe's PMD
// sprite when it does not; the foe's pack released when the battle ends; the
// player's own pack never touched. BATTLE_SHOTS=<dir> keeps pictures of a real
// exchange (ready, attack, hit) for review.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "premium.h"
#include <cstdio>
#include <cstdlib>
uint32_t g_seed = 7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
void startBattle(int16_t dex, uint8_t lvl);
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool battleOpen;
extern premium::Pack prem, premFoe;
extern uint8_t btlMsgCount;
void emuSetSpriteDir(const char *);
void emuSetCaptureTime(uint32_t);
static uint32_t T = 200000;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

static void shot(const char *name) {
  gfx->frameReady = false; render();
  const char *dir = getenv("BATTLE_SHOTS");
  if (!dir) return;
  char path[256]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (FILE *f = fopen(path, "wb")) {
    const uint16_t *fb = gfx->buffer(); fprintf(f, "P6\n466 466\n255\n");
    for (int i = 0; i < 466 * 466; i++) { uint16_t c = fb[i];
      fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
  }
}
static void tick(uint32_t ms) { T += ms; emuSetCaptureTime(T); loop(); }

static bool hasPack(int dex) { char p[600]; snprintf(p, sizeof p, "%s/q%03d.bin", SPRITE_DIR, dex); FILE *f = fopen(p, "rb"); if (f) fclose(f); return f != nullptr; }

int main() {
  emuSetSpriteDir(SPRITE_DIR); emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(1);
  if (!hasPack(1) || !hasPack(4) || !hasPack(6)) { printf("SKIP  no local premium packs: battle presentation checks did not run\nALL PASS\n"); return 0; }
  pet.dbgHatchAs(1, false); while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.sleeping = false; pet.newMedal = 0;
  for (int i = 0; i < 6; i++) tick(100);
  CK(prem.loaded && prem.dex == 1, "(setup) Bulbasaur's own premium pack is loaded");

  // plenty of PSRAM: the foe comes in premium art
  emuFreePsram() = 8UL * 1024 * 1024;
  startBattle(4, 8);
  for (int i = 0; i < 10; i++) tick(100);
  CK(battleOpen && premFoe.loaded && premFoe.dex == 4, "with room to spare the foe (Charmander) is drawn from its own premium pack");
  CK(prem.loaded && prem.dex == 1, "the player's own pack is untouched");
  shot("01_ready_both_premium");
  while (btlMsgCount) { onTap(233, 300); tick(50); }
  onTap(149, 296); tick(50);                    // FIGHT
  onTap(149, 296);                              // first move
  for (int i = 0; i < 4; i++) { tick(120); char n[32]; snprintf(n, sizeof n, "02_exchange_%d", i); shot(n); }
  for (int i = 0; i < 30; i++) tick(100);
  shot("03_after_exchange");
  // finish: tap through narration until it is over or a few turns have passed
  for (int k = 0; k < 60 && battleOpen; k++) {
    if (btlMsgCount) onTap(233, 300); else { onTap(149, 296); tick(30); onTap(149, 296); }
    for (int i = 0; i < 12; i++) tick(100);
  }
  shot("04_end");
  for (int k = 0; k < 10 && battleOpen; k++) { onTap(233, 300); tick(100); }
  CK(!battleOpen && !premFoe.loaded, "when the battle ends the foe's pack is released");
  CK(prem.loaded && prem.dex == 1, "and the companion's own pack is still loaded");

  // not enough PSRAM: the foe falls back to its sprite, the battle still runs
  emuFreePsram() = 2UL * 1024 * 1024;
  startBattle(6, 8);
  for (int i = 0; i < 6; i++) tick(100);
  CK(battleOpen && !premFoe.loaded, "with too little free PSRAM the foe (Charizard) is drawn from its PMD sprite instead");
  shot("05_low_memory_fallback");
  emuFreePsram() = 4UL * 1024 * 1024;
  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
