#pragma once
// Living Companion V1 -- the decisions, and only the decisions.
//
// Nothing here draws, plays a sound, reads a clock, touches NVS or allocates.
// The sketch feeds it the time and some random numbers and gets back what the
// creature should do next, so every rule below can be pinned by a host test
// without a screen, and so the feature adds no background work: it is evaluated
// only from the frame loop that already runs. No state in this file is saved --
// the save schema is untouched, and "bond" is read, never written.
//
// The product goal is a creature that seems to be living in the Pokeball, so
// the vocabulary is deliberately small: it rests a lot, it occasionally moves,
// it never repeats itself back to back, it notices when you come home, it
// answers a caress, and it shows -- calmly -- what it needs. It never scolds,
// never pleads, and never reacts to how long you were away with anything but
// pleasure.
#include <stdint.h>
#include <math.h>
#include "sdmon.h"   // PMD_* clip ids

namespace companion {

// ---------------------------------------------------------------- geometry
// The panel is a 466 x 466 circle. A sprite is only safe if its whole box is
// inside it, so every drawn position goes through fitsCircle()/clampCenterX().
constexpr int DISPLAY_CX = 233, DISPLAY_CY = 233, DISPLAY_R = 233;
constexpr int CIRCLE_MARGIN = 4;       // keep a hair off the bezel
constexpr int WALK_MIN_X = 150, WALK_MAX_X = 325;   // the existing floor range

inline bool fitsCircle(int cx, int groundY, int widthPx, int heightPx) {
  const int x0 = cx - widthPx / 2, x1 = x0 + widthPx;
  const int y0 = groundY - heightPx, y1 = groundY;
  const int r = DISPLAY_R - CIRCLE_MARGIN;
  const int xs[2] = { x0, x1 }, ys[2] = { y0, y1 };
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      const int dx = xs[i] - DISPLAY_CX, dy = ys[j] - DISPLAY_CY;
      if (dx * dx + dy * dy > r * r) return false;
    }
  return true;
}
// Slide toward the middle until the box fits (at most the half-width of the
// panel). Cheap, and a no-op for everything that already fits.
inline int clampCenterX(int cx, int groundY, int widthPx, int heightPx) {
  for (int guard = 0; guard < DISPLAY_CX && !fitsCircle(cx, groundY, widthPx, heightPx); guard++)
    cx += (cx < DISPLAY_CX) ? 1 : -1;
  return cx;
}

// ---------------------------------------------------------------- personality
// Archetypes are rows, not code: each is how often the creature strolls, how
// long it rests and which gestures it prefers. Every one stays calm by the same
// rules (never the same gesture twice, a quiet gap after each gesture, needs
// shown gently), so a lively species is livelier, never frantic.
enum Archetype : uint8_t { ARCH_DEFAULT = 0, ARCH_GENTLE, ARCH_ENERGETIC, ARCH_PLAYFUL, ARCH_CURIOUS, ARCH_CONFIDENT,
                           ARCH_SLEEPY, ARCH_COUNT };

struct Profile {
  uint8_t  archetype;
  uint8_t  walkPct, gesturePct;       // chance of a walk / a gesture; the rest rests
  uint16_t restMinMs, restMaxMs;      // how long a quiet moment lasts
  uint16_t gestureGapMs;              // quiet time required after a gesture
  uint8_t  wBreath, wNod, wPose;      // relative weight of each gesture
  uint16_t maxLegPx;                  // furthest a single walk may go
};

// ARCH_DEFAULT is exactly what the game did before: 35% walk, 25% gesture,
// 2-5 s of rest, any gesture equally likely. Every species that has no
// personality yet keeps that feel.
constexpr Profile PROFILE_DEFAULT = { ARCH_DEFAULT, 35, 25, 2000, 5000, 0,    1, 1, 1, 176 };
// Gentle, affectionate, relaxed, now and then curious (Bulbasaur): mostly still
// and breathing, a soft nod now and then, rarely a bigger pose, short strolls.
constexpr Profile PROFILE_GENTLE  = { ARCH_GENTLE,  16, 30, 3500, 8500, 3500, 6, 3, 1, 90 };
// Energetic (Charmander, Pikachu, Jolteon): out and about, short rests, happy poses.
constexpr Profile PROFILE_ENERGETIC = { ARCH_ENERGETIC, 40, 32, 1600, 4200, 2000, 2, 2, 3, 176 };
// Playful (Squirtle, Pichu, Flareon): bouncy, hops and grins, middling walks.
constexpr Profile PROFILE_PLAYFUL   = { ARCH_PLAYFUL,   32, 34, 2000, 5000, 2200, 2, 2, 3, 150 };
// Curious (Eevee, Caterpie): looks around and sniffs at things, short explorations.
constexpr Profile PROFILE_CURIOUS   = { ARCH_CURIOUS,   30, 32, 2500, 6000, 2500, 5, 2, 1, 140 };
// Confident (Charmeleon, Charizard, Wartortle, Blastoise, Raichu): composed, unhurried, a proud pose now and then.
constexpr Profile PROFILE_CONFIDENT = { ARCH_CONFIDENT, 22, 26, 3200, 7500, 3200, 3, 3, 2, 120 };
// Sleepy (Snorlax, Metapod): long rests, the odd yawn or stretch, rarely moves.
constexpr Profile PROFILE_SLEEPY    = { ARCH_SLEEPY,     8, 22, 5000, 11000, 5000, 6, 1, 0, 60 };

// Species with a premium character get a personality that suits it; everything
// else keeps the original feel (ARCH_DEFAULT).
inline uint8_t archetypeFor(int16_t dex) {
  switch (dex) {
    case 1: case 2: case 3: case 134: case 12: case 16: case 148: return ARCH_GENTLE;   // Bulbasaur line, Vaporeon, Butterfree, Pidgey, Dragonair
    case 4: case 25: case 135: case 58: return ARCH_ENERGETIC;             // Charmander, Pikachu, Jolteon, Growlithe
    case 7: case 172: case 136: case 92: case 93: case 94: case 149: return ARCH_PLAYFUL;  // Squirtle, Pichu, Flareon, Gastly line, Dragonite
    case 133: case 10: case 147: return ARCH_CURIOUS;                       // Eevee, Caterpie, Dratini
    case 5: case 6: case 8: case 9: case 26: case 17: case 18: case 59: return ARCH_CONFIDENT;  // + Pidgeotto, Pidgeot, Arcanine
    case 11: case 143: return ARCH_SLEEPY;                                  // Metapod, Snorlax
    default: return ARCH_DEFAULT;
  }
}

inline const Profile &profileFor(int16_t dex) {
  switch (archetypeFor(dex)) {
    case ARCH_GENTLE: return PROFILE_GENTLE;
    case ARCH_ENERGETIC: return PROFILE_ENERGETIC;
    case ARCH_PLAYFUL: return PROFILE_PLAYFUL;
    case ARCH_CURIOUS: return PROFILE_CURIOUS;
    case ARCH_CONFIDENT: return PROFILE_CONFIDENT;
    case ARCH_SLEEPY: return PROFILE_SLEEPY;
    default: return PROFILE_DEFAULT;
  }
}

// ---------------------------------------------------------------- needs
// A need becomes visible a little BEFORE the pet turns "sad" (mood changes at
// 25), so a child sees a hint long before anything looks wrong.
enum Need : uint8_t { NEED_NONE = 0, NEED_HUNGRY, NEED_SLEEPY, NEED_DIRTY, NEED_LONELY };
constexpr uint8_t CUE_BELOW = 35;

struct Vitals { uint8_t fullness, energy, hygiene, joy; bool asleep, egg; };

// The need to show: the lowest stat under CUE_BELOW. Ties go hunger, sleepy,
// dirty, lonely, so a hungry creature is never read as merely lonely.
inline Need needOf(const Vitals &v) {
  if (v.asleep || v.egg) return NEED_NONE;
  Need n = NEED_NONE;
  uint8_t low = CUE_BELOW;
  if (v.fullness < low) { low = v.fullness; n = NEED_HUNGRY; }
  if (v.energy   < low) { low = v.energy;   n = NEED_SLEEPY; }
  if (v.hygiene  < low) { low = v.hygiene;  n = NEED_DIRTY; }
  if (v.joy      < low) { low = v.joy;      n = NEED_LONELY; }
  return n;
}

// A need nudges the profile; it never makes the creature frantic.
inline Profile adjustFor(Profile p, Need n) {
  switch (n) {
    case NEED_HUNGRY: p.walkPct /= 2; p.wNod = 0; p.wPose = 0; p.wBreath = 1; break;   // slow, sighing
    case NEED_SLEEPY: p.walkPct = 0; p.gesturePct = p.gesturePct / 2 + 5;
                      p.restMinMs = (uint16_t)(p.restMinMs + p.restMinMs / 2);
                      p.restMaxMs = (uint16_t)(p.restMaxMs + p.restMaxMs / 2); break;  // little energy
    case NEED_DIRTY:  p.walkPct /= 2; break;
    case NEED_LONELY: p.wNod += 2; p.wBreath += 1; break;                              // gentle invitation, not expressive pose
    default: break;
  }
  return p;
}

// ---------------------------------------------------------------- the director
enum BeatKind : uint8_t { BEAT_REST = 0, BEAT_WALK, BEAT_GESTURE };
enum Fx : uint8_t { FX_NONE = 0, FX_SHAKE };

struct Beat {
  uint8_t  kind = BEAT_REST;
  uint8_t  act = PMD_IDLE;
  uint8_t  fx = FX_NONE;
  uint32_t durationMs = 0;
  int16_t  targetX = 0;
};

struct Director {
  uint8_t  lastGesture = 0xFF;     // never twice in a row
  uint32_t quietUntil = 0;         // end of the last gesture + the profile's gap
};

inline bool has(uint16_t mask, uint8_t act) { return act < 16 && (mask >> act) & 1; }

// hasMask: bit n set when the species has clip n. actMs[n]: that clip's length.
// r1..r3 are caller-supplied random numbers (so a test can drive every branch).
inline Beat nextBeat(Director &d, const Profile &pr, Need need, uint16_t hasMask,
                     const uint32_t *actMs, int curX, uint32_t now,
                     uint32_t r1, uint32_t r2, uint32_t r3) {
  Beat b;
  // "Never twice in a row": remember only the previous BEAT. Anything that is
  // not a gesture forgets it, so breath-rest-breath is natural but
  // breath-breath is impossible.
  const uint8_t last = d.lastGesture;
  d.lastGesture = 0xFF;
  const uint32_t restSpan = pr.restMaxMs > pr.restMinMs ? pr.restMaxMs - pr.restMinMs + 1 : 1;
  b.kind = BEAT_REST; b.act = PMD_IDLE;
  b.durationMs = pr.restMinMs + r3 % restSpan;

  // Needs have a body language of their own. Each uses a clip the species
  // already has; with no clip it falls through to an ordinary calm rest.
  const uint32_t roll = r1 % 100;
  if (need == NEED_SLEEPY && has(hasMask, PMD_SLEEP) && roll < 40 && now >= d.quietUntil) {
    b.kind = BEAT_GESTURE; b.act = PMD_SLEEP;               // nods off for a moment
    b.durationMs = actMs[PMD_SLEEP] + actMs[PMD_SLEEP] / 2 + 400;
    d.quietUntil = now + b.durationMs + pr.gestureGapMs;
    d.lastGesture = PMD_SLEEP;
    return b;
  }
  if (need == NEED_DIRTY && roll < 30 && now >= d.quietUntil) {
    b.kind = BEAT_GESTURE; b.act = PMD_IDLE; b.fx = FX_SHAKE;   // a little shake
    b.durationMs = 1300;
    d.quietUntil = now + b.durationMs + 2500;
    d.lastGesture = 0xFE;
    return b;
  }

  const bool canWalk = has(hasMask, PMD_WALKL) || has(hasMask, PMD_WALKR);
  if (roll < pr.walkPct && canWalk) {
    int lo = WALK_MIN_X, hi = WALK_MAX_X;
    if (pr.maxLegPx) { if (curX - (int)pr.maxLegPx > lo) lo = curX - pr.maxLegPx;
                       if (curX + (int)pr.maxLegPx < hi) hi = curX + pr.maxLegPx; }
    if (hi < lo) hi = lo;
    const int target = lo + (int)(r2 % (uint32_t)(hi - lo + 1));
    const uint8_t walk = target > curX ? PMD_WALKR : PMD_WALKL;
    if (abs(target - curX) >= 24 && has(hasMask, walk)) {
      b.kind = BEAT_WALK; b.act = walk; b.targetX = (int16_t)target;
      b.durationMs = 15000;                       // upper bound; arrival ends it sooner
      return b;
    }
  } else if (roll < (uint32_t)pr.walkPct + pr.gesturePct && now >= d.quietUntil) {
    // Weighted pick among the gestures the species HAS, never the one it just
    // did. HOP is left out (too tall for the screen) and SIT (faces away).
    const uint8_t cand[3] = { PMD_BREATH, PMD_NOD, PMD_POSE };
    const uint8_t w[3]    = { pr.wBreath, pr.wNod, pr.wPose };
    uint32_t total = 0; bool ok[3];
    for (int i = 0; i < 3; i++) {
      ok[i] = has(hasMask, cand[i]) && cand[i] != last && w[i];
      if (ok[i]) total += w[i];
    }
    if (total) {
      uint32_t pickAt = r2 % total;
      for (int i = 0; i < 3; i++) {
        if (!ok[i]) continue;
        if (pickAt < w[i]) {
          b.kind = BEAT_GESTURE; b.act = cand[i];
          b.durationMs = actMs[cand[i]] ? actMs[cand[i]] : 600;
          d.lastGesture = cand[i];
          d.quietUntil = now + b.durationMs + pr.gestureGapMs;
          return b;
        }
        pickAt -= w[i];
      }
    }
    // nothing eligible (species has none, or only the one it just did): rest.
  }
  return b;
}

// ---------------------------------------------------------------- reactions
enum ReactionKind : uint8_t { RX_NONE = 0, RX_GREET, RX_PET, RX_CELEBRATE, RX_ENCOURAGE };
// Higher wins. A direct touch always beats anything spontaneous or automatic.
enum Prio : uint8_t { P_NONE = 0, P_GREET = 1, P_ACTIVITY = 2, P_CARESS = 3 };

struct Anim {
  uint8_t  kind = RX_NONE;
  uint8_t  act = PMD_IDLE;
  uint8_t  prio = P_NONE;
  uint8_t  swayPx = 0;             // lean amplitude -- never more than 3
  uint8_t  bobPx = 0;              // hop amplitude -- never more than 2
  uint32_t t0 = 0, dur = 0;
  bool active(uint32_t now) const { return kind != RX_NONE && now - t0 < dur; }
};

// What clip a reaction uses, with a fallback chain so a species that lacks the
// preferred one still answers (down to a plain bob on IDLE).
inline uint8_t pickClip(uint16_t mask, const uint8_t *prefs, int n) {
  for (int i = 0; i < n; i++) if (has(mask, prefs[i])) return prefs[i];
  return PMD_IDLE;
}

// altFlip lets consecutive caresses vary (NOD, then POSE, then NOD...).
inline Anim planReaction(uint8_t kind, uint16_t mask, const uint32_t *actMs, uint32_t now, bool altFlip) {
  Anim a; a.kind = kind; a.t0 = now;
  switch (kind) {
    case RX_GREET: {
      // NOD first: gentle and affectionate for Bulbasaur; POSE reserved for celebrations.
      static const uint8_t pr[] = { PMD_NOD, PMD_BREATH, PMD_POSE };
      a.act = pickClip(mask, pr, 3); a.prio = P_GREET; a.swayPx = 2; a.bobPx = 1;
      const uint32_t base = actMs[a.act] ? actMs[a.act] : 600;
      a.dur = base < 1100 ? 1100 : base + 300;
      break; }
    case RX_PET: {
      static const uint8_t pa[] = { PMD_NOD, PMD_POSE, PMD_BREATH };
      static const uint8_t pb[] = { PMD_POSE, PMD_NOD, PMD_BREATH };
      a.act = altFlip ? pickClip(mask, pb, 3) : pickClip(mask, pa, 3);
      a.prio = P_CARESS; a.swayPx = 3; a.bobPx = 1;
      const uint32_t base = actMs[a.act] ? actMs[a.act] : 600;
      a.dur = base < 900 ? 900 : base + 200;
      break; }
    case RX_CELEBRATE: {
      static const uint8_t pr[] = { PMD_POSE, PMD_NOD, PMD_BREATH };
      a.act = pickClip(mask, pr, 3); a.prio = P_ACTIVITY; a.swayPx = 2; a.bobPx = 2;
      const uint32_t base = actMs[a.act] ? actMs[a.act] : 600;
      a.dur = base * 2 < 1400 ? 1400 : base * 2;     // twice through: a happy little dance
      break; }
    case RX_ENCOURAGE: {
      static const uint8_t pr[] = { PMD_NOD, PMD_BREATH, PMD_POSE };
      a.act = pickClip(mask, pr, 3); a.prio = P_ACTIVITY; a.swayPx = 1; a.bobPx = 0;
      const uint32_t base = actMs[a.act] ? actMs[a.act] : 600;
      a.dur = base < 1300 ? 1300 : base + 300;       // slow and calm
      break; }
    default: a = Anim(); break;
  }
  return a;
}

// Smooth, small, and zero at both ends so a reaction never snaps in or out.
inline int swayX(const Anim &a, uint32_t now) {
  if (!a.active(now) || !a.swayPx) return 0;
  const float u = (float)(now - a.t0) / (float)a.dur;
  return (int)lroundf(a.swayPx * sinf(u * 6.2831853f) * sinf(u * 3.1415927f));
}
inline int bobY(const Anim &a, uint32_t now) {   // negative = up
  if (!a.active(now) || !a.bobPx) return 0;
  const float u = (float)(now - a.t0) / (float)a.dur;
  return -(int)lroundf(a.bobPx * sinf(u * 3.1415927f));
}

struct Overlay {
  Anim cur;
  uint8_t petFlip = 0;
  bool active(uint32_t now) const { return cur.active(now); }
  // A new reaction is accepted only if nothing of higher priority is playing.
  bool offer(const Anim &a, uint32_t now) {
    if (a.kind == RX_NONE) return false;
    if (cur.active(now) && cur.prio > a.prio) return false;
    cur = a;
    return true;
  }
  void cancel() { cur = Anim(); }
};

// ---------------------------------------------------------------- greeting
// "Welcome home": only after a meaningful absence, at most once per return, and
// the same warm hello however long the gap was.
constexpr uint32_t AWAY_MS = 30UL * 60 * 1000;          // what counts as being away
constexpr uint32_t GREET_COOLDOWN_MS = 20UL * 60 * 1000;
constexpr uint32_t GREET_PENDING_MS = 20UL * 1000;      // gives up if it never gets a clear moment

struct Greeter {
  uint32_t prevIdle = 0, lastGreet = 0, pendingAt = 0;
  bool everGreeted = false, pending = false;

  // Call every frame with "how long since the last touch". An absence ENDS at
  // the first touch afterwards: idle suddenly drops. Ordinary screen wakes and
  // menu navigation never reach AWAY_MS, so they never greet.
  void observe(uint32_t now, uint32_t idleMs) {
    if (idleMs < prevIdle && prevIdle >= AWAY_MS) offer(now);
    prevIdle = idleMs;
  }
  // The device was off: Pet::syncClock reported the minutes.
  void bootAway(uint32_t now, uint32_t awayMs) { if (awayMs >= AWAY_MS) offer(now); }

  void offer(uint32_t now) {
    if (everGreeted && now - lastGreet < GREET_COOLDOWN_MS) return;
    pending = true; pendingAt = now;
  }
  // canPlay is false while something else owns the creature (eating, bath,
  // evolving, a dialog, another screen). A sleeping creature is never woken to
  // be greeted: the greeting is simply dropped.
  bool take(uint32_t now, bool canPlay, bool asleep) {
    if (!pending) return false;
    if (asleep || now - pendingAt > GREET_PENDING_MS) { pending = false; return false; }
    if (!canPlay) return false;
    pending = false; lastGreet = now; everGreeted = true;
    return true;
  }
  void cancel() { pending = false; }
};

// ---------------------------------------------------------------- need cues
// A cue is a short appearance inside a longer period: -1 when hidden, else
// 0..999 through the appearance. Pure arithmetic on the clock, no timers.
inline int cuePhase(uint32_t now, uint32_t periodMs, uint32_t windowMs, uint32_t offsetMs = 0) {
  const uint32_t t = (now + offsetMs) % periodMs;
  return t < windowMs ? (int)(t * 1000 / windowMs) : -1;
}

}  // namespace companion
