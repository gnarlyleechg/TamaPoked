// Renders the synth to a .wav so audio can be judged WITHOUT a board.
//
// Until now audio was the one thing nobody could check here: the emulator stubs
// sfxPlay() to silence, so the only way to hear a change was to flash a board
// and listen, which is a terrible loop for something you want to iterate on.
// This turns that into: run a command, double-click a file.
//
//   tools/emu/tamapoke-emu --wav out.wav --demo duty
//
// It drives the same GbSynth the firmware uses, so what comes out of the
// speaker should be what comes out of this file.
#include "../../gbsynth.h"
#include "../../music.h"
#include "../../music_explore.h"
#include "../../music_original.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

static void writeWav(const char *path, const std::vector<int16_t> &s) {
  FILE *f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "cannot write %s\n", path); return; }
  uint32_t bytes = (uint32_t)(s.size() * 2);
  fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVE", 1, 4, f);
  fwrite("fmt ", 1, 4, f); put32(f, 16); put16(f, 1); put16(f, 1);
  put32(f, GB_RATE); put32(f, GB_RATE * 2); put16(f, 2); put16(f, 16);
  fwrite("data", 1, 4, f); put32(f, bytes);
  fwrite(s.data(), 2, s.size(), f);
  fclose(f);
  printf("wrote %s (%.1f s, %zu samples)\n", path,
         (double)s.size() / GB_RATE, s.size());
}

// Renders whatever the synth currently has queued for `ms`, appending.
static void run(GbSynth &syn, std::vector<int16_t> &out, uint32_t ms) {
  size_t n = (size_t)((uint64_t)ms * GB_RATE / 1000);
  size_t at = out.size();
  out.resize(at + n);
  syn.render(out.data() + at, n, 8);
}

// A note in the Game Boy's own frequency units, so this reads like the data in
// the pret disassemblies rather than like Hz.
static uint16_t gbNote(int semitonesAboveC4) {
  // C4 is about 262 Hz; f = 2048 - 131072/hz
  double hz = 261.63 * pow(2.0, semitonesAboveC4 / 12.0);
  int f = (int)(2048.0 - 131072.0 / hz);
  if (f < 0) f = 0;
  if (f > 2047) f = 2047;
  return (uint16_t)f;
}

// One original track (or the exploring tune) through the real synth, with its
// drum line, `loops` times -- the same scheduling the audio task uses.
static void playTrack(GbSynth &syn, std::vector<int16_t> &out, const MusicNote *c1, uint16_t n1,
                      const MusicNote *c2, uint16_t n2, const MusicNote *dr, uint16_t nd, int loops) {
  for (int l = 0; l < loops; l++) {
    uint32_t at1 = 0, at2 = 0, at3 = 0, clock = 0;
    uint16_t i1 = 0, i2 = 0, i3 = 0;
    while (i1 < n1 || i2 < n2 || (dr && i3 < nd)) {
      if (i1 < n1 && clock >= at1) { const MusicNote &n = c1[i1++];
        if (n.freq) syn.note(0, n.freq, n.duty, n.vol, n.envDir, n.envPeriod, n.ms); else syn.silence(0); at1 += n.ms; }
      if (i2 < n2 && clock >= at2) { const MusicNote &n = c2[i2++];
        if (n.freq) syn.note(1, n.freq, n.duty, n.vol, n.envDir, n.envPeriod, n.ms); else syn.silence(1); at2 += n.ms; }
      if (dr && i3 < nd && clock >= at3) { const MusicNote &n = dr[i3++];
        if (n.freq) syn.noise(n.vol, n.envDir, n.envPeriod, n.ms, n.freq); at3 += n.ms; }
      uint32_t next = 0xFFFFFFFF;
      if (i1 < n1 && at1 < next) next = at1;
      if (i2 < n2 && at2 < next) next = at2;
      if (dr && i3 < nd && at3 < next) next = at3;
      if (next == 0xFFFFFFFF) { next = at1 > at2 ? at1 : at2; if (next <= clock) next = clock + 5; }
      if (next <= clock) next = clock + 5;
      run(syn, out, next - clock);
      clock = next;
    }
  }
  run(syn, out, 400);
}

int wavMain(const char *path, const char *demo) {
  GbSynth syn;
  std::vector<int16_t> out;
  std::string d = demo ? demo : "tour";

  if (d.rfind("orig:", 0) == 0 || d == "explore") {
    // A8 original soundtrack: --demo orig:<name> (see music_original.h), or explore
    if (d == "explore") {
      playTrack(syn, out, MUSIC_EXPLORE.ch1, MUSIC_EXPLORE.n1, MUSIC_EXPLORE.ch2, MUSIC_EXPLORE.n2, nullptr, 0, 2);
    } else {
      const std::string want = d.substr(5);
      bool found = false;
      for (int i = 0; i < OM_COUNT; i++) {
        const OrigTrack &t = ORIG_TBL[i];
        if (want != t.name) continue;
        printf("playing %s (%s)\n", t.name, t.loop ? "loop x2" : "once");
        playTrack(syn, out, t.ch1, t.n1, t.ch2, t.n2, t.dr, t.nd, t.loop ? 2 : 1);
        found = true;
      }
      if (!found) { fprintf(stderr, "no original track named %s\n", want.c_str()); return 1; }
    }
  } else if (d == "duty") {
    // the four duty cycles on the same note, so the difference is obvious
    for (uint8_t dz = 0; dz < 4; dz++) {
      syn.note(0, gbNote(12), dz, 15, 0, 0, 400);
      run(syn, out, 450);
    }
  } else if (d == "env") {
    syn.note(0, gbNote(12), 2, 15, 0, 0, 600); run(syn, out, 650);   // flat
    syn.note(0, gbNote(12), 2, 15, -1, 2, 600); run(syn, out, 650);  // decays
    syn.note(0, gbNote(12), 1, 15, -1, 1, 600); run(syn, out, 650);  // fast decay
  } else if (d == "noise") {
    for (uint16_t p : {2, 4, 8, 16, 32}) {
      syn.noise(15, -1, 2, 300, p);
      run(syn, out, 350);
    }
  } else if (d == "two") {
    // a melody over a bass line: the thing one voice could never do
    static const int mel[] = {12, 14, 16, 19, 16, 14, 12, 7};
    static const int bass[] = {0, 0, 5, 5, 7, 7, 0, 0};
    for (int i = 0; i < 8; i++) {
      syn.note(0, gbNote(mel[i]), 1, 13, -1, 6, 260);
      syn.note(1, gbNote(bass[i] - 12), 2, 9, 0, 0, 260);
      run(syn, out, 270);
    }
  } else if (d == "gym" || d == "trainer" || d == "wild" || d == "win") {
    // A REAL battle theme, both pulse channels, exactly as the data says.
    int t = (d == "gym") ? 0 : (d == "trainer") ? 1 : (d == "wild") ? 2 : 3;
    const MusicTrack &m = MUSIC_TBL[t];
    printf("playing %s (%u + %u events)\n", m.name, m.n1, m.n2);
    uint32_t at1 = 0, at2 = 0;      // ms consumed on each channel
    uint16_t i1 = 0, i2 = 0;
    uint32_t clock = 0;
    const uint32_t LIMIT = 30000;   // 30 s is plenty to judge it
    while (clock < LIMIT && (i1 < m.n1 || i2 < m.n2)) {
      if (i1 < m.n1 && clock >= at1) {
        const MusicNote &n = m.ch1[i1];
        if (n.freq) syn.note(0, n.freq, n.duty, n.vol, n.envDir, n.envPeriod, n.ms);
        else syn.silence(0);
        at1 += n.ms; i1++;
      }
      if (i2 < m.n2 && clock >= at2) {
        const MusicNote &n = m.ch2[i2];
        if (n.freq) syn.note(1, n.freq, n.duty, n.vol, n.envDir, n.envPeriod, n.ms);
        else syn.silence(1);
        at2 += n.ms; i2++;
      }
      uint32_t next = LIMIT;
      if (i1 < m.n1 && at1 < next) next = at1;
      if (i2 < m.n2 && at2 < next) next = at2;
      if (next <= clock) next = clock + 5;
      run(syn, out, next - clock);
      clock = next;
    }
  } else {
    // the tour: everything at once, in the order it was built
    for (uint8_t dz = 0; dz < 4; dz++) { syn.note(0, gbNote(12), dz, 15, 0, 0, 250); run(syn, out, 280); }
    syn.note(0, gbNote(12), 2, 15, -1, 2, 700); run(syn, out, 800);
    syn.noise(15, -1, 3, 400, 4); run(syn, out, 500);
    static const int mel[] = {12, 16, 19, 24, 19, 16};
    for (int i = 0; i < 6; i++) {
      syn.note(0, gbNote(mel[i]), 1, 13, -1, 8, 220);
      syn.note(1, gbNote(mel[i] - 19), 2, 8, 0, 0, 220);
      run(syn, out, 230);
    }
  }
  writeWav(path, out);
  return 0;
}
