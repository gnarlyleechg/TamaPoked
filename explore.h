#pragma once
// Exploration -- the decisions only (drawing and taps live in TamaPoke.ino).
//
// A trip: the child picks one of today's three destinations (meadow, beach,
// forest, volcano, mountain, snowfield -- the six biome backdrops the battles
// already use), then taps the spots along the path. Each spot hints at what it
// tends to hide -- a bush is mostly berries and wild Pokemon, a rock mostly
// coins and useful items, a sparkle mostly surprises and the odd rare find --
// so the choice means something without any reading. Every spot gives
// something; nothing is ever lost. Coins share the activities' daily cap, items
// go to the existing battle bag, berries feed the companion, wild Pokemon can be
// battled or simply greeted. No new statistics, no save-format change.
#include <stdint.h>

namespace explore {

enum Biome : uint8_t { BI_MEADOW = 0, BI_BEACH, BI_FOREST, BI_VOLCANO, BI_MOUNTAIN, BI_SNOW, BIOME_COUNT };
enum SpotKind : uint8_t { SPOT_BUSH = 0, SPOT_ROCK, SPOT_SPARKLE, SPOT_KINDS };
enum Find : uint8_t { F_BERRY = 0, F_COINS, F_ITEM, F_WILD, F_SURPRISE, F_RARE, FIND_COUNT };

constexpr uint8_t SPOTS = 3;
constexpr uint8_t RARE_COINS = 10;

inline const char *biomeName(uint8_t b) {
  static const char *const N[BIOME_COUNT] = { "MEADOW", "BEACH", "FOREST", "VOLCANO", "MOUNTAIN", "SNOWFIELD" };
  return b < BIOME_COUNT ? N[b] : "MEADOW";
}

inline uint32_t mix32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
  return x;
}

// Today's three destinations: distinct, rotating with the day, and always
// including the companion's own home biome when it has one (it is happy there).
inline void destinations(uint32_t day, int8_t home, uint8_t out[3]) {
  uint8_t pool[BIOME_COUNT] = { 0, 1, 2, 3, 4, 5 };
  uint32_t h = mix32(day * 2654435761u + 17);
  for (int i = BIOME_COUNT - 1; i > 0; i--) {        // seeded shuffle
    const int j = (int)(h % (uint32_t)(i + 1));
    h = mix32(h + (uint32_t)i);
    const uint8_t t = pool[i]; pool[i] = pool[j]; pool[j] = t;
  }
  out[0] = pool[0]; out[1] = pool[1]; out[2] = pool[2];
  if (home >= 0 && home < BIOME_COUNT && out[0] != home && out[1] != home && out[2] != home) out[2] = (uint8_t)home;
}

// The three spots of a trip: one of each kind, in a seeded order, so every trip
// offers a real choice.
inline void spotsFor(uint32_t seed, uint8_t out[SPOTS]) {
  out[0] = SPOT_BUSH; out[1] = SPOT_ROCK; out[2] = SPOT_SPARKLE;
  uint32_t h = mix32(seed + 99);
  for (int i = SPOTS - 1; i > 0; i--) {
    const int j = (int)(h % (uint32_t)(i + 1));
    h = mix32(h + 7);
    const uint8_t t = out[i]; out[i] = out[j]; out[j] = t;
  }
}

// What a spot holds. Weights per spot kind (they sum to 100):
//                 berry coins item wild surprise rare
//   bush            45     5    0   35       15     0
//   rock             0    50   25   15       10     0
//   sparkle          0    25   15    0       40    20
inline uint8_t findFor(uint8_t spot, uint32_t roll) {
  static const uint8_t W[SPOT_KINDS][FIND_COUNT] = {
    { 45, 5, 0, 35, 15, 0 }, { 0, 50, 25, 15, 10, 0 }, { 0, 25, 15, 0, 40, 20 } };
  if (spot >= SPOT_KINDS) spot = SPOT_BUSH;
  uint32_t r = roll % 100;
  for (uint8_t f = 0; f < FIND_COUNT; f++) {
    if (r < W[spot][f]) return f;
    r -= W[spot][f];
  }
  return F_SURPRISE;
}

inline uint8_t coinsFor(uint32_t roll) { return (uint8_t)(3 + roll % 4); }        // 3..6
inline uint8_t itemFor(uint32_t roll) { return (uint8_t)((roll % 10) < 7 ? 0 : (roll % 10) < 9 ? 1 : 2); }   // potion mostly

// A little scene for each biome when a spot holds a surprise (joy, no reading
// needed beyond a few words).
inline const char *surprise(uint8_t biome, uint32_t roll) {
  static const char *const S[BIOME_COUNT][2] = {
    { "a rainbow!", "butterflies!" }, { "seashells!", "a big wave!" }, { "fireflies!", "a hollow log!" },
    { "warm springs!", "glowing rocks!" }, { "a mountain view!", "an eagle!" }, { "a snow angel!", "snowflakes!" } };
  return S[biome < BIOME_COUNT ? biome : 0][roll & 1];
}

// A8: after dark, half the surprises are night-only scenes -- the same trip
// feels different by day and by night without any new rules.
inline const char *surpriseAt(uint8_t biome, uint32_t roll, bool night) {
  static const char *const N[BIOME_COUNT][2] = {
    { "fireflies!", "a shooting star!" }, { "glowing waves!", "moonlit shells!" }, { "an owl hoots!", "glowing mushrooms!" },
    { "lava glow!", "a warm night breeze!" }, { "so many stars!", "a shooting star!" }, { "northern lights!", "moon on the snow!" } };
  if (night && (roll & 2)) return N[biome < BIOME_COUNT ? biome : 0][roll & 1];
  return surprise(biome, roll);
}

// How the companion approaches a spot, by personality (companion::Archetype).
inline const char *approach(uint8_t arch) {
  static const char *const A[7] = { "goes to look", "tiptoes over", "dashes over!", "bounces over!", "sniffs around...",
                                    "strides over", "ambles over..." };
  return A[arch < 7 ? arch : 0];
}

// Wild Pokemon of a biome: a stable pick among the candidates the caller lists
// (species of this biome that can hatch and have art on this card).
inline int16_t wildPick(const int16_t *cands, uint16_t n, uint32_t roll) { return n ? cands[roll % n] : -1; }

// Peaceful greeting: joy and a little bond, nothing taken away.
constexpr uint8_t GREET_JOY = 10, GREET_BOND = 1, SURPRISE_JOY = 8, RARE_JOY = 10, BERRY_FULL_JOY = 6;

struct Trip {
  uint8_t biome = 0;
  uint8_t spot[SPOTS] = { 0, 1, 2 };
  uint8_t found[SPOTS] = { 0xFF, 0xFF, 0xFF };    // 0xFF = not yet visited
  uint32_t seed = 0;
  uint8_t visited() const { uint8_t n = 0; for (uint8_t i = 0; i < SPOTS; i++) if (found[i] != 0xFF) n++; return n; }
  bool done() const { return visited() >= SPOTS; }
  void begin(uint8_t b, uint32_t s) {
    biome = b; seed = s;
    spotsFor(s, spot);
    for (uint8_t i = 0; i < SPOTS; i++) found[i] = 0xFF;
  }
  // decide (once) what spot i holds
  uint8_t visit(uint8_t i) {
    if (i >= SPOTS) return 0xFF;
    if (found[i] == 0xFF) found[i] = findFor(spot[i], mix32(seed * 31u + i * 7919u + 1));
    return found[i];
  }
  uint32_t roll(uint8_t i, uint32_t salt) const { return mix32(seed + i * 104729u + salt); }
  // A8: each trip lays its spots out a little differently (-14..+14 px)
  int8_t jitter(uint8_t i) const { return (int8_t)((int)(roll(i, 11) % 29) - 14); }
};

}  // namespace explore
