#pragma once
// Premium character packs (TPK3): smooth, anti-aliased, natively sized frames
// for a featured species, drawn with real alpha over the room. Everything here
// is pure (no SD, no display), so the host tests exercise exactly this code.
//
// File layout, little-endian:
//   0  "TPK3"   4 u8 version(1)   5 u8 nActs   6 u16 palCount   8 u16 dex
//   10 u16 walk stride (screen px per walk loop, tenths; 0 = default)   12 u32 FNV-1a of bytes [16, size)
//   16 palette: palCount x { u16 rgb565, u8 alpha }   (index 0 must be clear)
//   then nActs x 16-byte act records:
//      u8 id, u8 flags(bit0 loop), u8 nFrames, u8 nImages, u16 w, u16 h,
//      i16 ax, i16 ay (anchor pixel: sits on (x, ground)), u32 offset
//   at offset: nFrames x { u8 image, u16 ms }, (nImages+1) x u32 image offsets
//      (relative to the end of that table), then the image streams.
// Image stream: u8 kind (0 key, 1 delta on the previous image), then ops over
// the w*h index buffer, op = b>>5, count = (b&31)+1, or 32 + next u16 when
// b&31 == 31:
//   0 clear   1 keep (delta only)   2 fill(next byte)   3 literal(count bytes)
//   4 left-delta: count signed 4-bit steps from the pixel to the left
//   5 up: copy the pixel above      6 up-delta: 4-bit steps from the pixel above
// Steps are packed two per byte, low nibble first. The palette is ordered so
// neighbouring shades have neighbouring indices, which is what makes 4 and 6
// pay off on smooth shading.
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "sdmon.h"
#include "companion.h"

namespace premium {

enum Act : uint8_t {
  A_IDLE = 0, A_WALK = 1, A_SLEEP = 3, A_EAT = 4, A_HURT = 5, A_ATTACK = 6, A_POSE = 7, A_HOP = 8,
  A_NOD = 9, A_BREATH = 10, A_SIT = 11, A_LOOK = 12, A_SNIFF = 13, A_NUZZLE = 14, A_PETTED = 15,
  A_HAPPY = 16, A_SHIFT = 17, A_TURN = 18, A_LOOKAROUND = 19, A_WALKSTART = 20, A_WALKSTOP = 21,
  A_HUNGRY = 22, A_DRINK = 23, A_BATH = 24, A_SHAKE = 25, A_CONTENT = 26, A_SLEEPY = 27, A_YAWN = 28,
  A_STRETCH = 29, A_SETTLE = 30, A_WAKE = 31, A_READY = 32, A_SPECIAL = 33, A_VICTORY = 34,
  A_GREET = 35, A_DEFEAT = 36, A_VICTORY_HOME = 37, A_DEFEAT_HOME = 38, A_SHAKE_DRY = 39,
  A_COUNT = 40, A_NONE = 0xFF
};

static const uint32_t MAX_FILE = 6UL * 1024 * 1024;

// Walking without sliding: the walk clip (act A_WALK, two cycles per loop) plants
// each foot and drags it back along the body at exactly the ground speed when the
// body advances WALK_PX_PER_LOOP screen pixels per loop (2 cycles x 45 design
// units x 0.56 px per unit). Keep it in step with STRIDE_UNITS in the art source.
// The floor range the companion walks (150..325) is drawn at 168..298.
static const float WALK_PX_PER_LOOP = 50.4f;
static const float FLOOR_PX_PER_BEH = 130.0f / 175.0f;

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static inline uint32_t fnv1a(const uint8_t *p, uint32_t n) {
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

// Decodes one image stream into dst (n pixels). A key image must not use
// "keep". Returns false on any overrun or a pixel count that does not match.
static inline bool decodeImage(const uint8_t *s, const uint8_t *end, uint8_t *dst, uint32_t n, uint32_t w,
                               bool *isKey = nullptr) {
  if (s >= end || !w) return false;
  const uint8_t kind = *s++;
  if (kind > 1) return false;
  if (isKey) *isKey = (kind == 0);
  uint32_t i = 0;
  while (i < n) {
    if (s >= end) return false;
    const uint8_t b = *s++;
    const uint8_t op = b >> 5;
    uint32_t cnt = (b & 31) + 1u;
    if ((b & 31) == 31) {
      if (s + 2 > end) return false;
      cnt = 32u + rd16(s);
      s += 2;
    }
    if (cnt > n - i) return false;
    switch (op) {
      case 0: memset(dst + i, 0, cnt); break;
      case 1: if (kind == 0) return false; break;
      case 2: if (s >= end) return false; memset(dst + i, *s++, cnt); break;
      case 3:
        if ((uint32_t)(end - s) < cnt) return false;
        memcpy(dst + i, s, cnt); s += cnt; break;
      case 5:
        if (i < w) return false;
        for (uint32_t k = 0; k < cnt; k++) dst[i + k] = dst[i + k - w];
        break;
      case 4: case 6: {
        if (op == 6 && i < w) return false;
        const uint32_t bytes = (cnt + 1) / 2;
        if ((uint32_t)(end - s) < bytes) return false;
        for (uint32_t k = 0; k < cnt; k++) {
          const uint8_t nib = (k & 1) ? (s[k >> 1] >> 4) : (s[k >> 1] & 15);
          const int8_t step = (int8_t)(nib >= 8 ? (int)nib - 16 : (int)nib);
          const uint32_t at = i + k;
          const uint8_t base = op == 4 ? (at ? dst[at - 1] : 0) : dst[at - w];
          dst[at] = (uint8_t)(base + step);
        }
        s += bytes;
        break;
      }
      default: return false;
    }
    i += cnt;
  }
  return s == end;
}

struct ActInfo {
  uint8_t frames = 0, images = 0;
  bool loop = false;
  uint16_t w = 0, h = 0;
  int16_t ax = 0, ay = 0;
  const uint8_t *frameTab = nullptr;   // frames x 3 bytes
  const uint8_t *imgTab = nullptr;     // (images+1) x u32
  const uint8_t *imgData = nullptr;
  uint32_t imgBytes = 0;
};

typedef void *(*AllocFn)(size_t);

// Where a character may stand on the home screen: the round panel, the two
// side buttons and the floor line. Packs are measured against this at load.
struct Layout {
  int16_t ground = 304, cx = 233, cy = 233, r = 231;
  int16_t btnTop = 212, btnBot = 268, btnL = 74, btnR = 392;
};
static const Layout HOME_LAYOUT;

// Battle-only clips are drawn in the arena, not on the home floor.
static inline bool homeAct(uint8_t a) {
  return a != A_READY && a != A_ATTACK && a != A_SPECIAL && a != A_HURT && a != A_VICTORY && a != A_DEFEAT;
}

// A frame's coverage (alpha per pixel) copied out of a pack, so a shape can
// outlive the pack it came from (the evolution flash shows the old form while
// only the new form's pack is resident).
struct Mask {
  uint8_t *a = nullptr;
  uint16_t w = 0, h = 0;
  int16_t ax = 0, ay = 0;
  void release() { free(a); a = nullptr; w = h = 0; }
  bool valid() const { return a && w && h; }
};

struct Pack {
  bool loaded = false;
  int16_t dex = 0;
  uint16_t palCount = 0;
  uint16_t pal[256];
  uint16_t shown[256];       // palette as drawn (night-tinted when gNight)
  uint8_t alpha[256];
  bool night = false;
  ActInfo acts[A_COUNT];
  uint8_t *blob = nullptr;   // owned
  uint32_t size = 0;
  uint8_t *buf = nullptr;    // decode target, max w*h of any act
  uint32_t bufCap = 0;
  int16_t curAct = -1, curImg = -1;
  uint32_t decodeCount = 0;  // images decoded since load (tests, profiling)
  // Measured at load. walkPx: floor the walk clip covers per loop (header bytes
  // 10-11, tenths of a pixel; 0 in older packs = the Bulbasaur stride). floorLo..
  // floorHi: anchor positions where every visible pixel of every home clip, in
  // either facing, stays inside the panel and off the side buttons. topY: the
  // highest visible row on the home screen.
  float walkPx = WALK_PX_PER_LOOP;
  int16_t floorLo = 168, floorHi = 298, topY = 466;

  bool has(uint8_t a) const { return loaded && a < A_COUNT && acts[a].frames > 0; }

  void unload() {
    free(blob); blob = nullptr;
    free(buf); buf = nullptr;
    size = bufCap = 0;
    loaded = false; dex = 0; curAct = curImg = -1;
    for (auto &a : acts) a = ActInfo();
  }

  // Takes ownership of blob (freed on failure too). Validates the whole file,
  // including decoding every image once, so a damaged pack is refused up
  // front instead of drawing garbage later.
  bool parse(uint8_t *b, uint32_t n, AllocFn alloc) {
    unload();
    blob = b; size = n;
    if (!b || n < 16 || n > MAX_FILE || memcmp(b, "TPK3", 4) != 0 || b[4] != 1) { unload(); return false; }
    if (fnv1a(b + 16, n - 16) != rd32(b + 12)) { unload(); return false; }
    const uint8_t nActs = b[5];
    palCount = rd16(b + 6);
    dex = (int16_t)rd16(b + 8);
    if (palCount < 2 || palCount > 256) { unload(); return false; }
    uint32_t p = 16;
    if (p + palCount * 3u > n) { unload(); return false; }
    memset(alpha, 0, sizeof alpha);
    memset(pal, 0, sizeof pal);
    for (uint16_t i = 0; i < palCount; i++) { pal[i] = rd16(b + p); alpha[i] = b[p + 2]; p += 3; }
    if (alpha[0] != 0) { unload(); return false; }
    if (p + nActs * 16u > n) { unload(); return false; }
    uint32_t maxPix = 0;
    for (uint8_t k = 0; k < nActs; k++, p += 16) {
      const uint8_t id = b[p];
      if (id >= A_COUNT || acts[id].frames) { unload(); return false; }
      ActInfo a;
      a.loop = b[p + 1] & 1;
      a.frames = b[p + 2]; a.images = b[p + 3];
      a.w = rd16(b + p + 4); a.h = rd16(b + p + 6);
      a.ax = (int16_t)rd16(b + p + 8); a.ay = (int16_t)rd16(b + p + 10);
      const uint32_t off = rd32(b + p + 12);
      if (!a.frames || !a.images || !a.w || !a.h || a.w > 466 || a.h > 466) { unload(); return false; }
      const uint32_t tab = (uint32_t)a.frames * 3u + (a.images + 1u) * 4u;
      if (off < p + 16 || off > n || n - off < tab) { unload(); return false; }
      a.frameTab = b + off;
      a.imgTab = b + off + a.frames * 3u;
      a.imgData = b + off + tab;
      a.imgBytes = n - (off + tab);
      for (uint8_t f = 0; f < a.frames; f++)
        if (a.frameTab[f * 3] >= a.images || rd16(a.frameTab + f * 3 + 1) == 0) { unload(); return false; }
      uint32_t prev = 0;
      for (uint16_t i = 0; i <= a.images; i++) {
        const uint32_t o = rd32(a.imgTab + i * 4u);
        if (o < prev || o > a.imgBytes || (i == 0 && o != 0)) { unload(); return false; }
        prev = o;
      }
      acts[id] = a;
      const uint32_t px = (uint32_t)a.w * a.h;
      if (px > maxPix) maxPix = px;
    }
    if (!acts[A_IDLE].frames) { unload(); return false; }
    buf = (uint8_t *)alloc(maxPix);
    if (!buf) { unload(); return false; }
    bufCap = maxPix;
    // decode everything once: the only way to know every stream is sound. The
    // home clips are measured on the way through (see floorLo/floorHi).
    const Layout &L = HOME_LAYOUT;
    float lo = -1e9f, hi = 1e9f;
    int16_t top = 466;
    for (uint8_t id = 0; id < A_COUNT; id++) {
      ActInfo &a = acts[id];
      if (!a.frames) continue;
      const bool measure = homeAct(id);
      for (uint8_t i = 0; i < a.images; i++) {
        bool key = false;
        const uint32_t o0 = rd32(a.imgTab + i * 4u), o1 = rd32(a.imgTab + (i + 1) * 4u);
        if (!decodeImage(a.imgData + o0, a.imgData + o1, buf, (uint32_t)a.w * a.h, a.w, &key) || (i == 0 && !key)) {
          unload(); return false;
        }
        if (!measure) continue;
        for (uint16_t y = 0; y < a.h; y++) {
          const uint8_t *row = buf + (uint32_t)y * a.w;
          int16_t x0 = -1, x1 = -1;
          for (uint16_t x = 0; x < a.w; x++)
            if (row[x] && alpha[row[x]] >= 60) { if (x0 < 0) x0 = x; x1 = x; }
          if (x0 < 0) continue;
          const int16_t sy = L.ground - a.ay + y;
          if (sy < top) top = sy;
          const float e = (float)((a.ax - x0) > (x1 - a.ax) ? (a.ax - x0) : (x1 - a.ax));   // either facing
          const float dy = (float)(sy - L.cy);
          if (dy * dy >= (float)L.r * L.r) { lo = 1e9f; hi = -1e9f; continue; }
          const float c = sqrtf((float)L.r * L.r - dy * dy);
          if (L.cx - c + e > lo) lo = L.cx - c + e;
          if (L.cx + c - e < hi) hi = L.cx + c - e;
          if (sy >= L.btnTop && sy <= L.btnBot) {
            if (L.btnL + e > lo) lo = L.btnL + e;
            if (L.btnR - e < hi) hi = L.btnR - e;
          }
        }
      }
    }
    if (lo > hi) { floorLo = floorHi = L.cx; }           // too big to roam: it stays centred
    else { floorLo = (int16_t)ceilf(lo); floorHi = (int16_t)floorf(hi); }
    topY = top;
    const uint16_t wp = rd16(b + 10);
    walkPx = wp ? wp / 10.0f : WALK_PX_PER_LOOP;
    curAct = curImg = -1;
    for (uint16_t i = 0; i < 256; i++) shown[i] = pal[i];
    night = false;
    loaded = true;
    return true;
  }

  uint32_t totalMs(uint8_t act) const {
    if (!has(act)) return 0;
    const ActInfo &a = acts[act];
    uint32_t t = 0;
    for (uint8_t f = 0; f < a.frames; f++) t += rd16(a.frameTab + f * 3 + 1);
    return t;
  }

  uint8_t frameAt(uint8_t act, uint32_t t, bool loop) const {
    const ActInfo &a = acts[act];
    const uint32_t total = totalMs(act);
    if (!total) return 0;
    if (!loop && t >= total) return a.frames - 1;
    t %= total;
    for (uint8_t f = 0; f < a.frames; f++) {
      const uint16_t ms = rd16(a.frameTab + f * 3 + 1);
      if (t < ms) return f;
      t -= ms;
    }
    return a.frames - 1;
  }

  // Index buffer for (act, frame); decodes only what changed since last call.
  const uint8_t *image(uint8_t act, uint8_t frame) {
    if (!has(act)) return nullptr;
    const ActInfo &a = acts[act];
    if (frame >= a.frames) frame = a.frames - 1;
    const int16_t want = a.frameTab[frame * 3];
    if (curAct == act && curImg == want) return buf;
    int16_t start = want;
    while (start > 0 && a.imgData[rd32(a.imgTab + start * 4u)] == 1) start--;   // back to a key
    if (curAct == act && curImg >= start && curImg < want) start = curImg + 1;  // continue forward
    for (int16_t i = start; i <= want; i++) {
      const uint32_t o0 = rd32(a.imgTab + i * 4u), o1 = rd32(a.imgTab + (i + 1) * 4u);
      decodeCount++;
      if (!decodeImage(a.imgData + o0, a.imgData + o1, buf, (uint32_t)a.w * a.h, a.w)) { curAct = curImg = -1; return nullptr; }
    }
    curAct = act; curImg = want;
    return buf;
  }

  // Copies the coverage of (act, frame) into m (alpha per pixel).
  bool silhouette(uint8_t act, uint8_t frame, Mask &m, AllocFn alloc) {
    m.release();
    const uint8_t *img = image(act, frame);
    if (!img) return false;
    const ActInfo &a = acts[act];
    m.a = (uint8_t *)alloc((uint32_t)a.w * a.h);
    if (!m.a) return false;
    for (uint32_t i = 0; i < (uint32_t)a.w * a.h; i++) m.a[i] = alpha[img[i]];
    m.w = a.w; m.h = a.h; m.ax = a.ax; m.ay = a.ay;
    return true;
  }

  void setNight(bool on) {
    if (on == night) return;
    night = on;
    for (uint16_t i = 0; i < 256; i++) {
      const uint16_t c = pal[i];
      if (!on) { shown[i] = c; continue; }
      // match the night room: darker, cooler, a touch of blue kept in the shadows
      uint16_t r = (c >> 11) & 31, g = (c >> 5) & 63, bl = c & 31;
      r = r * 9 / 16; g = g * 10 / 16; bl = bl * 13 / 16 + 2; if (bl > 31) bl = 31;
      shown[i] = (uint16_t)((r << 11) | (g << 5) | bl);
    }
  }
};

static inline uint16_t blend565(uint16_t dst, uint16_t src, uint8_t a) {
  const uint32_t ia = 255u - a;
  const uint32_t r = (((src >> 11) & 31) * a + ((dst >> 11) & 31) * ia + 127) / 255;
  const uint32_t g = (((src >> 5) & 63) * a + ((dst >> 5) & 63) * ia + 127) / 255;
  const uint32_t b = ((src & 31) * a + (dst & 31) * ia + 127) / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// Draws an index image with per-entry alpha into an RGB565 framebuffer.
// (x0, y0) is the image's top-left on screen; flip mirrors it horizontally.
// Returns the number of pixels written (tests and profiling).
static inline uint32_t blit(uint16_t *fb, int fbw, int fbh, const uint8_t *img, int w, int h, int x0, int y0,
                            bool flip, const uint16_t *pal, const uint8_t *alpha) {
  uint32_t wrote = 0;
  for (int y = 0; y < h; y++) {
    const int sy = y0 + y;
    if (sy < 0 || sy >= fbh) continue;
    const uint8_t *row = img + (uint32_t)y * w;
    uint16_t *dst = fb + (uint32_t)sy * fbw;
    for (int x = 0; x < w; x++) {
      const uint8_t idx = row[x];
      if (!idx) continue;
      const int sx = flip ? x0 + (w - 1 - x) : x0 + x;
      if (sx < 0 || sx >= fbw) continue;
      const uint8_t a = alpha[idx];
      if (a >= 250) dst[sx] = pal[idx];
      else if (a) dst[sx] = blend565(dst[sx], pal[idx], a);
      wrote++;
    }
  }
  return wrote;
}

// A flat-coloured shape with soft edges: an index image through the pack's
// alpha (silhouette of the resident form), or a Mask (a captured form).
static inline void blitShape(uint16_t *fb, int fbw, int fbh, const uint8_t *img, const uint8_t *alphaOf, int w, int h,
                             int x0, int y0, bool flip, uint16_t color) {
  for (int y = 0; y < h; y++) {
    const int sy = y0 + y;
    if (sy < 0 || sy >= fbh) continue;
    for (int x = 0; x < w; x++) {
      uint8_t a = img[(uint32_t)y * w + x];
      if (alphaOf) a = alphaOf[a];
      if (!a) continue;
      const int sx = flip ? x0 + (w - 1 - x) : x0 + x;
      if (sx < 0 || sx >= fbw) continue;
      uint16_t &d = fb[(uint32_t)sy * fbw + sx];
      d = a >= 250 ? color : blend565(d, color, a);
    }
  }
}

// ---------------------------------------------------------------- behaviour
// What the companion asked for, translated into the premium library. The
// companion's decisions (companion.h) are untouched; this only chooses which
// of the richer clips expresses them.
// arch (companion::Archetype) colours the choice: the same quiet beat becomes a
// sniff for a curious creature, a hop for a playful one, a yawn for a sleepy one.
// Needs always win over personality, so a hungry or lonely cue reads the same
// for every species.
static inline uint8_t gestureFor(uint8_t pmdAct, uint8_t fx, uint8_t need, uint32_t seed, uint8_t arch = 0) {
  if (fx == companion::FX_SHAKE) return A_SHAKE_DRY;
  const uint32_t r = (seed * 2654435761u) >> 16;
  switch (pmdAct) {
    case PMD_BREATH:
      if (need == companion::NEED_HUNGRY) return A_HUNGRY;
      if (need == companion::NEED_LONELY) return (r % 2) ? A_LOOK : A_NOD;
      switch (arch) {
        case companion::ARCH_ENERGETIC: { static const uint8_t p[] = { A_SHIFT, A_LOOKAROUND, A_HOP, A_BREATH, A_LOOK }; return p[r % 5]; }
        case companion::ARCH_PLAYFUL:   { static const uint8_t p[] = { A_HOP, A_LOOK, A_SHIFT, A_SNIFF, A_HAPPY }; return p[r % 5]; }
        case companion::ARCH_CURIOUS:   { static const uint8_t p[] = { A_LOOKAROUND, A_SNIFF, A_LOOK, A_SNIFF, A_BREATH }; return p[r % 5]; }
        case companion::ARCH_CONFIDENT: { static const uint8_t p[] = { A_BREATH, A_SHIFT, A_LOOKAROUND, A_BREATH }; return p[r % 4]; }
        case companion::ARCH_SLEEPY:    { static const uint8_t p[] = { A_BREATH, A_YAWN, A_SIT, A_BREATH, A_SLEEPY }; return p[r % 5]; }
        default: break;
      }
      { static const uint8_t pick[] = { A_BREATH, A_LOOKAROUND, A_SNIFF, A_SHIFT, A_LOOK };
        return pick[r % 5]; }
    case PMD_NOD:
      if (need == companion::NEED_LONELY) return A_NOD;
      switch (arch) {
        case companion::ARCH_ENERGETIC: case companion::ARCH_PLAYFUL:
          { static const uint8_t p[] = { A_HAPPY, A_HOP, A_NOD }; return p[r % 3]; }
        case companion::ARCH_CONFIDENT: return (r % 3 == 0) ? A_POSE : A_NOD;
        case companion::ARCH_SLEEPY:    return (r % 2) ? A_NOD : A_YAWN;
        case companion::ARCH_CURIOUS:   { static const uint8_t p[] = { A_LOOK, A_NOD, A_HAPPY }; return p[r % 3]; }
        default: break;
      }
      { static const uint8_t pick[] = { A_NOD, A_HAPPY, A_LOOK };
        return pick[r % 3]; }
    case PMD_POSE:
      if (arch == companion::ARCH_ENERGETIC || arch == companion::ARCH_PLAYFUL) { static const uint8_t p[] = { A_POSE, A_HOP, A_HAPPY }; return p[r % 3]; }
      if (arch == companion::ARCH_SLEEPY) return (r % 2) ? A_STRETCH : A_HAPPY;
      return (r % 2) ? A_HAPPY : A_POSE;
    case PMD_HOP: return A_HOP;
    case PMD_SIT: return (r % 3 == 0) ? A_STRETCH : A_SIT;
    case PMD_SLEEP: return (r % 2) ? A_YAWN : A_SLEEPY;
    default: return A_NONE;
  }
}

// A caress is answered in the creature's own way; consecutive pats still
// alternate between two affectionate clips so it never feels canned.
static inline uint8_t reactionFor(uint8_t kind, uint32_t seed, uint8_t arch = 0) {
  switch (kind) {
    case companion::RX_GREET: return A_GREET;
    case companion::RX_PET:
      switch (arch) {
        case companion::ARCH_ENERGETIC: return (seed & 1) ? A_HAPPY : A_PETTED;     // wriggles with delight
        case companion::ARCH_PLAYFUL:   return (seed & 1) ? A_HAPPY : A_NUZZLE;     // giggly, then a cuddle
        case companion::ARCH_CURIOUS:   return (seed & 1) ? A_LOOK : A_NUZZLE;      // looks up at you, leans in
        case companion::ARCH_CONFIDENT: return (seed & 1) ? A_NOD : A_PETTED;       // a pleased, dignified nod
        case companion::ARCH_SLEEPY:    return (seed & 1) ? A_CONTENT : A_PETTED;   // melts into a happy sigh
        default: return (seed & 1) ? A_NUZZLE : A_PETTED;
      }
    case companion::RX_CELEBRATE: return A_VICTORY_HOME;
    case companion::RX_ENCOURAGE: return A_DEFEAT_HOME;
    default: return A_NONE;
  }
}

enum Base : uint8_t { B_IDLE = 0, B_WALK, B_SLEEP, B_EAT, B_BATH };

struct In {
  uint32_t now = 0;
  uint8_t base = B_IDLE;
  int8_t walkDir = 0;          // -1 toward the left, +1 toward the right
  uint8_t shot = A_NONE;       // a one-off clip requested (reaction or gesture)
  uint32_t shotKey = 0;        // changes when a new one is requested
  bool sleepy = false;         // idling while sleepy: drowsy loop instead of idle
};
struct Out { uint8_t act = A_IDLE; uint32_t t = 0; bool loop = true; bool flip = false; };

// Transitions the companion does not have: settling into sleep, waking up,
// turning around, starting and stopping, shaking off after a bath.
struct Director {
  bool faceRight = false;
  uint8_t prevBase = B_IDLE;
  uint32_t baseT0 = 0;
  uint8_t tr = A_NONE, trNext = A_NONE;
  uint32_t trT0 = 0;
  bool flipPending = false;
  uint8_t shot = A_NONE;
  uint32_t shotT0 = 0, shotKey = 0;
  bool primed = false;

  // True while a transition that has its feet planted is playing: the body must
  // not travel across the floor then, or the feet would skate.
  bool holding() const { return tr == A_TURN || tr == A_WALKSTART || tr == A_WALKSTOP; }

  void startTr(const Pack &p, uint8_t a, uint32_t now, uint8_t next = A_NONE) {
    if (!p.has(a)) { tr = A_NONE; return; }
    tr = a; trT0 = now; trNext = next;
  }

  Out update(const Pack &p, const In &in) {
    const uint32_t now = in.now;
    // A fresh director (after a species change) starts in the current state but
    // still plays a request that is live right now (e.g. the post-evolution celebration).
    if (!primed) { primed = true; prevBase = in.base; baseT0 = now; }
    if (in.base != prevBase) {
      const uint8_t was = prevBase;
      prevBase = in.base; baseT0 = now;
      if (in.base != B_IDLE) shot = A_NONE;
      tr = A_NONE; flipPending = false;
      if (was == B_SLEEP) startTr(p, A_WAKE, now);
      else if (in.base == B_SLEEP) startTr(p, A_SETTLE, now);
      else if (in.base == B_WALK) {
        const bool wantRight = in.walkDir > 0;
        if (wantRight != faceRight && in.walkDir) { startTr(p, A_TURN, now); flipPending = (tr == A_TURN); if (!flipPending) faceRight = wantRight; }
        else startTr(p, A_WALKSTART, now);
      } else if (was == B_WALK) startTr(p, A_WALKSTOP, now);
      else if (was == B_BATH) startTr(p, A_SHAKE, now, A_CONTENT);
      else if (was == B_EAT) startTr(p, A_CONTENT, now);
    }
    // turning round in the middle of a walk
    if (in.base == B_WALK && in.walkDir && (in.walkDir > 0) != faceRight && tr != A_TURN && !flipPending) {
      startTr(p, A_TURN, now); flipPending = (tr == A_TURN);
      if (!flipPending) faceRight = in.walkDir > 0;
    }
    // a new one-off request: direct reactions win over a running transition
    if (in.shotKey != shotKey) {
      shotKey = in.shotKey;
      if (in.shot != A_NONE && p.has(in.shot) && in.base == B_IDLE) {
        shot = in.shot; shotT0 = now;
        if (tr != A_TURN) tr = A_NONE;
      }
    }
    Out o;
    if (tr != A_NONE) {
      const uint32_t t = now - trT0, total = p.totalMs(tr);
      if (tr == A_TURN && flipPending && t >= total / 2) { faceRight = !faceRight; flipPending = false; }
      if (t < total) { o.act = tr; o.t = t; o.loop = false; o.flip = faceRight; return o; }
      if (flipPending) { faceRight = !faceRight; flipPending = false; }
      const uint8_t next = trNext;
      tr = A_NONE;
      if (next != A_NONE) { startTr(p, next, trT0 + total); return update(p, in); }
    }
    if (shot != A_NONE) {
      const uint32_t t = now - shotT0, total = p.totalMs(shot);
      if (t < total && in.base == B_IDLE) { o.act = shot; o.t = t; o.loop = false; o.flip = faceRight; return o; }
      shot = A_NONE;
    }
    o.flip = faceRight;
    o.t = now - baseT0;
    switch (in.base) {
      case B_WALK: o.act = A_WALK; break;
      case B_SLEEP: o.act = A_SLEEP; break;
      case B_EAT: o.act = A_EAT; break;
      case B_BATH: o.act = p.has(A_BATH) ? A_BATH : A_IDLE; break;
      default: o.act = (in.sleepy && p.has(A_SLEEPY)) ? A_SLEEPY : A_IDLE; break;
    }
    if (!p.has(o.act)) o.act = A_IDLE;
    return o;
  }
};

}  // namespace premium

// Reads /mons/qNNN.bin into PSRAM and validates it (sdmon.cpp on the board,
// host_impl.cpp in the emulator). False leaves the pack unloaded: the creature
// is then drawn from its ordinary sprite.
bool loadPremium(premium::Pack &p, int16_t dex);
// Size of /mons/qNNN.bin without reading it (0 = absent). Used to decide, from
// measured free PSRAM, whether a second pack may be loaded at all.
uint32_t premiumFileSize(int16_t dex);
