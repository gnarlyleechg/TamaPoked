// Living Companion V1 -- the rules, pinned without a screen.
//
// companion.h is pure decisions, so everything here runs against the real
// header with a hand-driven clock and hand-fed random numbers. The pet half of
// the feature (care, recovery from neglect, the save format) runs against the
// real Pet. Drawing, touch and sound are exercised by companion_flow_test.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "save.h"
#include "companion.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed = 61; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false; bool wasPressed = false;
static uint32_t g_ms = 0;
uint32_t millis() { return g_ms; } void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; } String FakeSerial::readStringUntil(char) { return String(""); }
void sfxPlay(uint8_t) {}
static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }

using namespace companion;

static uint32_t rngState = 12345;
static uint32_t rnd() { rngState = rngState * 1664525u + 1013904223u; return rngState >> 3; }

// Bulbasaur's real clip lengths (ms) from its pack.
static void bulbaClips(uint16_t &mask, uint32_t *ms) {
  mask = 0;
  const uint32_t L[PMD_NACTS] = { 1213, 558, 558, 1517, 654, 257, 839, 584, 746, 467, 1446, 561 };
  for (int i = 0; i < PMD_NACTS; i++) { mask |= (uint16_t)(1u << i); ms[i] = L[i]; }
}

struct Stats { int rest = 0, walk = 0, gesture = 0, repeats = 0, gapBreaks = 0, badAct = 0, badWalk = 0, hurt = 0;
               int byAct[PMD_NACTS] = { 0 }; int shakes = 0; };

// Walk the director through n beats on a simulated clock.
static Stats run(const Profile &pr, Need need, uint16_t mask, const uint32_t *ms, int n, uint32_t seed) {
  rngState = seed;
  Director d; Stats s; uint32_t now = 100000; int x = 233; int prevKind = -1, prevAct = -1;
  uint32_t lastGestureEnd = 0; bool haveGesture = false;
  const Profile p = adjustFor(pr, need);
  for (int i = 0; i < n; i++) {
    Beat b = nextBeat(d, p, need, mask, ms, x, now, rnd(), rnd(), rnd());
    if (b.act == PMD_HURT) s.hurt++;
    if (b.kind == BEAT_REST) s.rest++;
    else if (b.kind == BEAT_WALK) {
      s.walk++;
      if (b.targetX < WALK_MIN_X || b.targetX > WALK_MAX_X || abs(b.targetX - x) < 24 ||
          (p.maxLegPx && abs(b.targetX - x) > p.maxLegPx)) s.badWalk++;
      if (!has(mask, b.act)) s.badAct++;
      x = b.targetX;
    } else {
      s.gesture++;
      if (b.act < PMD_NACTS) s.byAct[b.act]++;
      if (b.fx == FX_SHAKE) s.shakes++;
      if (b.fx == FX_NONE && !has(mask, b.act)) s.badAct++;
      if (b.fx == FX_NONE && (b.act == PMD_HOP || b.act == PMD_SIT || b.act == PMD_ATTACK || b.act == PMD_HURT)) s.badAct++;
      if (prevKind == BEAT_GESTURE && prevAct == b.act && b.fx == FX_NONE) s.repeats++;
      if (haveGesture && now < lastGestureEnd) s.gapBreaks++;
    }
    prevKind = b.kind; prevAct = (b.fx == FX_NONE) ? b.act : 200;
    uint32_t dur = b.kind == BEAT_WALK ? 4000 : b.durationMs;
    if (b.kind == BEAT_GESTURE) { lastGestureEnd = now + dur + (b.fx == FX_SHAKE ? 2500 : p.gestureGapMs); haveGesture = true; }
    now += dur;
  }
  return s;
}

int main() {
  uint16_t full; uint32_t ms[PMD_NACTS];
  bulbaClips(full, ms);

  // ---------------------------------------------------------------- personality
  ck(profileFor(1).archetype == ARCH_GENTLE, "Bulbasaur has the gentle profile");
  ck(profileFor(4).archetype == ARCH_ENERGETIC && profileFor(25).archetype == ARCH_ENERGETIC && profileFor(2).archetype == ARCH_GENTLE &&
     profileFor(7).archetype == ARCH_PLAYFUL && profileFor(133).archetype == ARCH_CURIOUS && profileFor(6).archetype == ARCH_CONFIDENT &&
     profileFor(143).archetype == ARCH_SLEEPY, "premium species have personalities that suit them");
  ck(profileFor(52).archetype == ARCH_DEFAULT && profileFor(150).archetype == ARCH_DEFAULT,
     "species without one keep the original default feel");
  ck(PROFILE_DEFAULT.walkPct == 35 && PROFILE_DEFAULT.gesturePct == 25 && PROFILE_DEFAULT.restMinMs == 2000 &&
     PROFILE_DEFAULT.restMaxMs == 5000, "the default profile is the pre-V1 behaviour");
  {
    const Profile *all[] = { &PROFILE_DEFAULT, &PROFILE_GENTLE, &PROFILE_ENERGETIC, &PROFILE_PLAYFUL, &PROFILE_CURIOUS, &PROFILE_CONFIDENT, &PROFILE_SLEEPY };
    bool sane = true, calm = true, distinct = true;
    for (const Profile *p : all) {
      if (p->restMinMs >= p->restMaxMs || p->walkPct + p->gesturePct > 100 || p->maxLegPx > WALK_MAX_X - WALK_MIN_X + 1) sane = false;
      if (p != &PROFILE_DEFAULT && (p->gestureGapMs < 1500 || p->restMinMs < 1500)) calm = false;
    }
    for (int i = 0; i < 7; i++) for (int j = i + 1; j < 7; j++) if (all[i]->archetype == all[j]->archetype) distinct = false;
    ck(sane, "every personality is a well-formed profile");
    ck(calm, "every personality keeps a quiet gap after a gesture and real rests (lively, never frantic)");
    ck(distinct, "each personality is its own archetype");
    // they feel different: energetic walks most, sleepy least, sleepy rests longest
    uint16_t m; uint32_t L[PMD_NACTS]; bulbaClips(m, L);
    Stats e = run(PROFILE_ENERGETIC, NEED_NONE, m, L, 4000, 31), sl = run(PROFILE_SLEEPY, NEED_NONE, m, L, 4000, 31),
          ge = run(PROFILE_GENTLE, NEED_NONE, m, L, 4000, 31), cu = run(PROFILE_CURIOUS, NEED_NONE, m, L, 4000, 31);
    printf("      energetic walk %d, gentle %d, curious %d, sleepy %d\n", e.walk, ge.walk, cu.walk, sl.walk);
    ck(e.walk > cu.walk && cu.walk > ge.walk && ge.walk > sl.walk, "energetic strolls most, then curious, gentle, and sleepy least");
    ck(e.repeats == 0 && sl.repeats == 0 && cu.repeats == 0 && e.badAct == 0 && sl.badAct == 0 && e.badWalk == 0,
       "every personality obeys the same rules: no back-to-back repeats, only clips it has, walks within the floor");
  }

  // ---------------------------------------------------------------- director
  const int N = 6000;
  Stats g = run(PROFILE_GENTLE, NEED_NONE, full, ms, N, 777);
  Stats d = run(PROFILE_DEFAULT, NEED_NONE, full, ms, N, 777);
  printf("      gentle : rest %d walk %d gesture %d | breath %d nod %d pose %d\n", g.rest, g.walk, g.gesture,
         g.byAct[PMD_BREATH], g.byAct[PMD_NOD], g.byAct[PMD_POSE]);
  printf("      default: rest %d walk %d gesture %d\n", d.rest, d.walk, d.gesture);
  ck(g.rest * 100 >= N * 45, "gentle spends at least 45% of its beats resting (natural inactivity)");
  ck(g.walk * 100 <= N * 20 && g.walk > 0, "gentle walks rarely but does walk");
  ck(g.gesture > 0 && g.byAct[PMD_BREATH] > g.byAct[PMD_NOD] && g.byAct[PMD_NOD] > g.byAct[PMD_POSE] && g.byAct[PMD_POSE] > 0,
     "gentle breathes most, nods sometimes, poses rarely -- all three occur");
  ck(d.walk > g.walk * 2, "the default profile walks far more than the gentle one (personalities differ)");
  ck(g.repeats == 0 && d.repeats == 0, "no gesture is ever repeated back to back");
  ck(g.gapBreaks == 0, "the gentle gap between gestures is respected");
  ck(g.badWalk == 0 && d.badWalk == 0, "every walk stays on the floor range, goes >= 24 px and obeys the leg limit");
  ck(g.badAct == 0 && d.badAct == 0, "never picks a clip the species lacks, nor HOP, SIT, ATTACK or HURT");

  // gestures are separated by real rests for the gentle profile
  {
    Director dd; uint32_t now = 0; int gestures = 0, minGap = 1 << 30; uint32_t lastEnd = 0; bool have = false;
    rngState = 99;
    for (int i = 0; i < 3000; i++) {
      Beat b = nextBeat(dd, PROFILE_GENTLE, NEED_NONE, full, ms, 233, now, rnd(), rnd(), rnd());
      uint32_t dur = b.kind == BEAT_WALK ? 4000 : b.durationMs;
      if (b.kind == BEAT_GESTURE) { if (have && (int)(now - lastEnd) < minGap) minGap = (int)(now - lastEnd); lastEnd = now + dur; have = true; gestures++; }
      now += dur;
    }
    ck(gestures > 20 && minGap >= 3500, "at least 3.5 s of quiet between any two gentle gestures");
  }

  // ---------------------------------------------------------------- fallbacks
  {
    uint16_t idleOnly = 1u << PMD_IDLE;
    Stats s = run(PROFILE_GENTLE, NEED_NONE, idleOnly, ms, 500, 5);
    ck(s.walk == 0 && s.gesture == 0 && s.rest == 500, "a species with only IDLE just rests -- no crash, no invented clip");
    uint16_t walkOnly = (1u << PMD_IDLE) | (1u << PMD_WALKL) | (1u << PMD_WALKR);
    s = run(PROFILE_DEFAULT, NEED_NONE, walkOnly, ms, 500, 5);
    ck(s.gesture == 0 && s.walk > 0 && s.badAct == 0, "IDLE + walks: walks and rests, never a gesture");
    uint16_t oneGesture = (1u << PMD_IDLE) | (1u << PMD_BREATH);
    s = run(PROFILE_GENTLE, NEED_NONE, oneGesture, ms, 4000, 5);
    ck(s.gesture > 0 && s.repeats == 0, "with a single gesture available it still never repeats it back to back");
    uint16_t onlyWalkL = (1u << PMD_IDLE) | (1u << PMD_WALKL);
    s = run(PROFILE_DEFAULT, NEED_NONE, onlyWalkL, ms, 2000, 5);
    ck(s.badAct == 0, "a species with only one walk direction never asks for the missing one");
    for (int n = NEED_HUNGRY; n <= NEED_LONELY; n++) {
      Stats z = run(PROFILE_DEFAULT, (Need)n, idleOnly, ms, 300, 8);
      char m[80]; snprintf(m, sizeof m, "need %d on a species with only IDLE falls back to resting", n);
      ck(z.rest + z.shakes == 300 && z.gesture == z.shakes && z.walk == 0 && z.hurt == 0, m);
    }
  }

  // ---------------------------------------------------------------- needs
  {
    Vitals ok = { 100, 100, 100, 100, false, false };
    ck(needOf(ok) == NEED_NONE, "a content creature shows no need");
    Vitals v = ok; v.fullness = 34; ck(needOf(v) == NEED_HUNGRY, "hunger shows below 35");
    v = ok; v.fullness = 35; ck(needOf(v) == NEED_NONE, "and not at 35 (a hint comes before 'sad' at 25)");
    v = ok; v.energy = 20; ck(needOf(v) == NEED_SLEEPY, "low energy reads as sleepy");
    v = ok; v.hygiene = 20; ck(needOf(v) == NEED_DIRTY, "low hygiene reads as dirty");
    v = ok; v.joy = 20; ck(needOf(v) == NEED_LONELY, "low joy reads as lonely (it invites a pat)");
    v = ok; v.fullness = 30; v.energy = 10; ck(needOf(v) == NEED_SLEEPY, "the lowest stat wins");
    v = ok; v.fullness = 20; v.energy = 20; v.hygiene = 20; v.joy = 20; ck(needOf(v) == NEED_HUNGRY, "a tie goes to hunger first");
    v = ok; v.fullness = 0; v.asleep = true; ck(needOf(v) == NEED_NONE, "a sleeping creature shows no need");
    v = ok; v.fullness = 0; v.egg = true; ck(needOf(v) == NEED_NONE, "an egg shows no need");

    // each need has its own body language, none of it distress
    Stats h = run(PROFILE_GENTLE, NEED_HUNGRY, full, ms, 3000, 21);
    Stats s = run(PROFILE_GENTLE, NEED_SLEEPY, full, ms, 3000, 22);
    Stats q = run(PROFILE_GENTLE, NEED_DIRTY, full, ms, 3000, 23);
    Stats l = run(PROFILE_GENTLE, NEED_LONELY, full, ms, 3000, 24);
    ck(h.byAct[PMD_NOD] == 0 && h.byAct[PMD_POSE] == 0 && h.byAct[PMD_BREATH] > 0, "hungry: only soft sighing breaths, no bounce");
    ck(h.walk < g.walk, "hungry: it stays closer to where it is");
    ck(s.byAct[PMD_SLEEP] > 0 && s.walk == 0, "sleepy: it dozes for a moment and does not wander");
    ck(q.shakes > 0 && q.byAct[PMD_SLEEP] == 0, "dirty: it shakes itself off");
    ck(l.byAct[PMD_NOD] * g.gesture > g.byAct[PMD_NOD] * l.gesture, "lonely: a bigger share of its gestures are gentle nods -- an affectionate invitation, not the expressive pose");
    ck(h.hurt + s.hurt + q.hurt + l.hurt == 0, "no need ever uses the HURT pose");
    uint16_t noSleep = full & ~(1u << PMD_SLEEP);
    Stats ns = run(PROFILE_GENTLE, NEED_SLEEPY, noSleep, ms, 1000, 31);
    ck(ns.byAct[PMD_SLEEP] == 0 && ns.badAct == 0, "sleepy without a SLEEP clip degrades to calm resting");
    ck(adjustFor(PROFILE_GENTLE, NEED_HUNGRY).wPose == 0 && PROFILE_GENTLE.wPose == 1, "adjustFor returns a copy; the shared profile is not modified");
  }

  // ---------------------------------------------------------------- reactions
  {
    uint32_t t = 5000;
    Anim a = planReaction(RX_GREET, full, ms, t, false);
    ck(a.act == PMD_NOD && a.prio == P_GREET, "greeting uses NOD when the species has it (gentle, not expressive)");
    ck(a.dur >= 1100 && a.dur <= 2000, "and is brief (about a second)");
    uint16_t m = full & ~(1u << PMD_NOD);
    ck(planReaction(RX_GREET, m, ms, t, false).act == PMD_BREATH, "without NOD the greeting falls back to BREATH");
    m &= ~(1u << PMD_BREATH);
    ck(planReaction(RX_GREET, m, ms, t, false).act == PMD_POSE, "...then POSE");
    m &= ~(1u << PMD_POSE);
    Anim bare = planReaction(RX_GREET, m, ms, t, false);
    ck(bare.act == PMD_IDLE && bare.dur > 0, "...then a plain bob on IDLE: every species still answers");

    Anim p0 = planReaction(RX_PET, full, ms, t, false), p1 = planReaction(RX_PET, full, ms, t, true);
    ck(p0.act != p1.act && p0.prio == P_CARESS, "consecutive caresses alternate clips so it never looks stuck");
    ck(planReaction(RX_CELEBRATE, full, ms, t, false).dur >= 1400, "a celebration is a slightly longer happy dance");
    Anim e = planReaction(RX_ENCOURAGE, full, ms, t, false);
    ck(e.act == PMD_NOD && e.swayPx <= 1 && e.bobPx == 0, "encouragement is a calm nod, with no bounce");
    bool tame = true;
    for (uint8_t k = RX_GREET; k <= RX_ENCOURAGE; k++) {
      Anim z = planReaction(k, full, ms, t, false);
      if (z.swayPx > 3 || z.bobPx > 2) tame = false;
      for (uint32_t u = 0; u <= z.dur; u += 20) {
        if (abs(swayX(z, t + u)) > 3 || bobY(z, t + u) < -2 || bobY(z, t + u) > 0) tame = false;
      }
      if (swayX(z, t) != 0 || bobY(z, t) != 0) tame = false;                  // starts at rest
      if (swayX(z, t + z.dur - 1) != 0 && abs(swayX(z, t + z.dur - 1)) > 1) tame = false;   // ends at rest
    }
    ck(tame, "every reaction's motion stays within 3 px sideways and 2 px up, and starts and ends at rest");
  }

  // ---------------------------------------------------------------- priority
  {
    Overlay o; uint32_t t = 1000;
    Anim greet = planReaction(RX_GREET, full, ms, t, false);
    Anim act = planReaction(RX_CELEBRATE, full, ms, t, false);
    Anim pat = planReaction(RX_PET, full, ms, t, false);
    ck(o.offer(greet, t), "an idle creature accepts a greeting");
    ck(o.offer(pat, t + 100), "a caress interrupts a greeting");
    ck(!o.offer(greet, t + 200), "a greeting never interrupts a caress");
    ck(!o.offer(act, t + 200), "an activity reaction never interrupts a caress");
    ck(o.offer(pat, t + 300), "a new caress may follow a caress");
    o.cancel();
    ck(o.offer(act, t), "an activity reaction plays when idle");
    ck(!o.offer(greet, t + 10), "a greeting never interrupts an activity reaction");
    ck(o.offer(pat, t + 10), "a caress interrupts an activity reaction");
    o.cancel();
    o.offer(pat, t);
    ck(o.offer(greet, t + pat.dur + 1), "once a caress has finished, a lower priority may play again");
    ck(!o.offer(Anim(), t), "an empty reaction is refused");
  }

  // ---------------------------------------------------------------- greeting
  {
    const uint32_t MIN = 60000;
    Greeter g1; uint32_t now = 0;
    // an ordinary day: a touch every few minutes, a screen wake after 5 and 20 minutes
    uint32_t idle = 0;
    for (int i = 0; i < 40; i++) { now += 5 * MIN; g1.observe(now, 5 * MIN - 1); g1.observe(now + 1, 0); }
    ck(!g1.pending, "ordinary use never greets");
    g1.observe(now, 20 * MIN); g1.observe(now + 1, 0);
    ck(!g1.pending, "a 20-minute gap is not an absence");
    g1.observe(now, AWAY_MS - 1); g1.observe(now + 1, 0);
    ck(!g1.pending, "29 minutes 59 seconds is not an absence either");
    g1.observe(now, AWAY_MS); g1.observe(now + 1, 0);
    ck(g1.pending, "30 minutes away is: it greets on the first touch back");
    ck(g1.take(now + 2, true, false), "the greeting plays when the creature is free");
    ck(!g1.take(now + 3, true, false) && !g1.pending, "and only once");
    (void)idle;

    // while the player is just using the device nothing re-triggers it
    for (int i = 0; i < 200; i++) { g1.observe(now + 10 + i * 1000, 800); }
    ck(!g1.pending, "menu navigation and play never greet");

    // a long absence greets the same way, and the cooldown protects against a bounce
    Greeter g2;
    g2.observe(1000, 3UL * 24 * 60 * MIN); g2.observe(1001, 0);
    ck(g2.pending, "three days away still greets");
    ck(g2.take(2000, true, false), "taken");
    g2.offer(2000 + 5 * MIN);
    ck(!g2.pending, "a second offer within 20 minutes is ignored");
    g2.offer(2000 + 21 * MIN);
    ck(g2.pending, "but one after the cooldown is accepted");

    // sleep and busy moments
    Greeter g3; g3.offer(1000);
    ck(!g3.take(1500, false, false) && g3.pending, "a busy moment (care in progress) holds the greeting");
    ck(g3.take(8000, true, false), "and it plays at the first clear moment inside the window");
    Greeter g4; g4.offer(1000);
    ck(!g4.take(1500, true, true) && !g4.pending, "a sleeping creature is never greeted -- the greeting is dropped");
    Greeter g5; g5.offer(1000);
    ck(!g5.take(1000 + GREET_PENDING_MS + 1, true, false) && !g5.pending, "a greeting that never finds a clear moment quietly expires");
    Greeter g6; g6.offer(1000); g6.cancel();
    ck(!g6.take(1100, true, false), "a direct touch can cancel a pending greeting");

    // power-off absence
    Greeter b1; b1.bootAway(100, 29 * MIN); ck(!b1.pending, "booting after 29 minutes off does not greet");
    b1.bootAway(100, 31 * MIN); ck(b1.pending, "booting after 31 minutes off does");
    Greeter b2; b2.bootAway(100, 14UL * 24 * 60 * MIN); ck(b2.pending, "booting after two weeks off greets the same way");
  }

  // ---------------------------------------------------------------- cues, geometry
  {
    int seen = 0, hidden = 0, bad2 = 0;
    for (uint32_t t = 0; t < 33000; t += 50) {
      int p = cuePhase(t, 11000, 2600);
      if (p < 0) hidden++; else { seen++; if (p > 999) bad2++; }
    }
    ck(seen > 0 && hidden > seen * 3 && bad2 == 0, "a need cue appears for about a quarter of the time and never flashes");
    ck(cuePhase(0, 11000, 2600) == 0 && cuePhase(11000, 11000, 2600) == 0, "and repeats on its period");

    ck(fitsCircle(233, 304, 200, 200), "a 200 px sprite on the standard floor fits the round panel");
    ck(!fitsCircle(60, 304, 200, 300), "a box poking out of the circle is detected");
    int c = clampCenterX(60, 304, 200, 200);
    ck(fitsCircle(c, 304, 200, 200) && c > 60, "clampCenterX slides a clipped sprite back inside");
    ck(clampCenterX(233, 304, 200, 200) == 233, "and leaves a sprite that fits alone");
    bool all = true;
    for (int x = WALK_MIN_X; x <= WALK_MAX_X; x += 5)
      for (int off = -3; off <= 3; off++)
        if (!fitsCircle(x + off, 304 - 2, 160, 200)) all = false;
    ck(all, "a Bulbasaur-sized sprite fits across the whole walk range with the largest sway");
  }

  // ---------------------------------------------------------------- neglect is recoverable
  {
    Pet p; p.begin();
    p.dbgHatchAs(1, false);
    p.sleeping = false; p.sleepAuto = SLEEP_NONE;
    p.fullness = p.joy = p.energy = p.hygiene = 100;
    p.lastSeenEpoch = 13 * 3600 + 90;
    const uint32_t bond0 = p.bond;
    // three days awake with no care at all
    for (int i = 0; i < 3 * 24 * 60; i++) { p.lastSeenEpoch = 13 * 3600 + 90 + (uint32_t)i * 60; p.sleeping = false; p.dbgTick(); }
    ck(p.speciesId == 1 && !p.isEgg() && p.ceremony == CER_NONE, "three days of total neglect: the creature is still there");
    ck(p.fullness == 0 && p.joy == 0 && p.energy == 0 && p.hygiene == 0, "(and everything really did hit zero)");
    ck(p.mood() == MOOD_SAD, "it is sad, not gone");
    ck(!p.canFarewellNow() && p.ceremony == CER_NONE, "no ceremony is offered or started by neglect");
    ck(p.careMistakes > 0, "neglect still has a consequence: care mistakes slow its evolution");
    ck(p.bond >= 1 || bond0 == 0, "and bond cools gently but is never wiped out");
    const uint8_t mistakes = p.careMistakes;

    // recovery: feed, wash, play, caress, rest
    p.feedBerry(0); p.feedBerry(1); p.feedBerry(2); p.feedBerry(0);
    for (int i = 0; i < 6; i++) { p.dbgTick(); }
    p.clean();
    p.playResult(15);
    p.caress();
    p.sleeping = false;
    p.energy = 100;     // a night's sleep restores it (sleep_test pins that rate)
    g_ms += 10000;      // let the eating animation finish
    printf("      after care: food=%u joy=%u ene=%u hyg=%u mistakes=%u\n", p.fullness, p.joy, p.energy, p.hygiene, p.careMistakes);
    ck(p.hygiene >= 90, "a bath makes it clean again");
    ck(p.joy >= 40, "play and a caress lift it out of the lonely range again");
    ck(p.fullness >= 40, "berries feed it again");
    ck(p.lowestStat() >= 40, "every need is back above the 'sad' line");
    ck(p.mood() == MOOD_HAPPY, "and it is happy");
    ck(p.careMistakes == mistakes, "immediate care does not instantly forgive mistakes; that takes accumulated good care");
    // 60 good-care ticks (1 hour with every stat above 40) forgive one mistake.
    const uint32_t base = p.lastSeenEpoch;
    for (int i = 0; i < 60; i++) {
      p.fullness = p.joy = p.energy = p.hygiene = 100;
      p.lastSeenEpoch = base + (uint32_t)i * 60; p.sleeping = false; p.dbgTick();
    }
    ck(p.careMistakes < mistakes, "one hour of good care forgives one past mistake");
    // cap at 5 effective levels: even 100 mistakes cannot block evolution forever
    {
      Pet c; c.begin(); c.dbgHatchAs(1, false);
      c.sleeping = false; c.fullness = c.joy = c.energy = c.hygiene = 60;
      c.careMistakes = 100;
      c.ageMinutes = (uint32_t)(DEX_TBL[1].evolveLevel + 5) * MINUTES_PER_LEVEL;
      ck(c.canEvolveNow(), "cap at 5 levels: even 100 care mistakes cannot prevent evolution at evolveLevel + 5");
      c.careMistakes = 6;
      c.ageMinutes = (uint32_t)(DEX_TBL[1].evolveLevel + 5) * MINUTES_PER_LEVEL;
      ck(c.canEvolveNow(), "6 care mistakes: effective penalty capped at 5, still evolves at evolveLevel + 5");
    }
    ck(DEX_TBL[1].evolvesTo != 0 && p.level() + 0u < 100u, "(Bulbasaur can still evolve later)");

    // it survives a restart in its neglected-then-recovered state
    Pet q; q.begin();
    ck(q.speciesId == 1 && q.ceremony == CER_NONE, "the recovered creature reloads from NVS intact");
  }
  {
    // two weeks off: the device was in a drawer
    Pet p; p.begin(); p.dbgHatchAs(1, false); p.sleeping = false;
    p.fullness = p.joy = p.energy = p.hygiene = 100;
    p.dbgSetSeen(13 * 3600);
    p.syncClock(13 * 3600 + 14UL * 24 * 3600);
    printf("      two weeks off: food=%u joy=%u ene=%u hyg=%u\n", p.fullness, p.joy, p.energy, p.hygiene);
    ck(p.speciesId == 1 && p.ceremony == CER_NONE, "two weeks switched off: still there");
    ck(p.fullness >= 15 && p.joy >= 15 && p.energy >= 15 && p.hygiene >= 15, "and no stat is below the 15 floor");
    ck(p.awayMinutes == 14UL * 24 * 60, "the away time is available to the greeting");
    ck(p.mood() != MOOD_EATING, "(no hidden state)");
  }

  // ---------------------------------------------------------------- save compatibility
  {
    Pet p; p.begin(); p.dbgHatchAs(1, false);
    static uint8_t a[8192], b[8192];
    p.setClock(13 * 3600);          // (saves; also pins the saved clock so both exports match)
    size_t na = saveExport(a, sizeof a);
    p.noteActivity(true); p.noteActivity(false); p.awayMinutes = 9999;
    p.setClock(13 * 3600);
    size_t nb = saveExport(b, sizeof b);
    ck(na > 0 && na == nb && memcmp(a, b, na) == 0, "the companion's state never reaches the save: the export is byte-identical");
    Pet q; q.begin();
    ck(q.awayMinutes == 0 && q.activitySeq == 0, "and it is not restored either (RAM only)");
  }

  // ---------------------------------------------------------------- petting bond cooldown
  {
    Pet p; p.begin(); p.dbgHatchAs(1, false);
    p.sleeping = false; p.fullness = p.joy = p.energy = p.hygiene = 100;
    p.dbgClearBondCooldown();
    const uint8_t b0 = p.bond;
    p.caress(); g_ms += 100;
    ck(p.bond > b0, "first caress grants bond");
    const uint8_t b1 = p.bond;
    p.caress(); g_ms += 100;
    ck(p.bond == b1, "a second caress within 60s does not grant additional bond (cooldown active)");
    g_ms += 60000UL;  // advance past the cooldown
    p.caress();
    ck(p.bond > b1, "after the 60-second cooldown, a caress grants bond again");
    // other interactions (clean) are not rate-limited by the petting cooldown
    p.dbgClearBondCooldown(); p.caress(); g_ms += 100; // cooldown active again
    const uint8_t b2 = p.bond;
    p.poops = 1; p.hygiene = 60; p.clean();
    ck(p.bond > b2, "clean() grants bond even when the petting cooldown is active");
  }

  printf("%s\n", bad ? "FAILURES" : "all good");
  return bad ? 1 : 0;
}
