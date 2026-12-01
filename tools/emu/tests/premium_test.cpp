// Premium character packs (TPK3): the decoder, the validator, the alpha
// blitter and the transition director in premium.h -- the exact code the
// firmware runs. A synthetic pack is built here byte by byte, so every check
// runs without the (local-only) artwork; if the real Bulbasaur pack is in the
// sprite fixture it is validated and measured too.
#include "premium.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>
#include <set>
using namespace premium;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

typedef std::vector<uint8_t> Bytes;
static void put16(Bytes &b, uint16_t v) { b.push_back(v & 255); b.push_back(v >> 8); }
static void put32(Bytes &b, uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((v >> (8 * i)) & 255); }
static void op(Bytes &b, int type, uint32_t n, int fill = -1) {
  if (n <= 31) b.push_back((uint8_t)((type << 5) | (n - 1)));
  else { b.push_back((uint8_t)((type << 5) | 31)); put16(b, (uint16_t)(n - 32)); }
  if (fill >= 0) b.push_back((uint8_t)fill);
}

struct ActSpec { uint8_t id; bool loop; uint16_t w, h; int16_t ax, ay; std::vector<std::pair<uint8_t, uint16_t>> frames; std::vector<Bytes> images; };

static Bytes buildPack(const std::vector<ActSpec> &acts, uint16_t dex = 1, int palCount = 4) {
  Bytes pal;
  const uint16_t cols[4] = { 0x0000, 0xF800, 0x07E0, 0x001F };
  const uint8_t al[4] = { 0, 255, 128, 255 };
  for (int i = 0; i < palCount; i++) { put16(pal, cols[i % 4]); pal.push_back(al[i % 4]); }
  const uint32_t headLen = 16 + (uint32_t)pal.size() + 16 * (uint32_t)acts.size();
  Bytes recs, data;
  uint32_t off = headLen;
  for (auto &a : acts) {
    Bytes body;
    for (auto &f : a.frames) { body.push_back(f.first); put16(body, f.second); }
    uint32_t o = 0;
    for (auto &im : a.images) { put32(body, o); o += (uint32_t)im.size(); }
    put32(body, o);
    for (auto &im : a.images) body.insert(body.end(), im.begin(), im.end());
    recs.push_back(a.id); recs.push_back(a.loop ? 1 : 0); recs.push_back((uint8_t)a.frames.size()); recs.push_back((uint8_t)a.images.size());
    put16(recs, a.w); put16(recs, a.h); put16(recs, (uint16_t)a.ax); put16(recs, (uint16_t)a.ay); put32(recs, off);
    data.insert(data.end(), body.begin(), body.end());
    off += (uint32_t)body.size();
  }
  Bytes rest = pal;
  rest.insert(rest.end(), recs.begin(), recs.end());
  rest.insert(rest.end(), data.begin(), data.end());
  Bytes out = { 'T', 'P', 'K', '3', 1, (uint8_t)acts.size() };
  put16(out, (uint16_t)palCount); put16(out, dex); put16(out, 0); put32(out, fnv1a(rest.data(), (uint32_t)rest.size()));
  out.insert(out.end(), rest.begin(), rest.end());
  return out;
}

static void *okAlloc(size_t n) { return malloc(n); }
static void *noAlloc(size_t) { return nullptr; }
static bool parseCopy(Pack &p, const Bytes &b, AllocFn a = okAlloc) {
  uint8_t *m = (uint8_t *)malloc(b.size());
  memcpy(m, b.data(), b.size());
  return p.parse(m, (uint32_t)b.size(), a);
}
static void refix(Bytes &b) {   // recompute the checksum after a deliberate structural edit
  const uint32_t h = fnv1a(b.data() + 16, (uint32_t)b.size() - 16);
  for (int i = 0; i < 4; i++) b[12 + i] = (h >> (8 * i)) & 255;
}

// a 4x2 two-image idle (key + delta) and a one-image 3x3 walk
static std::vector<ActSpec> sample() {
  ActSpec idle{ A_IDLE, true, 4, 2, 2, 2, { {0, 100}, {1, 200}, {0, 100} }, {} };
  Bytes k = { 0 };  op(k, 0, 1); op(k, 3, 2); k.push_back(1); k.push_back(2); op(k, 2, 5, 3);   // 0 1 2 3 | 3 3 3 3
  Bytes d = { 1 };  op(d, 1, 3); op(d, 3, 1); d.push_back(1); op(d, 1, 4);                     // 0 1 2 1 | 3 3 3 3
  idle.images = { k, d };
  ActSpec walk{ A_WALK, true, 3, 3, 1, 3, { {0, 150} }, {} };
  Bytes w = { 0 }; op(w, 2, 9, 2);
  walk.images = { w };
  return { idle, walk };
}

int main() {
  // ------------------------------------------------------------ decoder
  {
    uint8_t dst[8];
    Bytes k = { 0 }; op(k, 0, 1); op(k, 3, 2); k.push_back(7); k.push_back(8); op(k, 2, 5, 9);
    bool key = false;
    CK(decodeImage(k.data(), k.data() + k.size(), dst, 8, 4, &key) && key, "a key image decodes");
    const uint8_t want[8] = { 0, 7, 8, 9, 9, 9, 9, 9 };
    CK(!memcmp(dst, want, 8), "clear, literal and fill runs land where they should");
    Bytes d = { 1 }; op(d, 1, 6); op(d, 0, 2);
    CK(decodeImage(d.data(), d.data() + d.size(), dst, 8, 4) && dst[1] == 7 && dst[6] == 0 && dst[7] == 0, "a delta image keeps unchanged pixels and rewrites the rest");
    Bytes bigk = { 0 }; op(bigk, 2, 300, 5);
    uint8_t big[300];
    CK(decodeImage(bigk.data(), bigk.data() + bigk.size(), big, 300, 4) && big[0] == 5 && big[299] == 5, "a long run uses the extended count");
    Bytes keepInKey = { 0 }; op(keepInKey, 1, 8);
    CK(!decodeImage(keepInKey.data(), keepInKey.data() + keepInKey.size(), dst, 8, 4), "a key image may not 'keep' pixels it never had");
    Bytes over = { 0 }; op(over, 2, 9, 1);
    CK(!decodeImage(over.data(), over.data() + over.size(), dst, 8, 4), "a run past the end of the image is refused");
    Bytes shortLit = { 0 }; op(shortLit, 3, 8); shortLit.push_back(1);
    CK(!decodeImage(shortLit.data(), shortLit.data() + shortLit.size(), dst, 8, 4), "a literal cut short by the end of the stream is refused");
    Bytes trailing = k; trailing.push_back(0);
    CK(!decodeImage(trailing.data(), trailing.data() + trailing.size(), dst, 8, 4), "bytes left over after the image are refused");
    Bytes tooFew = { 0 }; op(tooFew, 2, 7, 1);
    CK(!decodeImage(tooFew.data(), tooFew.data() + tooFew.size(), dst, 8, 4), "an image that stops short is refused");
    // the predictive ops, on a 4-wide image: row 0 by left steps, row 1 copied from above
    Bytes pr = { 0 }; op(pr, 4, 4); pr.push_back(0x35); pr.push_back(0x2F);   // 5 8 7 9 (steps +5 +3 -1 +2)
    op(pr, 5, 2); op(pr, 6, 2); pr.push_back(0x81);                          // 5 8 | 7+1=8 9-8=1
    uint8_t pd[8];
    CK(decodeImage(pr.data(), pr.data() + pr.size(), pd, 8, 4) && pd[0] == 5 && pd[1] == 8 && pd[2] == 7 && pd[3] == 9,
       "left steps rebuild a smooth row from 4-bit differences");
    CK(pd[4] == 5 && pd[5] == 8 && pd[6] == 8 && pd[7] == 1, "copy-above and up-steps rebuild the next row");
    Bytes upFirst = { 0 }; op(upFirst, 5, 8);
    CK(!decodeImage(upFirst.data(), upFirst.data() + upFirst.size(), pd, 8, 4), "copying from above on the first row is refused");
    Bytes op7 = { 0 }; op(op7, 7, 8);
    CK(!decodeImage(op7.data(), op7.data() + op7.size(), pd, 8, 4), "an unknown op is refused");
    Bytes kind2 = { 2 }; op(kind2, 0, 8);
    CK(!decodeImage(kind2.data(), kind2.data() + kind2.size(), dst, 8, 4), "an unknown image kind is refused");
  }

  // ------------------------------------------------------------ parse + playback
  {
    Pack p;
    CK(parseCopy(p, buildPack(sample())), "a well-formed pack loads");
    CK(p.has(A_IDLE) && p.has(A_WALK) && !p.has(A_SLEEP), "it knows which clips it has");
    CK(p.totalMs(A_IDLE) == 400 && p.totalMs(A_WALK) == 150, "clip lengths are the sum of their frame times");
    CK(p.frameAt(A_IDLE, 0, true) == 0 && p.frameAt(A_IDLE, 150, true) == 1 && p.frameAt(A_IDLE, 350, true) == 2, "frame times are honoured");
    CK(p.frameAt(A_IDLE, 450, true) == 0 && p.frameAt(A_IDLE, 9999, false) == 2, "loops wrap; one-shots hold their last frame");
    const uint8_t *a = p.image(A_IDLE, 0);
    CK(a && a[1] == 1 && a[2] == 2 && a[3] == 3, "frame 0 shows the key image");
    const uint32_t n0 = p.decodeCount;
    p.image(A_IDLE, 0);
    CK(p.decodeCount == n0, "asking for the same frame again decodes nothing");
    a = p.image(A_IDLE, 1);
    CK(a && a[3] == 1 && a[4] == 3 && p.decodeCount == n0 + 1, "the next image applies one delta, not a full decode");
    a = p.image(A_IDLE, 2);
    CK(a && a[3] == 3 && p.decodeCount == n0 + 2, "going back to the key image decodes just that key");
    a = p.image(A_WALK, 0);
    CK(a && a[0] == 2 && a[8] == 2, "switching clips decodes the other clip");
    CK(p.bufCap == 9, "the decode buffer is the size of the largest clip, no more");
    p.unload();
    CK(!p.loaded && !p.blob && !p.buf, "unload frees everything");
  }

  // ------------------------------------------------------------ refusing damaged packs
  {
    const Bytes good = buildPack(sample());
    Pack p;
    Bytes b = good; b[0] = 'X';
    CK(!parseCopy(p, b) && !p.loaded, "wrong magic: refused");
    b = good; b[4] = 2; refix(b);
    CK(!parseCopy(p, b), "unknown version: refused");
    b = good; b[b.size() - 1] ^= 0x40;
    CK(!parseCopy(p, b), "one flipped bit in the art: the checksum refuses it");
    b = good; b.resize(b.size() - 3);
    CK(!parseCopy(p, b), "a truncated file is refused");
    auto acts = sample(); acts[1].id = A_IDLE;
    CK(!parseCopy(p, buildPack(acts)), "a clip listed twice is refused");
    acts = sample(); acts[0].frames[1].first = 5;
    CK(!parseCopy(p, buildPack(acts)), "a frame pointing at an image that does not exist is refused");
    acts = sample(); acts[0].frames[0].second = 0;
    CK(!parseCopy(p, buildPack(acts)), "a zero-length frame is refused");
    acts = sample(); acts[0].images[1].push_back(0);
    CK(!parseCopy(p, buildPack(acts)), "a corrupt image stream is refused at load, not drawn as garbage");
    acts = sample(); std::swap(acts[0].images[0], acts[0].images[1]);
    CK(!parseCopy(p, buildPack(acts)), "a clip that starts with a delta image is refused");
    acts = sample(); acts.erase(acts.begin());
    CK(!parseCopy(p, buildPack(acts)), "a pack without an idle clip is refused");
    acts = sample(); acts[1].w = 600;
    CK(!parseCopy(p, buildPack(acts)), "a frame wider than the screen is refused");
    b = buildPack(sample()); b[16 + 2] = 255; refix(b);
    CK(!parseCopy(p, b), "palette entry 0 must be transparent");
    CK(!parseCopy(p, good, noAlloc) && !p.loaded && !p.buf, "out of PSRAM for the decode buffer: refused cleanly");
    CK(!p.parse(nullptr, 100, okAlloc), "no data at all: refused");
  }

  // ------------------------------------------------------------ blitting
  {
    uint16_t fb[6 * 4];
    for (auto &v : fb) v = 0xFFFF;
    const uint8_t img[3 * 2] = { 1, 2, 0, 0, 1, 3 };
    const uint16_t pal[4] = { 0, 0xF800, 0x001F, 0x07E0 };
    const uint8_t al[4] = { 0, 255, 128, 255 };
    uint32_t n = blit(fb, 6, 4, img, 3, 2, 1, 1, false, pal, al);
    CK(n == 4 && fb[1 * 6 + 1] == 0xF800 && fb[1 * 6 + 3] == 0xFFFF, "opaque pixels are copied and clear pixels leave the room alone");
    const uint16_t m = fb[1 * 6 + 2];
    CK(m != 0xFFFF && m != 0x001F && (m & 31) == 31, "a half-transparent edge pixel blends with what is behind it");
    for (auto &v : fb) v = 0;
    blit(fb, 6, 4, img, 3, 2, 1, 1, true, pal, al);
    CK(fb[1 * 6 + 3] == 0xF800 && fb[2 * 6 + 1] == 0x07E0, "mirrored, the image is reversed left to right");
    for (auto &v : fb) v = 0;
    n = blit(fb, 6, 4, img, 3, 2, -1, 3, false, pal, al);   // row 0 at the bottom edge, column 0 off the left
    CK(n == 1 && fb[3 * 6 + 0] != 0 && fb[3 * 6 + 1] == 0, "drawing half off-screen clips instead of writing out of bounds");
    CK(blend565(0x0000, 0xFFFF, 255) == 0xFFFF && blend565(0x0000, 0xFFFF, 0) == 0x0000, "blend endpoints are exact");
  }

  // ------------------------------------------------------------ choosing clips
  {
    std::set<uint8_t> seen;
    for (uint32_t s = 1; s < 200; s++) seen.insert(gestureFor(PMD_BREATH, companion::FX_NONE, companion::NEED_NONE, s * 7919));
    CK(seen.size() >= 4, "an ordinary quiet moment draws on several different idle behaviours");
    CK(!seen.count(A_POSE) && !seen.count(A_HURT), "and never the celebration or the hurt pose");
    CK(gestureFor(PMD_BREATH, 0, companion::NEED_HUNGRY, 5) == A_HUNGRY, "a hungry sigh uses the hungry clip");
    bool lonelyGentle = true;
    for (uint32_t s = 1; s < 50; s++) { uint8_t g = gestureFor(PMD_NOD, 0, companion::NEED_LONELY, s); if (g != A_NOD) lonelyGentle = false; }
    CK(lonelyGentle, "a lonely invitation stays a gentle nod");
    CK(gestureFor(PMD_IDLE, companion::FX_SHAKE, companion::NEED_DIRTY, 3) == A_SHAKE_DRY, "dirty: a dry shake, no bath water");
    std::set<uint8_t> dozes;
    for (uint32_t s = 1; s < 50; s++) dozes.insert(gestureFor(PMD_SLEEP, 0, companion::NEED_SLEEPY, s));
    CK(dozes.count(A_SLEEPY) && dozes.count(A_YAWN) && dozes.size() == 2, "sleepy dozes alternate between nodding off and yawning");
    // personalities colour the same quiet beat differently; needs always win
    {
      std::set<uint8_t> cur, ply, slp, nrg;
      bool needsWin = true;
      for (uint32_t s = 1; s < 300; s++) {
        cur.insert(gestureFor(PMD_BREATH, 0, companion::NEED_NONE, s * 7919, companion::ARCH_CURIOUS));
        ply.insert(gestureFor(PMD_BREATH, 0, companion::NEED_NONE, s * 7919, companion::ARCH_PLAYFUL));
        slp.insert(gestureFor(PMD_POSE, 0, companion::NEED_NONE, s * 7919, companion::ARCH_SLEEPY));
        slp.insert(gestureFor(PMD_BREATH, 0, companion::NEED_NONE, s * 7919, companion::ARCH_SLEEPY));
        nrg.insert(gestureFor(PMD_NOD, 0, companion::NEED_NONE, s * 7919, companion::ARCH_ENERGETIC));
        for (uint8_t a = 0; a < companion::ARCH_COUNT; a++) {
          if (gestureFor(PMD_BREATH, 0, companion::NEED_HUNGRY, s, a) != A_HUNGRY) needsWin = false;
          if (gestureFor(PMD_NOD, 0, companion::NEED_LONELY, s, a) != A_NOD) needsWin = false;
          const uint8_t g = gestureFor(PMD_BREATH, 0, companion::NEED_NONE, s, a);
          if (g == A_HURT || g == A_ATTACK || g == A_SPECIAL) needsWin = false;
        }
      }
      CK(cur.count(A_SNIFF) && cur.count(A_LOOKAROUND) && !cur.count(A_HOP), "a curious creature sniffs and looks around");
      CK(ply.count(A_HOP) && ply.count(A_HAPPY), "a playful one hops and grins");
      CK(slp.count(A_YAWN) && !slp.count(A_HOP) && !slp.count(A_POSE), "a sleepy one yawns and stretches, never hops or poses");
      CK(nrg.count(A_HAPPY) && nrg.count(A_HOP), "an energetic one answers a nod with happy hops");
      CK(needsWin, "hunger and loneliness read the same for every personality, and no personality picks a battle clip at home");
    }
    CK(reactionFor(companion::RX_GREET, 0) == A_GREET, "the welcome home has its own clip");
    CK(reactionFor(companion::RX_PET, 0) != reactionFor(companion::RX_PET, 1), "consecutive pats alternate between enjoying it and nuzzling");
    {
      bool alt = true, affectionate = true;
      std::set<uint8_t> all;
      for (uint8_t a = 0; a < companion::ARCH_COUNT; a++) {
        const uint8_t r0 = reactionFor(companion::RX_PET, 0, a), r1 = reactionFor(companion::RX_PET, 1, a);
        if (r0 == r1) alt = false;
        for (uint8_t r : { r0, r1 }) {
          all.insert(r);
          if (r != A_NUZZLE && r != A_PETTED && r != A_HAPPY && r != A_LOOK && r != A_NOD && r != A_CONTENT) affectionate = false;
        }
        if (reactionFor(companion::RX_GREET, 0, a) != A_GREET) affectionate = false;
      }
      CK(alt && affectionate, "every personality answers a pat in its own affectionate way, alternating, and greets the same");
      CK(all.size() >= 5, "personalities answer pats differently (a happy wriggle, a nod, a contented sigh...)");
    }
    CK(reactionFor(companion::RX_CELEBRATE, 0) == A_VICTORY_HOME && reactionFor(companion::RX_ENCOURAGE, 0) == A_DEFEAT_HOME,
       "a win celebrates, a loss is met calmly");
  }

  // ------------------------------------------------------------ transitions
  {
    // a pack with every transition clip, 400 ms each (one 1x1 image)
    std::vector<ActSpec> acts;
    const uint8_t ids[] = { A_IDLE, A_WALK, A_SLEEP, A_EAT, A_BATH, A_SETTLE, A_WAKE, A_TURN, A_WALKSTART, A_WALKSTOP,
                            A_SHAKE, A_CONTENT, A_PETTED, A_GREET, A_SLEEPY };
    for (uint8_t id : ids) {
      ActSpec a{ id, true, 1, 1, 0, 1, { {0, 200}, {0, 200} }, {} };
      Bytes k = { 0 }; op(k, 2, 1, 1); a.images = { k };
      acts.push_back(a);
    }
    Pack p;
    CK(parseCopy(p, buildPack(acts)), "(setup) transition pack");
    Director d;
    In in; in.now = 1000;
    Out o = d.update(p, in);
    CK(o.act == A_IDLE && !o.flip, "it starts idle, facing its default way");
    in.base = B_SLEEP; in.now = 2000; o = d.update(p, in);
    CK(o.act == A_SETTLE && !o.loop, "falling asleep: it settles down first");
    in.now = 2450; o = d.update(p, in);
    CK(o.act == A_SLEEP && o.loop, "then sleeps");
    in.base = B_IDLE; in.now = 9000; o = d.update(p, in);
    CK(o.act == A_WAKE, "waking: a wake-up clip, not a jump cut");
    in.now = 9450; o = d.update(p, in);
    CK(o.act == A_IDLE, "then back to idle");
    in.base = B_WALK; in.walkDir = -1; in.now = 10000; o = d.update(p, in);
    CK(o.act == A_WALKSTART && !o.flip, "walking the way it faces: it steps off");
    in.now = 10450; o = d.update(p, in);
    CK(o.act == A_WALK, "then walks");
    in.walkDir = 1; in.now = 11000; o = d.update(p, in);
    CK(o.act == A_TURN && !o.flip, "reversing: it turns round first");
    CK(d.holding(), "and the body holds still while it does (feet planted)");
    in.now = 11250; o = d.update(p, in);
    CK(o.act == A_TURN && o.flip, "and faces the new way from the middle of the turn");
    in.now = 11450; o = d.update(p, in);
    CK(o.act == A_WALK && o.flip, "then walks the new way");
    CK(!d.holding(), "and the body travels again");
    in.base = B_IDLE; in.walkDir = 0; in.now = 12000; o = d.update(p, in);
    CK(o.act == A_WALKSTOP && o.flip, "stopping: it plants its feet, still facing the way it went");
    in.now = 12450; o = d.update(p, in);
    CK(o.act == A_IDLE && o.flip, "and keeps that facing at rest");
    in.base = B_BATH; in.now = 13000; o = d.update(p, in);
    CK(o.act == A_BATH, "bathing");
    in.base = B_IDLE; in.now = 15000; o = d.update(p, in);
    CK(o.act == A_SHAKE, "out of the bath: shakes off");
    in.now = 15450; o = d.update(p, in);
    CK(o.act == A_CONTENT, "then a contented sigh");
    in.now = 15900; o = d.update(p, in);
    CK(o.act == A_IDLE, "then idle");
    in.shot = A_PETTED; in.shotKey = 77; in.now = 16000; o = d.update(p, in);
    CK(o.act == A_PETTED && !o.loop, "a pat plays its reaction");
    in.now = 16200; o = d.update(p, in);
    CK(o.act == A_PETTED && o.t == 200, "the same request does not restart it");
    in.now = 16450; o = d.update(p, in);
    CK(o.act == A_IDLE, "it finishes by itself");
    in.base = B_SLEEP; in.now = 17000; d.update(p, in);
    in.shot = A_GREET; in.shotKey = 78; in.now = 18000; o = d.update(p, in);
    CK(o.act == A_SLEEP, "a request while asleep is not played over sleep");
    in.base = B_IDLE; in.shot = A_NONE; in.shotKey = 0; in.sleepy = true; in.now = 20000; d.update(p, in);
    in.now = 20500; o = d.update(p, in);
    CK(o.act == A_SLEEPY && o.loop, "idling while sleepy shows the drowsy loop");
    // a pack without the transition clips still works: it just cuts
    Pack q;
    CK(parseCopy(q, buildPack(sample())), "(setup) minimal pack");
    Director d2; In j; j.now = 100; d2.update(q, j);
    j.base = B_SLEEP; j.now = 200; o = d2.update(q, j);
    CK(o.act == A_IDLE, "a pack with no sleep clips falls back to idle rather than drawing nothing");
    j.base = B_WALK; j.walkDir = 1; j.now = 300; o = d2.update(q, j);
    CK(o.act == A_WALK && o.flip, "with no turn clip it simply faces the new way");
  }

  // ------------------------------------------------------------ species stride, floor band, outlines
  {
    Bytes b = buildPack(sample()); b[10] = 0x2C; b[11] = 0x02;      // 556 tenths
    Pack p;
    CK(parseCopy(p, b) && p.walkPx > 55.59f && p.walkPx < 55.61f, "a species' walk stride is read from the header (tenths of a pixel)");
    Bytes z = buildPack(sample());
    Pack q;
    CK(parseCopy(q, z) && q.walkPx == WALK_PX_PER_LOOP, "a pack that leaves it 0 keeps the default (Bulbasaur) stride");
    CK(q.floorLo < q.floorHi && q.floorLo > 0 && q.floorHi < 466, "a small character low on the floor gets a wide floor band inside the panel");
    Mask m;
    CK(q.silhouette(A_IDLE, 0, m, okAlloc) && m.w == 4 && m.h == 2 && m.a[0] == 0 && m.a[1] == 255, "a frame's outline can be copied out of the pack");
    q.unload();
    CK(m.valid() && m.a[1] == 255, "and outlives the pack it came from (the evolution flash)");
    uint16_t fb[16] = { 0 };
    blitShape(fb, 4, 4, m.a, nullptr, 4, 2, 0, 0, false, 0xF800);
    CK(fb[1] == 0xF800 && fb[0] == 0, "it draws as a flat shape");
    m.release();
    Mask n; Pack r;
    CK(parseCopy(r, z) && !r.silhouette(A_IDLE, 0, n, noAlloc) && !n.valid(), "no memory for the outline: refused cleanly");
  }

  // ------------------------------------------------------------ the real packs, where present
  // (restricted art, local only: each Kanto starter pack that is installed gets the same checks)
  // (the Kanto starters, then every roster species added since; absent packs are skipped)
  static const struct { int dex; const char *name; } ROSTER[] = {
    {1, "Bulbasaur"}, {2, "Ivysaur"}, {3, "Venusaur"}, {4, "Charmander"}, {5, "Charmeleon"}, {6, "Charizard"},
    {7, "Squirtle"}, {8, "Wartortle"}, {9, "Blastoise"}, {172, "Pichu"}, {25, "Pikachu"}, {26, "Raichu"},
    {133, "Eevee"}, {134, "Vaporeon"}, {135, "Jolteon"}, {136, "Flareon"}, {10, "Caterpie"}, {11, "Metapod"}, {12, "Butterfree"}, {16, "Pidgey"}, {17, "Pidgeotto"}, {18, "Pidgeot"},
    {92, "Gastly"}, {93, "Haunter"}, {94, "Gengar"}, {147, "Dratini"}, {148, "Dragonair"}, {149, "Dragonite"}, {58, "Growlithe"}, {59, "Arcanine"},
    {143, "Snorlax"}, {196, "Espeon"}, {197, "Umbreon"}, {470, "Leafeon"}, {471, "Glaceon"}, {700, "Sylveon"} };
  for (const auto &R : ROSTER) {
    const int dex = R.dex;
    const char *const name = R.name;
    char path[512];
    snprintf(path, sizeof path, "%s/q%03d.bin", SPRITE_DIR, dex);
    FILE *f = fopen(path, "rb");
    if (!f) {
      printf("SKIP  no local premium %s pack (%s): real-pack checks did not run\n", name, path);
    } else {
      printf("      --- %s (#%d)\n", name, dex);
      fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
      Bytes raw(n);
      CK(fread(raw.data(), 1, n, f) == (size_t)n, "(setup) read the real pack");
      fclose(f);
      Pack p;
      const clock_t c0 = clock();
      const bool ok = parseCopy(p, raw);
      const double loadMs = 1000.0 * (clock() - c0) / CLOCKS_PER_SEC;
      CK(ok && p.dex == dex, "the real pack validates for its own species (every image decoded once)");
      int clips = 0, frames = 0, images = 0; uint32_t worst = 0, longest = 0;
      for (int a = 0; a < A_COUNT; a++) if (p.has(a)) {
        clips++; frames += p.acts[a].frames; images += p.acts[a].images;
        if (p.acts[a].images > worst) worst = p.acts[a].images;
        if (p.totalMs(a) > longest) longest = p.totalMs(a);
      }
      printf("      %ld bytes, %d clips, %d frames, %d distinct images, decode buffer %u bytes, host load+validate %.1f ms\n",
             n, clips, frames, images, p.bufCap, loadMs);
      printf("      walk %.1f px/loop, floor band x %d..%d, top row %d\n", p.walkPx, p.floorLo, p.floorHi, p.topY);
      CK(p.floorLo <= p.floorHi && p.topY > 108, "it stands clear of the bezel, the buttons and the name/status text");
      CK(clips >= 39, "every clip of the library is present");
      const uint8_t needed[] = { A_IDLE, A_WALK, A_SLEEP, A_EAT, A_HURT, A_ATTACK, A_POSE, A_HOP, A_NOD, A_BREATH, A_SIT,
                                 A_GREET, A_PETTED, A_NUZZLE, A_SETTLE, A_WAKE, A_TURN, A_READY, A_SPECIAL, A_SHAKE_DRY };
      bool all = true;
      for (uint8_t a : needed) if (!p.has(a)) all = false;
      CK(all, "including every clip the firmware asks for");
      CK(p.acts[A_WALK].loop && p.acts[A_IDLE].loop && p.acts[A_SLEEP].loop && !p.acts[A_GREET].loop, "loops loop and reactions play once");
      CK(n < 3L * 1024 * 1024, "the pack fits comfortably in PSRAM (under 3 MB)");
      // every frame of every clip, in play order, through the same path the screen uses
      bool every = true; uint32_t maxStep = 0;
      for (int a = 0; a < A_COUNT; a++) if (p.has(a)) {
        for (int f2 = 0; f2 < p.acts[a].frames; f2++) {
          const uint32_t before = p.decodeCount;
          if (!p.image(a, f2)) every = false;
          if (p.decodeCount - before > maxStep) maxStep = p.decodeCount - before;
        }
      }
      CK(every, "every frame decodes in play order");
      printf("      worst frame step: %u image decodes (back to the nearest key)\n", maxStep);
      CK(maxStep <= 12, "no frame change needs more than a dozen image decodes");
      {
        // cost of the worst frame (decode back to a key + alpha blit), on the host
        static uint16_t fb[466 * 466];
        double worstMs = 0, sumMs = 0; long nf = 0; int worstAct = -1;
        for (int a = 0; a < A_COUNT; a++) if (p.has(a)) {
          p.curAct = -1;                        // cold: nothing decoded yet
          for (int f2 = 0; f2 < p.acts[a].frames; f2++) {
            const clock_t t0 = clock();
            const uint8_t *im = p.image(a, f2);
            blit(fb, 466, 466, im, p.acts[a].w, p.acts[a].h, 100, 100, f2 & 1, p.shown, p.alpha);
            const double ms = 1000.0 * (clock() - t0) / CLOCKS_PER_SEC;
            sumMs += ms; nf++;
            if (ms > worstMs) { worstMs = ms; worstAct = a; }
          }
        }
        printf("      host decode+blit per frame: mean %.3f ms, worst %.3f ms (clip %d)\n", sumMs / nf, worstMs, worstAct);
        CK(worstMs < 25.0, "even the worst frame decodes and blits in far less than a 66 ms animation step on the host");
      }
      // every image's anchor lies inside its frame, so the feet land on the floor line
      bool anchors = true;
      for (int a = 0; a < A_COUNT; a++) if (p.has(a)) {
        const ActInfo &ai = p.acts[a];
        if (ai.ax < 0 || ai.ax >= ai.w || ai.ay < ai.h / 2 || ai.ay > ai.h + 2) anchors = false;
      }
      CK(anchors, "every clip's anchor sits at its feet");
      // random damage anywhere in the file is caught
      srand(4242);
      int caught = 0;
      for (int i = 0; i < 40; i++) {
        Bytes dmg = raw;
        dmg[16 + rand() % (n - 16)] ^= (uint8_t)(1 + rand() % 255);
        Pack q;
        if (!parseCopy(q, dmg)) caught++;
      }
      CK(caught == 40, "40 random single-byte corruptions: every one is refused");
      Bytes cut = raw; cut.resize(n / 2);
      Pack q;
      CK(!parseCopy(q, cut), "a half-copied file is refused");
      CK(!parseCopy(q, raw, noAlloc) && !q.loaded, "and with no PSRAM to spare it is refused cleanly");
    }
  }

  printf("%s\n", bad ? "FAILED" : "all good");
  return bad ? 1 : 0;
}
