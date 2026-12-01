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
extern Arduino_Canvas *gfx;
extern Pet pet; extern PmdMon pmd;
extern premium::Pack prem;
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
    long outside = 0, onButtons = 0, checked = 0;
    for (int a = 0; a < premium::A_COUNT; a++) {
      if (!prem.has(a) || a == premium::A_READY || a == premium::A_ATTACK || a == premium::A_SPECIAL ||
          a == premium::A_HURT || a == premium::A_VICTORY || a == premium::A_DEFEAT) continue;   // battle-only clips
      const premium::ActInfo &ai = prem.acts[a];
      for (int f = 0; f < ai.frames; f++) {
        const uint8_t *img = prem.image(a, f);
        for (int cx : { 168, 298 }) for (int flip = 0; flip < 2; flip++) {
          const int x0 = flip ? cx - (ai.w - 1 - ai.ax) : cx - ai.ax, y0 = 304 - ai.ay;
          for (int y = 0; y < ai.h; y++) for (int x = 0; x < ai.w; x++) {
            if (!img[y * ai.w + x] || prem.alpha[img[y * ai.w + x]] < 60) continue;
            const int sx = flip ? x0 + (ai.w - 1 - x) : x0 + x, sy = y0 + y;
            checked++;
            const int dx = sx - 233, dy = sy - 233;
            if (dx * dx + dy * dy > 231 * 231) outside++;
            if (sy >= 212 && sy <= 268 && (sx < 74 || sx > 392)) onButtons++;
          }
        }
      }
    }
    printf("      %ld visible pixels checked across every home clip, both floor ends, both facings\n", checked);
    CK(outside == 0, "no visible pixel of any home clip ever leaves the round panel");
    CK(onButtons == 0, "and none ever covers the BATTLE or MENU button");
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
    const float want = premium::WALK_PX_PER_LOOP / premium::FLOOR_PX_PER_BEH / (float)prem.totalMs(premium::A_WALK);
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
    pet.dbgHatchAs(4, false); reload();
    CK(!prem.loaded && pmd.loaded && pmd.dex == 4, "other species are untouched: Charmander draws from its PMD sprite");
  }

  printf("%s\n", bad ? "FAILED" : "all good");
  return bad ? 1 : 0;
}
