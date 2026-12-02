#pragma once
// Daily discoveries -- the decisions only (drawing and taps live in TamaPoke.ino).
//
// Once a day the companion has found a little something for you: a gift box
// sits beside it on the home screen until you open it. There is no streak and
// nothing to miss: a day you are away simply has no gift waiting, and the next
// day there is one again. Treasures are a gentle collection -- 24 small
// keepsakes, four from each exploration biome -- found as rare discoveries on a
// trip and, now and then, in a gift. Each personality also has a favourite
// activity that makes it a little happier. Nothing here takes anything away.
#include <stdint.h>

namespace gifts {

constexpr uint8_t TREASURES = 24;          // 6 biomes x 4
enum GiftKind : uint8_t { G_BERRY = 0, G_COINS, G_POTION, G_TREASURE, GIFT_KINDS };
constexpr uint8_t GIFT_COINS = 5;

inline const char *treasureName(uint8_t t) {
  static const char *const N[TREASURES] = {
    "clover", "dandelion", "ladybug shell", "honey drop",           // meadow
    "seashell", "starfish", "sea glass", "pearl",                     // beach
    "acorn", "red leaf", "pine cone", "mushroom",                     // forest
    "ember stone", "obsidian", "fire opal", "sun crystal",            // volcano
    "eagle feather", "quartz", "edelweiss", "moon rock",              // mountain
    "snow crystal", "ice pebble", "frost feather", "aurora gem" };    // snowfield
  return t < TREASURES ? N[t] : "treasure";
}
inline uint8_t treasureBiome(uint8_t t) { return t / 4; }

inline uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

inline bool has(uint32_t mask, uint8_t t) { return t < TREASURES && (mask >> t) & 1u; }
inline uint8_t count(uint32_t mask) { uint8_t n = 0; for (uint8_t t = 0; t < TREASURES; t++) n += has(mask, t); return n; }

// A treasure from `biome` not yet in the collection (0xFF if that biome is complete).
inline uint8_t newTreasure(uint32_t mask, uint8_t biome, uint32_t roll) {
  uint8_t c[4], n = 0;
  for (uint8_t k = 0; k < 4; k++) { const uint8_t t = (uint8_t)(biome * 4 + k); if (!has(mask, t)) c[n++] = t; }
  return n ? c[roll % n] : 0xFF;
}
// From anywhere (a gift): any missing treasure.
inline uint8_t anyNewTreasure(uint32_t mask, uint32_t roll) {
  uint8_t n = 0;
  for (uint8_t t = 0; t < TREASURES; t++) n += !has(mask, t);
  if (!n) return 0xFF;
  uint8_t k = (uint8_t)(roll % n);
  for (uint8_t t = 0; t < TREASURES; t++) if (!has(mask, t) && !k--) return t;
  return 0xFF;
}

// Is a gift waiting today? (giftDay = the last day one was opened)
// A9: only a NEW day brings a gift -- setting the clock back (or flipping it
// between two dates) used to hand out another one each time. A gift day more
// than a month ahead of "today" can only be a clock that was wrong and has
// been corrected, so that case is forgiven rather than withholding gifts.
inline bool waiting(uint32_t today, uint32_t giftDay) {
  return today != 0 && (today > giftDay || giftDay > today + 30);
}

// Today's gift: a berry snack, a few coins, a potion, or (about one day in
// five, while the collection is incomplete) a treasure. Stable for the day.
inline uint8_t giftFor(uint32_t today, uint32_t mask) {
  const uint32_t r = mix(today * 2246822519u + 3) % 100;
  if (r < 20 && count(mask) < TREASURES) return G_TREASURE;
  if (r < 45) return G_BERRY;
  if (r < 80) return G_COINS;
  return G_POTION;
}

// Favourite activity by personality (companion::Archetype):
// default/gentle fishing, energetic penalty, playful explore, curious explore,
// confident battle, sleepy fishing.
enum Fav : uint8_t { FAV_FISHING = 0, FAV_PENALTY, FAV_EXPLORE, FAV_TREASURE, FAV_BATTLE };
inline uint8_t favourite(uint8_t arch) {
  static const uint8_t F[7] = { FAV_FISHING, FAV_FISHING, FAV_PENALTY, FAV_EXPLORE, FAV_EXPLORE, FAV_BATTLE, FAV_FISHING };
  return F[arch < 7 ? arch : 0];
}
constexpr uint8_t FAV_JOY = 6;

}  // namespace gifts
