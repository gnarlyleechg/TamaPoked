// Living Companion V1 through the REAL sketch: the real render(), loop(),
// onTap(), the real Bulbasaur sprite pack, a hand-driven clock.
//
// companion_test pins the rules; this proves they are wired to the screen --
// that a greeting actually plays after a long absence and not after a menu
// visit, that a caress answers, that a need shows, that returning from a
// battle reacts, that nothing is ever drawn outside the round panel, and that
// the sound it asks for is the sound it should.
//
// It needs the local sprite fixture (tools/sdcard/mons, not tracked). Without
// Bulbasaur's pack it reports SKIP rather than pretending to have run.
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
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
void emuSetCaptureTime(uint32_t); void emuSetSpriteDir(const char *);
uint8_t emuBehMode(); uint8_t emuBehAct(); uint8_t emuBehFx(); float emuBehX(); void emuSetBehX(float);
extern int emuLastPetPx, emuLastPetPy; extern uint8_t emuLastPetAct;
bool pmdActBox(PmdMon &, uint8_t, uint8_t, int &, int &);
extern uint8_t g_emuSfxLog[64]; extern uint32_t g_emuSfxCount;
extern Arduino_Canvas *gfx;
extern Pet pet; extern PmdMon pmd;
extern bool screenOff; extern bool swallowGesture;
extern bool g_emuFailPremiumAlloc;   // this suite checks the PMD path; premium_flow_test covers the premium one
extern companion::Overlay cmpOv; extern companion::Greeter cmpGreet; extern companion::Director cmpDir;
extern uint32_t lastInteract, bathUntil, feedMenuUntil;
extern bool menuOpen, battleOpen, gameOpen, sackOpen;
extern uint8_t choiceKind;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

static uint32_t T = 3000000;
static int bulbaWalkPct = 0;
static void step(uint32_t ms) { T += ms; emuSetCaptureTime(T); loop(); render(); }
static void runFor(uint32_t ms, uint32_t dt = 100) { for (uint32_t e = 0; e < ms; e += dt) step(dt); }
static uint32_t sfxMark() { return g_emuSfxCount; }
static bool sfxSince(uint32_t mark, uint8_t id) {
  for (uint32_t i = mark; i < g_emuSfxCount; i++) if (g_emuSfxLog[i % 64] == id) return true;
  return false;
}
static uint32_t sfxCountSince(uint32_t mark) { return g_emuSfxCount - mark; }
static void calm() {                       // full, rested, clean, content, awake, on the main screen
  pet.fullness = pet.joy = pet.energy = pet.hygiene = 100; pet.poops = 0;
  pet.sleeping = false; pet.sleepAuto = SLEEP_NONE;
  pet.dbgClearBondCooldown();
  menuOpen = battleOpen = gameOpen = sackOpen = false; bathUntil = 0; feedMenuUntil = 0; choiceKind = 0;
}
// A touch on the creature: a clean tap through the real handler.
static void tapPet() { lastInteract = T; onTap(233, 200); }
// Come back after an absence: a long idle, then the first touch.
static void absence(uint32_t ms) { lastInteract = T; step(ms); lastInteract = T; step(50); }

int main() {
  g_emuFailPremiumAlloc = true;
  emuSetSpriteDir(SPRITE_DIR);
  emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(1);
  pet.dbgHatchAs(1, false);
  pet.ageMinutes = 7UL * MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.dbgSetSeen(13UL * 3600);
  calm();
  step(100);
  if (!pmd.loaded || pmd.dex != 1) {
    printf("SKIP  no Bulbasaur sprite pack in the local fixture -- companion_flow_test did not run\n");
    printf("all good\n");
    return 0;
  }
  CK(pmd.has(PMD_POSE) && pmd.has(PMD_NOD) && pmd.has(PMD_BREATH) && pmd.has(PMD_SLEEP) && pmd.has(PMD_EAT),
     "Bulbasaur's pack has the clips the companion uses");

  // ------------------------------------------------------------ idle behaviour
  {
    calm();
    int frames = 0, rest = 0, gestures = 0, repeats = 0, walks = 0, hurt = 0, pops = 0, outside = 0;
    uint8_t prevGesture = 0xFF; int prevMode = -1;
    float minX = 999, maxX = -999;
    for (int i = 0; i < 3000; i++) {            // five minutes of play at 100 ms
      step(100); calm();                         // keep it content: this is the idle path
      frames++;
      const uint8_t m = emuBehMode(), a = emuBehAct();
      if (m == 0) rest++;
      if (m == 1) walks++;
      if (m == 2 && prevMode != 2) { gestures++; if (a == prevGesture) repeats++; prevGesture = a; }
      if (m != 2 && prevMode == 2) { /* a rest or walk intervenes */ }
      if (m == 1 || m == 0) { if (prevMode == 2) prevGesture = 0xFF; }
      if (emuLastPetAct == PMD_HURT) hurt++;
      prevMode = m;
      if (emuBehX() < minX) minX = emuBehX();
      if (emuBehX() > maxX) maxX = emuBehX();
      int bw, bh;
      if (pmdActBox(pmd, emuLastPetAct, 5, bw, bh) && !companion::fitsCircle(emuLastPetPx, emuLastPetPy, bw, bh)) outside++;
    }
    (void)pops; bulbaWalkPct = walks * 100 / frames;
    printf("      5 min: rest %d%% walk %d%% gestures %d, x range %.0f..%.0f\n", rest * 100 / frames, walks * 100 / frames, gestures, minX, maxX);
    CK(rest * 100 / frames >= 40, "a gentle Bulbasaur spends most of its time simply resting");
    CK(gestures >= 3, "but it does do things now and then");
    CK(repeats == 0, "and never repeats the same gesture back to back");
    CK(hurt == 0, "the HURT pose never appears while it is content");
    CK(minX >= 150 && maxX <= 325, "it stays on its floor range");
    CK(outside == 0, "every frame it drew fit inside the round 466 px panel");
  }

  // ------------------------------------------------------------ circular clipping
  {
    bool all = true, unmoved = true; int checked = 0;
    const uint8_t acts[] = { PMD_IDLE, PMD_WALKL, PMD_WALKR, PMD_SLEEP, PMD_EAT, PMD_POSE, PMD_NOD, PMD_BREATH };
    for (uint8_t a : acts) {
      int bw, bh;
      if (!pmdActBox(pmd, a, 5, bw, bh)) continue;
      for (int x = 150; x <= 325; x += 5)
        for (int off = -3; off <= 3; off++)
          for (int offY = -2; offY <= 2; offY += 2) {
            const int cx = x + off, gy = 304 + offY;
            checked++;
            if (!companion::fitsCircle(companion::clampCenterX(cx, gy, bw, bh), gy, bw, bh)) all = false;
            if (companion::clampCenterX(cx, gy, bw, bh) != cx) unmoved = false;
          }
    }
    printf("      %d positions checked across 8 clips\n", checked);
    CK(checked > 1000, "(checked every clip across the walk range, sway and bob)");
    CK(all, "no clip, at any walk position or reaction offset, leaves the round panel");
    CK(unmoved, "and Bulbasaur never even needs to be nudged back inside");
    // the real renderer at the two extremes of its range
    bool extremes = true;
    for (float x : { 150.0f, 325.0f }) {
      emuSetBehX(x); calm(); step(100);
      int bw, bh;
      if (!pmdActBox(pmd, emuLastPetAct, 5, bw, bh) || !companion::fitsCircle(emuLastPetPx, emuLastPetPy, bw, bh)) extremes = false;
    }
    CK(extremes, "rendered at both ends of the floor the drawn box fits too");
    // and the safety net itself, in the real renderer: park it far off the floor
    bool netOk = true;
    for (float x : { 30.0f, 440.0f }) {
      emuSetBehX(x); calm(); step(100);
      int bw, bh;
      const bool fits = pmdActBox(pmd, emuLastPetAct, 5, bw, bh) && companion::fitsCircle(emuLastPetPx, emuLastPetPy, bw, bh);
      if (!fits || emuLastPetPx == (int)x) netOk = false;
    }
    CK(netOk, "a creature somehow placed off the floor is pulled back inside the round panel when drawn");
    emuSetBehX(233);
  }

  // ------------------------------------------------------------ welcome home
  {
    calm(); step(100);
    // an ordinary screen wake and menu navigation never greet
    cmpOv.cancel(); cmpGreet = companion::Greeter();
    lastInteract = T; step(10 * 60 * 1000UL); calm(); lastInteract = T; step(50);
    CK(!cmpGreet.pending && !cmpOv.active(T), "a screen wake after ten minutes is not a homecoming");
    for (int i = 0; i < 12; i++) { lastInteract = T; menuOpen = true; step(300); menuOpen = false; step(300); }
    CK(!cmpGreet.pending && !cmpOv.active(T), "opening and closing menus never greets");

    // a meaningful absence does
    calm(); cmpGreet = companion::Greeter(); cmpOv.cancel();
    uint32_t mark = sfxMark();
    lastInteract = T; step(31 * 60 * 1000UL); calm();
    CK(!cmpOv.active(T), "(nothing happens while nobody is there)");
    lastInteract = T; step(50);
    CK(cmpGreet.pending || cmpOv.active(T), "the first touch after 31 minutes starts a welcome home");
    calm(); step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_GREET, "the greeting plays");
    CK(cmpOv.cur.act == PMD_POSE || cmpOv.cur.act == PMD_NOD, "it is a brief POSE or NOD");
    CK(emuLastPetAct == cmpOv.cur.act, "and that is what is on screen");
    CK(cmpOv.cur.dur <= 2000, "it is brief");
    CK(sfxSince(mark, SFX_HEART), "with an existing, warm sound (the heart chime)");
    CK(!sfxSince(mark, SFX_SAD) && !sfxSince(mark, SFX_DENY), "and no sad or denying sound");
    runFor(3000); calm();
    CK(!cmpOv.active(T), "it ends by itself");
    uint32_t after = sfxMark();
    runFor(60000); calm();
    CK(sfxCountSince(after) == 0 || !sfxSince(after, SFX_HEART), "and does not repeat");

    // sleep is never interrupted
    pet.sleeping = true; cmpGreet = companion::Greeter(); cmpOv.cancel(); mark = sfxMark();
    lastInteract = T; step(40 * 60 * 1000UL); pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER;
    lastInteract = T; step(50); step(100);
    CK(!cmpOv.active(T) && !cmpGreet.pending, "a player-sleeping creature is not greeted");
    pet.sleeping = false; pet.sleepAuto = SLEEP_NONE; calm(); runFor(5000);
    CK(!cmpOv.active(T) && !sfxSince(mark, SFX_HEART), "and it does not greet late, either, once it wakes");

    // care in progress: a bath holds it back; it plays after, or expires
    calm(); cmpGreet = companion::Greeter(); cmpOv.cancel();
    lastInteract = T; step(35 * 60 * 1000UL); calm(); lastInteract = T;
    bathUntil = T + 4000;
    step(100);
    CK(!cmpOv.active(T), "no greeting over a bath in progress");
    bathUntil = 0; step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_GREET, "it plays at the first clear moment afterwards");

    // a greeting is cancelled by a direct touch on a care button
    calm(); cmpGreet = companion::Greeter(); cmpOv.cancel();
    lastInteract = T; step(35 * 60 * 1000UL); calm(); lastInteract = T; step(50); step(50);
    CK(cmpOv.active(T), "(setup) a greeting is playing");
    lastInteract = T; onTap(233, 200);    // the creature itself
    CK(cmpOv.cur.kind == companion::RX_PET, "touching the creature replaces the greeting with a response to the touch");
  }

  // ------------------------------------------------------------ wake-touch: swallowed gesture path
  // The sketch uses swallowGesture to skip onTap() on a wake-only touch, calling
  // notifyScreenOn() instead. We test the notifyScreenOn() contract directly and
  // verify the auto-sleep greeting path through the full sketch loop.
  {
    // Case 1: notifyScreenOn on an awake creature starts no reaction and awards no bond.
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter();
    const uint8_t bWake0 = pet.bond;
    uint32_t wMark = sfxMark();
    pet.notifyScreenOn(); step(100);
    CK(!cmpOv.active(T), "notifyScreenOn on an awake creature starts no companion reaction");
    CK(!sfxSince(wMark, SFX_PURR), "and no purr");
    CK(pet.bond == bWake0, "and no bond is awarded on a screen-only wake");

    // Case 2: notifyScreenOn does not wake a player-sleeping creature.
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter();
    pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER;
    pet.notifyScreenOn(); step(100);
    CK(pet.sleeping, "notifyScreenOn does not wake a player-sleeping creature");
    CK(!cmpOv.active(T) && !cmpGreet.pending, "and starts no greeting for player-sleep");
    pet.sleeping = false; pet.sleepAuto = SLEEP_NONE; calm();

    // Case 3: auto-sleeping creature -- a screen-only wake leaves it asleep, and the
    // welcome home is dropped rather than played late once a real care touch wakes it.
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter();
    pet.sleeping = true; pet.sleepAuto = SLEEP_AUTO;
    lastInteract = T; step(31 * 60 * 1000UL);
    pet.sleeping = true; pet.sleepAuto = SLEEP_AUTO;
    lastInteract = T; step(50);
    CK(pet.sleeping, "auto-sleeping creature stays asleep during a screen-only wake event");
    CK(!cmpOv.active(T) && !cmpGreet.pending, "and its welcome home is dropped while it sleeps, not played late");
    tapPet(); step(100);
    bool greetLate = false;
    for (int i = 0; i < 60; i++) { step(100); if (cmpOv.active(T) && cmpOv.cur.kind == companion::RX_GREET) greetLate = true; }
    CK(!greetLate, "a care touch that wakes it later does not replay the dropped greeting");
    runFor(3000); calm();
  }

  // ------------------------------------------------------------ petting
  {
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter(); runFor(3000); calm();
    const uint8_t joy0 = pet.joy = 60; const uint8_t bond0 = pet.bond;
    uint32_t mark = sfxMark();
    tapPet(); step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_PET, "a pat starts an affectionate reaction");
    CK(pet.showHeart(), "with the existing heart");
    CK(sfxSince(mark, SFX_PURR), "and the existing purr");
    CK(pet.joy > joy0 && pet.bond >= bond0, "the pat still does what it always did to joy and bond");
    const uint8_t first = cmpOv.cur.act; const uint32_t t0 = cmpOv.cur.t0;
    const uint32_t purrs = sfxCountSince(mark);
    for (int i = 0; i < 6; i++) { tapPet(); step(60); }
    CK(cmpOv.cur.t0 == t0 && cmpOv.cur.act == first, "rapid tapping does not restart or flicker the reaction");
    CK(sfxCountSince(mark) - purrs <= 1, "and does not machine-gun the purr");
    int maxSway = 0; bool onGround = true;
    for (uint32_t k = 0; k < 1500; k += 20) { step(20); int s = abs(emuLastPetPx - (int)emuBehX()); if (s > maxSway) maxSway = s; if (emuLastPetPy > 306 || emuLastPetPy < 301) onGround = false; }
    CK(maxSway <= 3 && onGround, "the lean stays within 3 px and 2 px of hop -- satisfying but not excessive");

    // petting bond cooldown: rapid-tap through the real sketch path
    {
      calm(); cmpOv.cancel(); cmpGreet = companion::Greeter();
      const uint8_t bd0 = pet.bond;
      for (int i = 0; i < 8; i++) { tapPet(); step(50); }
      const uint8_t bdAfterRapid = pet.bond;
      CK(bdAfterRapid <= bd0 + 1, "eight rapid taps through the sketch award at most one bond (60-second petting cooldown)");
      runFor(61000); calm();
      const uint8_t bdBeforeLate = pet.bond;
      tapPet(); step(50);
      CK(pet.bond > bdBeforeLate, "after the 60-second cooldown a tap awards bond again");
      calm();
    }

    runFor(2500); calm();
    CK(!cmpOv.active(T), "it settles by itself within a couple of seconds");
    tapPet(); step(100);
    CK(cmpOv.active(T) && cmpOv.cur.act != first, "the next pat answers differently, so it never looks canned");

    // a sleeping creature is not poked awake by the new code
    calm(); cmpOv.cancel(); pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER; step(100);
    uint32_t m2 = sfxMark(); tapPet(); step(100);
    CK(!cmpOv.active(T) && !sfxSince(m2, SFX_PURR), "patting a sleeping creature starts no reaction and no purr");
    pet.sleeping = false; pet.sleepAuto = SLEEP_NONE; calm();
  }

  // ------------------------------------------------------------ needs
  {
    // hungry: a calm cue, never the old HURT flinch
    calm(); cmpOv.cancel(); pet.fullness = 20; pet.mood();
    int hurt = 0, berryFrames = 0, maxBerry = 0;
    const uint16_t berry = (uint16_t)((((194) >> 3) << 11) | (((56) >> 2) << 5) | ((51) >> 3));
    for (int i = 0; i < 1800; i++) {            // three minutes
      step(100); pet.fullness = 20; pet.joy = 100; pet.energy = 100; pet.hygiene = 100;
      if (emuLastPetAct == PMD_HURT) hurt++;
      const uint16_t *fb = gfx->buffer(); int n = 0;
      const int cx = emuLastPetPx;
      int bw0 = 0, bh0 = 0; pmdActBox(pmd, PMD_IDLE, 5, bw0, bh0); const int top = emuLastPetPy - bh0;
      for (int y = top - 62; y < top + 4; y++) for (int x = cx + 22; x < cx + 58 && x < 466; x++) if (y >= 0 && fb[y * 466 + x] == berry) n++;
      if (n > 6) berryFrames++;
      if (n > maxBerry) maxBerry = n;
    }
    printf("      hungry: berry cue visible in %d of 1800 frames (peak %d px)\n", berryFrames, maxBerry);
    CK(pet.mood() == MOOD_SAD, "(setup) 20 fullness is the 'sad' range");
    CK(hurt == 0, "hungry never plays the old HURT pose");
    CK(berryFrames > 100 && berryFrames < 1000, "a small berry appears now and then -- noticeable but not constant");

    // sleepy: slow, dozes, z's
    calm(); cmpOv.cancel(); cmpDir = companion::Director();
    int dozes = 0, hurt2 = 0, walks = 0, prevMode = -1;
    for (int i = 0; i < 3600; i++) {
      step(100); pet.energy = 20; pet.fullness = 100; pet.joy = 100; pet.hygiene = 100;
      if (emuBehMode() == 2 && emuBehAct() == PMD_SLEEP && prevMode != 2) dozes++;
      if (emuBehMode() == 1) walks++;
      if (emuLastPetAct == PMD_HURT) hurt2++;
      prevMode = emuBehMode();
    }
    printf("      sleepy: %d dozes, %d walking frames in 6 minutes\n", dozes, walks);
    CK(dozes >= 2, "sleepy: it nods off for a moment now and then");
    CK(walks == 0, "sleepy: it does not wander");
    CK(hurt2 == 0, "sleepy never plays the HURT pose");

    // dirty: a shake
    calm(); cmpOv.cancel(); cmpDir = companion::Director();
    int shakes = 0, hurt3 = 0; prevMode = -1; int fx0 = 0;
    for (int i = 0; i < 3600; i++) {
      step(100); pet.hygiene = 20; pet.fullness = 100; pet.joy = 100; pet.energy = 100;
      if (emuBehMode() == 2 && emuBehFx() == companion::FX_SHAKE && fx0 == 0) { shakes++; fx0 = 1; }
      if (emuBehMode() != 2) fx0 = 0;
      if (emuLastPetAct == PMD_HURT) hurt3++;
    }
    printf("      dirty: %d shakes in 6 minutes\n", shakes);
    CK(shakes >= 2, "dirty: it shakes itself off now and then");
    CK(hurt3 == 0, "dirty never plays the HURT pose");

    // the three needs are visibly different from each other
    CK(companion::needOf({20, 100, 100, 100, false, false}) != companion::needOf({100, 20, 100, 100, false, false}) &&
       companion::needOf({100, 20, 100, 100, false, false}) != companion::needOf({100, 100, 20, 100, false, false}),
       "hungry, sleepy and dirty are three different body languages");

    // cues change no stats; sleeping shows none
    calm(); pet.fullness = 20; const uint8_t f0 = pet.fullness, e0 = pet.energy, h0 = pet.hygiene, j0 = pet.joy;
    render(); render();
    CK(pet.fullness == f0 && pet.energy == e0 && pet.hygiene == h0 && pet.joy == j0, "showing a need never changes a statistic");
    calm(); pet.fullness = 5; pet.sleeping = true; pet.sleepAuto = SLEEP_PLAYER; step(100);
    CK(!cmpOv.active(T) && companion::needOf({5, 100, 100, 100, true, false}) == companion::NEED_NONE, "a sleeping creature shows no need");
    pet.sleeping = false; pet.sleepAuto = SLEEP_NONE; calm();
  }

  // ------------------------------------------------------------ returning from an activity
  {
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter(); runFor(2000); calm();
    // a won battle
    uint32_t mark = sfxMark();
    battleOpen = true; lastInteract = T; step(200);
    pet.noteActivity(true);
    battleOpen = false; step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_CELEBRATE, "returning from a battle it won: a celebration");
    CK(sfxSince(mark, SFX_HEART), "with a happy sound");
    runFor(3500); calm();
    // a lost battle: calm and encouraging
    mark = sfxMark();
    battleOpen = true; step(200);
    pet.noteActivity(false);
    battleOpen = false; step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_ENCOURAGE, "returning from a battle it lost: calm encouragement");
    CK(!sfxSince(mark, SFX_SAD) && !sfxSince(mark, SFX_DENY) && !sfxSince(mark, SFX_FAINT), "and never a sad, denying or fainting sound");
    CK(cmpOv.cur.swayPx <= 1 && cmpOv.cur.bobPx == 0, "with almost no movement");
    runFor(3500); calm();
    // a mini-game and training, through the real pet functions
    gameOpen = true; step(200);
    pet.playResult(12);
    gameOpen = false; step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_CELEBRATE, "a good mini-game: a celebration");
    runFor(3500); calm();
    sackOpen = true; step(200);
    pet.trainStrength(4);
    sackOpen = false; step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_ENCOURAGE, "a weak training session: calm encouragement");
    runFor(3500); calm();
    // opening an activity and leaving without playing: nothing to react to
    battleOpen = true; step(200); battleOpen = false; step(100);
    CK(!cmpOv.active(T), "leaving without finishing anything does not react");
    // no dialogue anywhere: the reaction is an animation and a sound only
    CK(!menuOpen && choiceKind == 0, "and no dialog or box opened");
    // priorities in the real sketch
    pet.noteActivity(true); battleOpen = true; step(100); battleOpen = false; step(100);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_CELEBRATE, "(setup) celebrating");
    cmpGreet.offer(T); step(100);
    CK(cmpOv.cur.kind == companion::RX_CELEBRATE, "a greeting never interrupts the celebration");
    tapPet(); step(100);
    CK(cmpOv.cur.kind == companion::RX_PET, "a pat does");
    runFor(3000); calm();
  }

  // ------------------------------------------------------------ direct interactions outrank spontaneous behaviour
  {
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter();
    int guard = 0;
    while (emuBehMode() != 2 && guard++ < 4000) { step(100); calm(); }
    CK(emuBehMode() == 2, "(setup) caught it in the middle of a spontaneous gesture");
    lastInteract = T; onTap(233, 200);
    CK(emuBehMode() != 2, "a touch ends the spontaneous gesture immediately");
    CK(cmpOv.cur.kind == companion::RX_PET && cmpOv.cur.prio == companion::P_CARESS, "and the response to the touch takes over");
    // a care button outranks a spontaneous gesture and a pending greeting too
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter(); guard = 0;
    while (emuBehMode() != 2 && guard++ < 4000) { step(100); calm(); }
    CK(emuBehMode() == 2, "(setup) caught another spontaneous gesture");
    cmpGreet.offer(T);
    lastInteract = T; onTap(134, 393);         // the FOOD button
    CK(emuBehMode() != 2, "pressing a care button ends the spontaneous gesture at once");
    CK(!cmpGreet.pending, "and cancels a greeting that was waiting");
    CK(feedMenuUntil > T, "and the button still does its job");
    feedMenuUntil = 0;
    calm(); cmpOv.cancel(); cmpGreet = companion::Greeter();
    lastInteract = T; step(35 * 60 * 1000UL); calm(); lastInteract = T; step(50); step(50);
    CK(cmpOv.active(T) && cmpOv.cur.kind == companion::RX_GREET, "(setup) a greeting is playing");
    lastInteract = T; onTap(134, 393);
    CK(!cmpOv.active(T), "a care button also cancels a greeting already on screen");
    feedMenuUntil = 0; calm();
    runFor(3000); calm();
  }

  // ------------------------------------------------------------ other species keep working
  {
    pet.dbgHatchAs(4, false); pet.ceremony = 0; pet.sleeping = false; calm(); step(200);
    CK(pmd.loaded && pmd.dex == 4, "(setup) Charmander loads");
    int rest = 0, walks = 0, gestures = 0, hurt = 0, outside = 0, prev = -1;
    for (int i = 0; i < 3000; i++) {
      step(100); calm();
      if (emuBehMode() == 0) rest++; else if (emuBehMode() == 1) walks++;
      if (emuBehMode() == 2 && prev != 2) gestures++;
      prev = emuBehMode();
      if (emuLastPetAct == PMD_HURT) hurt++;
      int bw, bh;
      if (pmdActBox(pmd, emuLastPetAct, 5, bw, bh) && !companion::fitsCircle(emuLastPetPx, emuLastPetPy, bw, bh)) outside++;
    }
    printf("      Charmander 5 min: rest %d%% walk %d%% gestures %d\n", rest / 30, walks / 30, gestures);
    CK(walks * 100 / 3000 >= 5 && walks * 100 / 3000 > bulbaWalkPct * 2, "a species without a personality keeps the livelier default behaviour (it walks much more than the gentle Bulbasaur)");
    CK(hurt == 0 && outside == 0, "and still never flinches or leaves the panel");
    tapPet(); step(100);
    CK(cmpOv.active(T), "it answers a pat too (fallback clips)");
  }

  printf("%s\n", bad ? "FAILED" : "ALL PASS");
  return bad ? 1 : 0;
}
