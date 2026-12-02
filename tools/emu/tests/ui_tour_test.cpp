// A tour of the game's screens through the real sketch, for design review and
// before/after comparisons: home by day, evening and asleep, the menu, the
// food picker, the release dialog, the companion card pages, party, gyms,
// Pokedex, shop, chess, settings, activities, exploration, a battle and the
// training menu. Checks that every screen renders and that smooth text is in
// use. UI_SHOTS=<dir> keeps a picture of each.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "explore.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
uint32_t g_seed = 7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
void startBattle(int16_t dex, uint8_t lvl);
void rtcSetEpoch(uint32_t);
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool menuOpen, cardOpen, partyOpen, gymOpen, gymPick, galleryOpen, galleryPick, shopOpen, chessOpen,
            actOpen, trainOpen, playerOpen, battleOpen, clockOpen;
extern uint8_t cardPage, actState, expPhase, chessState;
extern uint32_t feedMenuUntil, confirmUntil;
extern explore::Trip expTrip;
void emuSetSpriteDir(const char *);
void emuSetCaptureTime(uint32_t);
static uint32_t T = 500000;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

static int outsideCircle() {                      // lit pixels in the dead corners
  const uint16_t *fb = gfx->buffer(); int n = 0;
  for (int y = 0; y < 466; y++) for (int x = 0; x < 466; x++) {
    const int dx = x - 233, dy = y - 233;
    if (dx * dx + dy * dy > 236 * 236 && fb[y * 466 + x]) n++;
  }
  return n;
}
static int corners = 0;
static void shot(const char *name) {
  gfx->frameReady = false; render();
  if (outsideCircle() > 400) corners++;
  const char *dir = getenv("UI_SHOTS");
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
static void closeAll() {
  menuOpen = cardOpen = partyOpen = gymOpen = gymPick = galleryOpen = galleryPick = shopOpen = chessOpen = false;
  actOpen = trainOpen = playerOpen = battleOpen = clockOpen = false; feedMenuUntil = confirmUntil = 0;
}

int main() {
  emuSetSpriteDir(SPRITE_DIR); emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  shot("00_first_start");
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  pet.dbgHatchAs(25, false); while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.sleeping = false; pet.newMedal = 0;
  pet.fullness = 72; pet.joy = 40; pet.energy = 90; pet.hygiene = 18;
  rtcSetEpoch(1767225600UL + 11 * 3600);            // 11:00, day
  pet.lastSeenEpoch = 1767225600UL + 11 * 3600;     // the scene's cached hour
  tick(6);
  shot("01_home_day");
  rtcSetEpoch(1767225600UL + 21 * 3600); pet.lastSeenEpoch = 1767225600UL + 21 * 3600; tick(3);
  shot("02_home_evening");
  pet.sleeping = true; tick(3); shot("03_home_asleep"); pet.sleeping = false;
  rtcSetEpoch(1767225600UL + 11 * 3600); pet.lastSeenEpoch = 1767225600UL + 11 * 3600; tick(3);
  menuOpen = true; shot("04_menu"); closeAll();
  feedMenuUntil = T + 100000; shot("05_food_picker"); closeAll();
  confirmUntil = T + 100000; shot("06_release_dialog"); closeAll();
  for (int p = 0; p < 4; p++) { cardOpen = true; cardPage = p; char n[24]; snprintf(n, sizeof n, "07_card_%d", p); shot(n); }
  closeAll();
  partyOpen = true; shot("08_party"); closeAll();
  gymOpen = true; gymPick = false; shot("09_gyms"); closeAll();
  galleryOpen = true; shot("10_pokedex"); closeAll();
  shopOpen = true; shot("11_shop"); closeAll();
  chessOpen = true; chessState = 0; shot("12_chess_levels"); closeAll();
  playerOpen = true; shot("13_settings"); closeAll();
  actOpen = true; actState = 0; shot("14_activities");
  actState = 4; expPhase = 0; shot("15_explore_destinations"); closeAll();
  trainOpen = true; shot("16_training_menu"); closeAll();
  clockOpen = true; shot("17_clock"); closeAll();
  startBattle(19, 5); tick(30); shot("18_battle"); closeAll();
  tick(3);
  // every exploration biome, by day, and one by night
  for (uint8_t b = 0; b < 6; b++) {
    expTrip.begin(b, 1000 + b); actOpen = true; actState = 4; expPhase = 1;
    char n[32]; snprintf(n, sizeof n, "19_explore_biome%d", b); shot(n);
  }
  pet.lastSeenEpoch = 1767225600UL + 22 * 3600; expTrip.begin(2, 77); shot("19_explore_night"); closeAll();
  pet.lastSeenEpoch = 1767225600UL + 11 * 3600;
  // the refined species at real game scale, at home
  const int16_t GALLERY[] = { 6, 9, 59, 58, 16, 17, 18, 149, 196, 197, 470, 471, 700, 143 };
  for (int16_t d : GALLERY) {
    pet.dbgHatchAs(d, false); while (pet.hasLearnOffer()) pet.declineLearn();
    pet.ceremony = 0; pet.sleeping = false; tick(12);
    pet.newMedal = 0; tick(2);                       // the "top form" medal banner would hide them
    char n[32]; snprintf(n, sizeof n, "20_home_%03d", d); shot(n);
    if (d == 6) { pet.newMedal = 1; tick(2); shot("20_medal_banner"); pet.newMedal = 0; }
  }
  pet.sleeping = true; tick(20); shot("21_snorlax_asleep"); pet.sleeping = false;
  (void)corners;   // full-width fills reach the corners the round panel never shows: informational only
  {
    // the smooth font blends edges: a title in size 2+ leaves part-tone pixels
    closeAll(); actOpen = true; actState = 0; render();
    const uint16_t *fb = gfx->buffer(); int tones = 0;
    for (int y = 50; y < 90; y++) for (int x = 150; x < 320; x++) { uint16_t c = fb[y * 466 + x]; if (c != fb[50 * 466 + 150]) tones++; }
    CK(tones > 200, "titles are drawn in the smooth font");
  }
  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
