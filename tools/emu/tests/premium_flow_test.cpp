// The premium Bulbasaur through the REAL sketch: real loop()/render()/onTap(),
// the real companion, the real battle screen, a hand-driven clock.
//
// It needs the local-only premium pack (tools/sdcard/mons/q001.bin, never
// committed) next to the PMD fixture. Without it it reports SKIP.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "sdmon.h"
#include "companion.h"
#include "premium.h"
#include "audio.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <unistd.h>
bool pmdActBox(PmdMon &, uint8_t, uint8_t, int &, int &);
uint32_t g_seed = 91; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t); void startBattle(int16_t, uint8_t); void startBath();
void emuSetCaptureTime(uint32_t); void emuSetSpriteDir(const char *);
uint8_t emuBehMode(); float emuBehX(); void emuSetBehX(float); void emuWalkPilot(int, bool, uint32_t);
extern int emuLastPetPx, emuLastPetPy; extern uint8_t emuLastPetAct;
extern uint8_t emuLastPremAct; extern bool emuLastPremFlip;
extern int emuLastPremX0, emuLastPremY0, emuLastPremW, emuLastPremH;
extern bool g_emuFailPremiumAlloc;
extern premium::Mask premEvoSil;
void startEvolution();
extern Arduino_Canvas *gfx;
extern Pet pet; extern PmdMon pmd;
extern premium::Pack prem; extern premium::Director premDir;
extern companion::Overlay cmpOv; extern companion::Greeter cmpGreet;
extern uint32_t lastInteract, bathUntil, feedMenuUntil;
extern bool menuOpen, battleOpen, gameOpen, sackOpen, sdDirty, gNight;
extern uint8_t choiceKind;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

static uint32_t T = 3000000;
static void step(uint32_t ms) { T += ms; emuSetCaptureTime(T); loop(); render(); }
static void runFor(uint32_t ms, uint32_t dt = 100) { for (uint32_t e = 0; e < ms; e += dt) step(dt); }
static void calm() {
  pet.fullness = pet.joy = pet.energy = pet.hygiene = 100; pet.poops = 0;
  pet.sleeping = false; pet.sleepAuto = SLEEP_NONE; pet.dbgClearBondCooldown();
  menuOpen = battleOpen = gameOpen = sackOpen = false; bathUntil = 0; feedMenuUntil = 0; choiceKind = 0;
}
static void reload() { sdDirty = true; step(50); }
static bool copyFile(const std::string &from, const std::string &to, bool corrupt = false) {
  FILE *a = fopen(from.c_str(), "rb"); if (!a) return false;
  std::vector<uint8_t> d; int c; while ((c = fgetc(a)) != EOF) d.push_back((uint8_t)c); fclose(a);
  if (corrupt && d.size() > 1000) d[d.size() / 2] ^= 0x5A;
  FILE *b = fopen(to.c_str(), "wb"); if (!b) return false;
  fwrite(d.data(), 1, d.size(), b); fclose(b); return true;
}
// Every visible pixel of every home clip, at both ends of the measured floor band
// and in both facings: inside the panel, off the side buttons, below the text.
struct Geo { long checked = 0, outside = 0, onButtons = 0, onText = 0; };
static Geo geometry() {
  Geo g;
  for (int a = 0; a < premium::A_COUNT; a++) {
    if (!prem.has(a) || !premium::homeAct(a)) continue;
    const premium::ActInfo &ai = prem.acts[a];
    for (int f = 0; f < ai.frames; f++) {
      const uint8_t *img = prem.image(a, f);
      for (int cx : { (int)prem.floorLo, (int)prem.floorHi }) for (int flip = 0; flip < 2; flip++) {
        const int x0 = flip ? cx - (ai.w - 1 - ai.ax) : cx - ai.ax, y0 = 304 - ai.ay;
        for (int y = 0; y < ai.h; y++) for (int x = 0; x < ai.w; x++) {
          if (!img[y * ai.w + x] || prem.alpha[img[y * ai.w + x]] < 60) continue;
          const int sx = flip ? x0 + (ai.w - 1 - x) : x0 + x, sy = y0 + y;
          g.checked++;
          const int dx = sx - 233, dy = sy - 233;
          if (dx * dx + dy * dy > 231 * 231) g.outside++;
          if (sy >= 212 && sy <= 268 && (sx < 74 || sx > 392)) g.onButtons++;
          if (sy < 108) g.onText++;
        }
      }
    }
  }
  return g;
}
static bool hasPack(const std::string &dir, int dex) {
  char n[16]; snprintf(n, sizeof n, "/q%03d.bin", dex);
  FILE *f = fopen((dir + n).c_str(), "rb"); if (!f) return false; fclose(f); return true;
}

// a premium act seen in the next `ms` of play (or what played last)
static bool sees(uint8_t act, uint32_t ms, uint32_t dt = 50) {
  for (uint32_t e = 0; e < ms; e += dt) { step(dt); if (emuLastPremAct == act) return true; }
  return false;
}

int main() {
  const std::string dir = SPRITE_DIR;
  {
    FILE *f = fopen((dir + "/q001.bin").c_str(), "rb");
    if (!f) {
      printf("SKIP  no local premium pack (%s/q001.bin) -- premium_flow_test did not run\n", dir.c_str());
      printf("all good\n");
      return 0;
    }
    fclose(f);
  }
  emuSetSpriteDir(SPRITE_DIR);
  emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(1);
  pet.dbgHatchAs(1, false);
  pet.ageMinutes = 7UL * MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.dbgSetSeen(13UL * 3600);
  calm(); step(100);

  // ------------------------------------------------------------ it loads and draws
  CK(pmd.loaded && pmd.dex == 1, "(setup) the PMD Bulbasaur is loaded too: the companion decides in its terms");
  CK(prem.loaded && prem.dex == 1, "the premium Bulbasaur pack loads for a normal-coloured Bulbasaur");
  step(100);
  CK(emuLastPremAct != 0xFF && emuLastPremW > 100 && emuLastPremH > 100, "and the home screen draws it");
  {
    // the drawn box is native size: much more detailed than the 5x-zoomed PMD sprite
    int bw = 0, bh = 0;
    pmdActBox(pmd, PMD_IDLE, 5, bw, bh);
    printf("      premium idle %dx%d px native vs PMD %dx%d px (5x zoom)\n", emuLastPremW, emuLastPremH, bw, bh);
    CK(emuLastPremW >= bw, "the premium character is at least as large on screen as the old sprite");
  }

  // ------------------------------------------------------------ never leaves the panel, never covers the buttons
  {
    const Geo g = geometry();
    printf("      %ld visible pixels checked across every home clip, both ends of its floor band (%d..%d), both facings\n",
           g.checked, prem.floorLo, prem.floorHi);
    CK(g.outside == 0, "no visible pixel of any home clip ever leaves the round panel");
    CK(g.onButtons == 0, "and none ever covers the BATTLE or MENU button");
    CK(g.onText == 0, "and none ever reaches up into the name and status text");
  }

  // ------------------------------------------------------------ the companion's moments, in premium clips
  {
    calm(); cmpOv.cancel(); runFor(2000); calm();
    lastInteract = T; onTap(233, 200); step(50);
    CK(emuLastPremAct == premium::A_PETTED || emuLastPremAct == premium::A_NUZZLE, "a pat: it leans into your hand or nuzzles");
    const uint8_t first = emuLastPremAct;
    runFor(3000); calm();
    lastInteract = T; onTap(233, 200); step(50);
    CK(emuLastPremAct != first && (emuLastPremAct == premium::A_PETTED || emuLastPremAct == premium::A_NUZZLE),
       "the next pat answers the other way");
    runFor(3000); calm();

    cmpGreet = companion::Greeter(); cmpOv.cancel();
    lastInteract = T; step(35 * 60 * 1000UL); calm(); pet.dbgSetSeen(13UL * 3600); lastInteract = T;
    CK(sees(premium::A_GREET, 600), "coming home after 35 minutes: the welcome-home clip");
    runFor(3000); calm();

    pet.noteActivity(true); battleOpen = true; step(100); battleOpen = false;
    CK(sees(premium::A_VICTORY_HOME, 400), "back from a won battle: a happy bounce with its vines up");
    runFor(4000); calm();
    pet.noteActivity(false); battleOpen = true; step(100); battleOpen = false;
    CK(sees(premium::A_DEFEAT_HOME, 400), "back from a lost one: calm, then a small smile");
    runFor(4000); calm();
  }

  // ------------------------------------------------------------ sleep, with transitions
  {
    calm(); cmpOv.cancel(); runFor(1500); calm();
    pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER;
    CK(sees(premium::A_SETTLE, 300), "bedtime: it settles down first");
    bool slept = false;
    for (int i = 0; i < 60 && !slept; i++) { step(50); pet.sleeping = true; if (emuLastPremAct == premium::A_SLEEP) slept = true; }
    CK(slept, "then sleeps, breathing slowly");
    CK(gNight, "(the room goes to night while it sleeps)");
    CK(prem.night && prem.shown[1] != prem.pal[1], "and the character is lit for the night room too");
    pet.sleeping = false; pet.sleepAuto = SLEEP_NONE;
    CK(sees(premium::A_WAKE, 300), "waking: it blinks awake and gets up");
    runFor(2000); calm(); step(100);
    CK(!prem.night || gNight, "back in daylight the night tint is gone");
  }

  // ------------------------------------------------------------ walking, turning, stopping
  {
    calm(); cmpOv.cancel(); runFor(1500); calm();
    emuWalkPilot(200, true, 0);                 // walk to the right: the art faces left, so it turns first
    bool turned = false, walkedRight = false;
    for (int i = 0; i < 60; i++) {
      step(50); calm();
      if (emuLastPremAct == premium::A_TURN) turned = true;
      if (emuLastPremAct == premium::A_WALK && emuLastPremFlip) walkedRight = true;
    }
    CK(turned, "heading the other way: it turns round");
    CK(walkedRight, "and walks facing where it goes");
    bool stopped = false;
    for (int i = 0; i < 200 && !stopped; i++) { step(50); calm(); if (emuLastPremAct == premium::A_WALKSTOP) stopped = true; }
    CK(stopped, "arriving: it plants its feet");
  }

  // ------------------------------------------------------------ eating and the bath
  {
    calm(); cmpOv.cancel(); runFor(2000); calm();
    pet.fullness = 40; pet.feedBerry(0);
    CK(sees(premium::A_EAT, 300), "fed: a vine lifts a berry to its mouth");
    bool content = false;
    for (int i = 0; i < 200 && !content; i++) { step(50); if (emuLastPremAct == premium::A_CONTENT) content = true; }
    CK(content, "and when it is done, a contented sigh");
    runFor(2000); calm();
    pet.hygiene = 30; startBath();
    CK(sees(premium::A_BATH, 300), "bath time: it splashes about");
    bool shook = false;
    for (int i = 0; i < 120 && !shook; i++) { step(50); if (emuLastPremAct == premium::A_SHAKE) shook = true; }
    CK(shook, "out of the bath it shakes itself off");
    runFor(3000); calm();
  }

  // ------------------------------------------------------------ A3.1: pace, legibility, bath visibility
  {
    // the body advances exactly as fast as the planted feet travel back
    calm(); cmpOv.cancel(); runFor(1500); calm();
    emuWalkPilot(165, true, 0);
    bool steady = false;
    for (int i = 0; i < 80 && !steady; i++) { step(50); calm(); if (emuLastPremAct == premium::A_WALK) steady = true; }
    CK(steady, "(setup) it is walking at full stride");
    const float x0 = emuBehX(); const uint32_t t0 = T;
    for (int i = 0; i < 24; i++) { step(50); calm(); }
    const float perMs = (emuBehX() - x0) / (float)(T - t0);
    const float want = prem.walkPx / ((prem.floorHi - prem.floorLo) / 175.0f) / (float)prem.totalMs(premium::A_WALK);
    printf("      walk speed %.4f vs %.4f beh units per ms\n", perMs, want);
    CK(perMs > want * 0.95f && perMs < want * 1.05f, "the body travels at the speed the walk clip's planted feet move: no skating");
    emuWalkPilot(200, true, 0);                 // an about-face leaves the facing it had and turns
    float held = 0; bool sawTurn = false;
    for (int i = 0; i < 40; i++) {
      const float xb = emuBehX(); step(25); calm();
      if (emuLastPremAct == premium::A_TURN || emuLastPremAct == premium::A_WALKSTART) { sawTurn = true; held += emuBehX() - xb; }
    }
    CK(!sawTurn || held < 1.0f, "while it turns or steps off, the body stays put (feet planted)");
    runFor(3000); calm();

    // the species name and status line are legible on the day room
    {
      calm(); cmpOv.cancel(); pet.dbgSetSeen(13UL * 3600); runFor(600); calm();   // midday, so the day room and day text
      const uint16_t edge = (uint16_t)(((22 >> 3) << 11) | ((28 >> 2) << 5) | (44 >> 3));
      const uint16_t *fb = gfx->buffer();
      long dark = 0;
      for (int y = 40; y < 100; y++) for (int x = 60; x < 406; x++) if (fb[y * 466 + x] == edge) dark++;
      CK(dark > 400, "the day-time name and status text carry a dark edge, so they read against the painted room");
    }

    // a bath no longer buries the creature in opaque foam
    {
      auto whitePx = [&]() { long n = 0; const uint16_t *fb = gfx->buffer(); for (int y = 150; y < 320; y++) for (int x = 120; x < 350; x++) if (fb[y * 466 + x] == 0xFFFF) n++; return n; };
      calm(); cmpOv.cancel(); runFor(800); calm();
      pet.hygiene = 30; startBath();
      long premWhite = 0;
      for (int i = 0; i < 30; i++) { step(50); const long n = whitePx(); if (n > premWhite) premWhite = n; }
      runFor(3000); calm();
      g_emuFailPremiumAlloc = true; reload(); calm(); runFor(500); calm();
      pet.hygiene = 30; startBath();
      long pmdWhite = 0;
      for (int i = 0; i < 30; i++) { step(50); const long n = whitePx(); if (n > pmdWhite) pmdWhite = n; }
      runFor(3000); calm();
      g_emuFailPremiumAlloc = false; reload();
      printf("      peak white foam pixels over the creature: premium %ld, pixel sprite %ld\n", premWhite, pmdWhite);
      CK(prem.loaded, "(setup) premium is back after the comparison");
      CK(premWhite * 100 < pmdWhite * 45, "premium bath bubbles are see-through: far less of the creature is covered than by the old foam");
    }
  }

  // ------------------------------------------------------------ battle
  {
    calm(); runFor(500);
    startBattle(19, 8);
    emuLastPremAct = 0xFF;
    for (int i = 0; i < 20; i++) step(100);
    CK(emuLastPremAct == premium::A_READY, "in battle your Bulbasaur stands braced in its premium battle stance");
    CK(emuLastPremFlip, "facing the foe across the arena");
    battleOpen = false; menuOpen = false; calm(); runFor(1000);
  }

  // ------------------------------------------------------------ cost of a frame
  {
    calm(); cmpOv.cancel(); runFor(500);
    const clock_t c0 = clock();
    for (int i = 0; i < 300; i++) { T += 66; emuSetCaptureTime(T); loop(); render(); calm(); }
    const double prem_ms = 1000.0 * (clock() - c0) / CLOCKS_PER_SEC / 300;
    g_emuFailPremiumAlloc = true; reload();
    CK(!prem.loaded, "(setup) premium off for the comparison");
    const clock_t c1 = clock();
    for (int i = 0; i < 300; i++) { T += 66; emuSetCaptureTime(T); loop(); render(); calm(); }
    const double pmd_ms = 1000.0 * (clock() - c1) / CLOCKS_PER_SEC / 300;
    printf("      host: a home-screen frame costs %.3f ms with premium, %.3f ms with the PMD sprite\n", prem_ms, pmd_ms);
    CK(prem_ms < pmd_ms * 1.6 + 0.5, "drawing the premium character does not meaningfully slow a frame (host)");
  }

  // ------------------------------------------------------------ fallbacks
  {
    CK(!prem.loaded && pmd.loaded, "no PSRAM for the premium pack: it is refused, the PMD sprite carries on");
    step(100);
    CK(emuLastPetAct <= PMD_SIT, "and the home screen draws the PMD clip");
    g_emuFailPremiumAlloc = false; reload();
    CK(prem.loaded, "memory back: the next reload picks the premium pack up again");

    char tmpl[] = "/tmp/premfbXXXXXX";
    const std::string tmp = mkdtemp(tmpl);
    copyFile(dir + "/p001.bin", tmp + "/p001.bin");
    emuSetSpriteDir(tmp.c_str()); reload();
    CK(!prem.loaded && pmd.loaded, "no premium file on the card: the ordinary sprite, nothing missing");
    copyFile(dir + "/q001.bin", tmp + "/q001.bin", true);
    reload();
    CK(!prem.loaded && pmd.loaded, "a damaged premium file is refused and the ordinary sprite is used");
    step(100);
    CK(emuLastPetAct <= PMD_SIT, "and the creature is still drawn");
    copyFile(dir + "/q001.bin", tmp + "/q001.bin");
    reload();
    CK(prem.loaded, "a good copy loads again");
    pet.shiny = true; reload();
    CK(!prem.loaded, "a shiny Bulbasaur keeps its shiny PMD colours (premium art is normal colours only)");
    pet.shiny = false; reload();
    remove((tmp + "/p001.bin").c_str()); remove((tmp + "/q001.bin").c_str()); rmdir(tmp.c_str());
    emuSetSpriteDir(SPRITE_DIR); reload();
    pet.dbgHatchAs(52, false); reload();     // Meowth: no premium pack (Pikachu has one since the roster expansion)
    CK(!prem.loaded && pmd.loaded && pmd.dex == 52, "a species without premium art is untouched: Meowth draws from its PMD sprite");
  }

  // ------------------------------------------------------------ every premium species present
  {
    int species = 0;
    static const int ROSTER[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 172, 25, 26, 133, 134, 135, 136, 196, 197, 470, 471, 700,
                                  10, 11, 12, 16, 17, 18, 92, 93, 94, 147, 148, 149, 58, 59, 143 };
    for (int dex : ROSTER) {
      if (!hasPack(dir, dex)) continue;
      species++;
      // a fresh creature at this level may have a medal or a move to learn: those screens
      // cover the home screen, so answer them first (and forget what the last species drew)
      pet.dbgHatchAs(dex, false); pet.ceremony = 0; pet.newMedal = 0;
      while (pet.hasLearnOffer()) pet.declineLearn();
      calm(); reload(); emuLastPremAct = 0xFF; runFor(300); calm();
      char m[200];
      snprintf(m, sizeof m, "#%d: its premium pack loads and draws", dex);
      CK(prem.loaded && prem.dex == dex && emuLastPremAct != 0xFF, m);
      const Geo g = geometry();
      printf("      #%d: floor band %d..%d, top row %d, walk %.1f px/loop, %ld px checked\n", dex, prem.floorLo, prem.floorHi, prem.topY, prem.walkPx, g.checked);
      snprintf(m, sizeof m, "#%d: every home clip stays in the panel, off the buttons and below the text", dex);
      CK(prem.floorLo <= prem.floorHi && g.outside == 0 && g.onButtons == 0 && g.onText == 0, m);
      cmpOv.cancel(); emuWalkPilot(165, true, 0);
      bool steady = false;
      for (int i = 0; i < 80 && !steady; i++) { step(50); calm(); if (emuLastPremAct == premium::A_WALK) steady = true; }
      const float x0 = emuBehX(); const uint32_t t0 = T;
      for (int i = 0; i < 16; i++) { step(50); calm(); }
      const float span = prem.floorHi > prem.floorLo ? (prem.floorHi - prem.floorLo) / 175.0f : 1.0f;
      const float perMs = (emuBehX() - x0) / (float)(T - t0), want = prem.walkPx / span / (float)prem.totalMs(premium::A_WALK);
      snprintf(m, sizeof m, "#%d: it walks at its own stride (%.4f vs %.4f): no skating", dex, perMs, want);
      CK(steady && perMs > want * 0.95f && perMs < want * 1.05f, m);
      if (!steady || perMs <= 0)
        printf("      (diagnostic) steady=%d act=%d x0=%.1f x=%.1f pmdWalk=%d/%d mode=%d overlay=%d(act %d, prio %d) greet=%d heart=%d sleeping=%d\n",
               steady, emuLastPremAct, x0, emuBehX(), pmd.has(PMD_WALKL), pmd.has(PMD_WALKR), emuBehMode(),
               cmpOv.active(T), cmpOv.cur.act, cmpOv.cur.prio, cmpGreet.pending, pet.showHeart(), pet.sleeping);
      if (!steady || perMs <= 0)
        printf("      (diagnostic) director tr=%d holding=%d faceRight=%d; walk %u ms, turn %u ms, walk-start %u ms\n",
               premDir.tr, premDir.holding(), premDir.faceRight, prem.totalMs(premium::A_WALK), prem.totalMs(premium::A_TURN),
               prem.totalMs(premium::A_WALKSTART));
      runFor(3000); calm();
      pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER;
      bool slept = false;
      for (int i = 0; i < 80 && !slept; i++) { step(50); pet.sleeping = true; if (emuLastPremAct == premium::A_SLEEP) slept = true; }
      pet.sleeping = false; pet.sleepAuto = SLEEP_NONE; runFor(2500); calm();
      pet.fullness = 40; pet.feedBerry(0);
      const int cerBefore = pet.ceremony, sleptBefore = pet.sleeping;
      // (if it was walking it first plants its feet: a heavy species' stop takes longer)
      const bool ate = sees(premium::A_EAT, 1500);
      if (!ate)
        printf("      (diagnostic) eat: ceremony=%d sleeping=%d learn=%d medal=%d evolving=%d shown act %d\n", cerBefore, sleptBefore,
               pet.hasLearnOffer(), pet.newMedal, pet.evolving(), emuLastPremAct);
      runFor(3000); calm();
      startBattle(19, 8); emuLastPremAct = 0xFF;
      for (int i = 0; i < 20; i++) step(100);
      const bool fought = emuLastPremAct == premium::A_READY && emuLastPremFlip;
      battleOpen = false; menuOpen = false; calm(); runFor(1000);
      snprintf(m, sizeof m, "#%d: sleeps, eats and stands ready in battle in its own clips", dex);
      CK(slept && ate && fought, m);
      if (!(slept && ate && fought))
        printf("      (diagnostic) slept=%d ate=%d fought=%d (battle act %d, flip %d)\n", slept, ate, fought, emuLastPremAct, emuLastPremFlip);
    }
    printf("      %d premium species present\n", species);
    bool right = true;
    for (int round = 0; round < 3; round++)
      for (int dex : ROSTER) {
        if (!hasPack(dir, dex)) continue;
        pet.dbgHatchAs(dex, false); reload(); step(60);
        if (!prem.loaded || prem.dex != dex) right = false;
      }
    CK(right, "species changes, round after round: the right premium pack is always the one loaded");
  }

  // ------------------------------------------------------------ evolution, through the real evolve action
  {
    const int line[][2] = { { 1, 2 }, { 2, 3 }, { 4, 5 }, { 5, 6 }, { 7, 8 }, { 8, 9 }, { 172, 25 }, { 25, 26 }, { 133, 134 }, { 10, 11 }, { 11, 12 }, { 16, 17 }, { 17, 18 }, { 92, 93 }, { 93, 94 }, { 147, 148 }, { 148, 149 }, { 58, 59 } };
    for (auto &pr : line)
    // Eevee branches among its eight forms, preferring one not yet in the Pokedex. The
    // test controls only the Pokedex (every other form already registered) so the real
    // rule picks each form in turn -- all eight outcomes are checked, and the game's
    // own choice logic and probabilities are untouched.
    for (int run = 0; run < (pr[0] == 133 ? EEVEE_EVO_COUNT : 1); run++) {
      if (!hasPack(dir, pr[0]) || !hasPack(dir, pr[1])) continue;
      char m[200];
      pet.dbgHatchAs(pr[0], false); pet.ceremony = 0; calm(); reload(); runFor(300); calm();
      pet.ageMinutes = (uint32_t)(DEX_TBL[pr[0]].evolveLevel + 2) * MINUTES_PER_LEVEL;
      pet.careMistakes = 0; pet.bond = 40;
      const uint16_t lvl0 = pet.level(); const uint8_t bond0 = pet.bond;
      snprintf(m, sizeof m, "(setup) #%d is ready to evolve", pr[0]);
      CK(pet.canEvolveNow(), m);
      while (pet.hasLearnOffer()) pet.declineLearn();
      pet.newMedal = 0;
      int want = pr[1];
      if (pr[0] == 133) {
        want = EEVEE_EVOS[run];
        for (uint8_t i = 0; i < EEVEE_EVO_COUNT; i++) {
          const int d = EEVEE_EVOS[i] - 1;
          if (EEVEE_EVOS[i] == want) pet.dexReg[d >> 3] &= (uint8_t)~(1 << (d & 7));
          else pet.dexReg[d >> 3] |= (uint8_t)(1 << (d & 7));
        }
      }
      startEvolution();
      step(30);
      const int to = pet.speciesId;
      if (pr[0] == 133) {
        snprintf(m, sizeof m, "Eevee outcome %d of %d: with the others already registered it becomes #%d (got #%d)", run + 1, EEVEE_EVO_COUNT, want, to);
        CK(to == want, m);
      }
      if (!hasPack(dir, to)) {                       // a branch with no premium art: the PMD sprite as before
        while (pet.evolving()) { pet.newMedal = 0; while (pet.hasLearnOffer()) pet.declineLearn(); step(40); }
        runFor(600);
        snprintf(m, sizeof m, "#%d -> #%d (no premium art): the new form draws from its PMD sprite", pr[0], to);
        CK(!prem.loaded && pmd.loaded && pmd.dex == to && pet.level() == lvl0 && pet.bond == bond0, m);
        runFor(2000); calm();
        continue;
      }
      const bool oldKept = premEvoSil.valid(), newLoaded = prem.loaded && prem.dex == to;
      std::vector<long> inks;
      while (pet.evolving()) {
        pet.newMedal = 0;                           // medal and move-learning screens are game UI, not under test
        while (pet.hasLearnOffer()) pet.declineLearn();
        step(40);
        long n = 0; const uint16_t *fb = gfx->buffer();
        for (int y = 100; y < 310; y++) for (int x = 80; x < 386; x++) if (fb[y * 466 + x] == 0x18C4) n++;
        inks.push_back(n);
      }
      // two outline sizes alternate: the old form and the new one
      long hi = 0, lo = 1L << 30;
      for (size_t i = 0; i + 14 < inks.size(); i++) if (inks[i] > 3000) { if (inks[i] > hi) hi = inks[i]; if (inks[i] < lo) lo = inks[i]; }
      snprintf(m, sizeof m, "#%d -> #%d: the flash alternates two different premium outlines (%ld and %ld px)", pr[0], to, lo, hi);
      CK(oldKept && newLoaded && hi > 3000 && hi - lo > hi / 50, m);
      bool party = false;
      for (int i = 0; i < 40 && !party; i++) {
        pet.newMedal = 0; while (pet.hasLearnOffer()) pet.declineLearn();
        step(40); if (emuLastPremAct == premium::A_VICTORY_HOME) party = true;
      }
      snprintf(m, sizeof m, "#%d -> #%d: afterwards the new form is drawn in premium art and celebrates", pr[0], to);
      CK(prem.loaded && prem.dex == to && pet.speciesId == to && party && !premEvoSil.valid(), m);
      snprintf(m, sizeof m, "#%d -> #%d: level, bond and care carry over unchanged", pr[0], to);
      CK(pet.level() == lvl0 && pet.bond == bond0 && pet.careMistakes == 0, m);
      runFor(3000); calm();
    }
  }

  printf("%s\n", bad ? "FAILED" : "all good");
  return bad ? 1 : 0;
}
