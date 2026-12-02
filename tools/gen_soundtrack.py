#!/usr/bin/env python3
"""Writes music_original.h: TamaPoke's ORIGINAL soundtrack (A8), composed for
this game -- no melody here is taken from any other game or song.

Every track is two pulse voices (melody, bass) plus an optional noise-drum
line, in the same MusicNote format the Game Boy-style synth already plays.
Loops are long enough not to grate on repeat; home and evening tunes play
once and then leave the room quiet (silence is part of the design).

    python3 tools/gen_soundtrack.py                 # rewrite music_original.h
    python3 tools/gen_soundtrack.py --wav <dir>     # PC previews (rough square waves,
                                                    # NOT what the device speaker sounds like)

Notation: one token per time unit; '-' holds the previous note, '.' rests.
Drums: K kick, S snare, h hat, '.' rest.
"""
import os, struct, sys, wave, random

NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def hz(name):
    semis = NAMES[name[0]] + (1 if '#' in name else 0) - (1 if 'b' in name[1:-1] else 0)
    octave = int(name[-1])
    return 440.0 * 2 ** ((12 * (octave + 1) + semis - 69) / 12)


def gb(name):
    f = 2048 - round(131072 / hz(name))
    assert 0 < f < 2048, name
    return f


def events(text):
    out = []
    for t in text.replace('|', ' ').split():
        if t == '-':
            out[-1][1] += 1
        elif t == '.':
            if out and out[-1][0] is None: out[-1][1] += 1
            else: out.append([None, 1])
        else:
            out.append([t, 1])
    return out


def voice(text, unit, duty, vol, env_dir, env_period):
    rows = []
    for name, n in events(text):
        ms = n * unit
        rows.append((0, duty, 0, 0, 0, ms) if name is None else (gb(name), duty, vol, env_dir, env_period, ms))
    return rows


DRUM = {'K': (60, 11, -1, 2), 'S': (6, 9, -1, 1), 'h': (2, 4, -1, 1)}   # noise period, vol, dir, env


def drums(text, unit, k=1.0):
    rows = []
    for t in text.replace('|', ' ').split():
        if t == '.':
            if rows and rows[-1][0] == 0: rows[-1] = rows[-1][:5] + (rows[-1][5] + unit,)
            else: rows.append((0, 0, 0, 0, 0, unit))
        else:
            p, v, d, e = DRUM[t]
            rows.append((p, 0, max(1, int(v * k)), d, e, unit))
    return rows


# ------------------------------------------------------------------ the tracks
TRACKS = []


def track(sym, title, loop, unit, melody, bass, mel=(2, 10, -1, 4), bas=(1, 7, -1, 6), drum=None, drum_k=1.0):
    ch1 = voice(melody, unit, *mel)
    ch2 = voice(bass, unit, *bas)
    dr = drums(drum, unit, drum_k) if drum else []
    t1, t2 = sum(r[5] for r in ch1), sum(r[5] for r in ch2)
    assert t1 == t2, (sym, t1, t2)
    if dr: assert sum(r[5] for r in dr) == t1, (sym, 'drums', sum(r[5] for r in dr), t1)
    TRACKS.append((sym, title, loop, ch1, ch2, dr))


# Home, daytime: "Sunny Windowsill" -- F major, an easy amble; plays once.
track('HOME', 'sunnywindowsill', False, 300,
      """A4 . C5 . F5 - E5 D5 | C5 - A4 - G4 - - . | Bb4 . D5 . G5 - F5 E5 | F5 - - - - - - . |
         A4 C5 F5 A5 G5 - F5 - | E5 - C5 - D5 - - . | Bb4 D5 G5 Bb5 A5 - G5 - | F5 - - - - - - . |""",
      """F3 - C3 - F3 - C3 - | F3 - C3 - C3 - E3 - | Bb2 - F3 - Bb2 - F3 - | F3 - C3 - F3 - - . |
         F3 - C3 - F3 - A3 - | C3 - G3 - C3 - E3 - | Bb2 - D3 - C3 - E3 - | F3 - C3 - F2 - - . |""",
      mel=(1, 9, -1, 5), bas=(1, 6, -1, 7))

# Evening: "Lantern Lullaby" -- a slow C-major waltz for bedtime; plays once.
track('EVENING', 'lanternlullaby', False, 520,
      """E5 - G5 | C5 - - | D5 - F5 | B4 - - | C5 E5 G5 | A5 - G5 | F5 E5 D5 | C5 - - |
         E5 - G5 | C6 - B5 | A5 - F5 | D5 - - | C5 E5 G5 | F5 - D5 | B4 C5 D5 | C5 - . |""",
      """C3 G3 E3 | C3 G3 E3 | G2 D3 F3 | G2 D3 F3 | A2 E3 C4 | F2 C3 A3 | G2 D3 B3 | C3 G3 C4 |
         C3 G3 E3 | A2 E3 C4 | F2 C3 A3 | G2 D3 B3 | A2 E3 C4 | F2 C3 A3 | G2 D3 F3 | C3 G2 . |""",
      mel=(1, 8, -1, 6), bas=(2, 5, -1, 6))

# Wild battle: "Rustle in the Grass" -- A minor, quick and bright, drums.
track('WILD', 'rustleinthegrass', True, 200,
      """A4 C5 E5 A5 G5 E5 C5 E5 | F5 E5 D5 C5 B4 C5 D5 - |
         A4 C5 E5 A5 B5 A5 G5 E5 | F5 E5 D5 B4 C5 - A4 - |
         D5 F5 A5 D6 C6 A5 F5 A5 | G5 F5 E5 D5 C5 D5 E5 - |
         A5 G5 F5 E5 D5 E5 C5 D5 | B4 C5 D5 E5 A4 - - . |
         C5 E5 G5 C6 B5 G5 E5 G5 | A5 G5 F5 E5 D5 E5 F5 - |
         E5 G5 B5 E6 D6 B5 G5 B5 | C6 B5 A5 G5 A5 - E5 - |
         F5 A5 C6 F6 E6 C6 A5 C6 | D6 C6 B5 A5 G5 A5 B5 - |
         C6 B5 A5 G5 F5 E5 D5 E5 | E5 F5 G#5 B5 A5 - - . |""",
      """A2 A3 A2 A3 A2 A3 A2 A3 | F2 F3 F2 F3 G2 G3 G2 G3 |
         A2 A3 A2 A3 A2 A3 A2 A3 | F2 F3 F2 F3 E2 E3 E2 E3 |
         D2 D3 D2 D3 D2 D3 D2 D3 | C3 C4 C3 C4 G2 G3 G2 G3 |
         F2 F3 F2 F3 F2 F3 F2 F3 | E2 E3 E2 E3 A2 A3 A2 . |
         C3 C4 C3 C4 C3 C4 C3 C4 | F2 F3 F2 F3 G2 G3 G2 G3 |
         E2 E3 E2 E3 E2 E3 E2 E3 | A2 A3 A2 A3 E2 E3 E2 E3 |
         F2 F3 F2 F3 F2 F3 F2 F3 | G2 G3 G2 G3 G2 G3 G2 G3 |
         C3 C4 C3 C4 D3 D4 D3 D4 | E2 E3 E2 E3 E2 E3 E2 . |""",
      mel=(2, 9, -1, 3), bas=(1, 6, -1, 2),
      drum="""K h S h K h S h | K h S h K h S h | K h S h K h S h | K h S h K K S h |
              K h S h K h S h | K h S h K h S h | K h S h K h S h | K h S S K . S . |
              K . S . K . S . | K . S . K . S h | K . S . K . S . | K h S h K K S h |
              K h S h K h S h | K h S h K h S h | K h S h K K S h | K S K S K . S . |""", drum_k=0.65)

# Gym battle: "Badge on the Line" -- D minor, driving, a bigger finish, drums.
track('GYM', 'badgeontheline', True, 185,
      """D5 - A4 D5 F5 - E5 D5 | C5 - G4 C5 E5 - D5 C5 |
         Bb4 - F4 Bb4 D5 - C5 Bb4 | A4 C#5 E5 A5 G5 F5 E5 C#5 |
         D5 F5 A5 - G5 F5 E5 F5 | D5 E5 F5 G5 A5 - Bb5 - |
         A5 G5 F5 E5 D5 E5 F5 D5 | C#5 D5 E5 C#5 D5 - - . |
         F5 - C5 F5 A5 - G5 F5 | E5 - C5 E5 G5 - F5 E5 |
         D5 - Bb4 D5 F5 - E5 D5 | C#5 E5 A5 C#6 Bb5 A5 G5 E5 |
         F5 A5 D6 - C6 Bb5 A5 G5 | F5 G5 A5 Bb5 C6 - D6 - |
         C#6 A5 E5 C#5 A4 C#5 E5 G5 | F5 E5 D5 C#5 D5 - - . |""",
      """D2 D3 D2 D3 D2 D3 D2 D3 | C2 C3 C2 C3 C2 C3 C2 C3 |
         Bb2 Bb3 Bb2 Bb3 Bb2 Bb3 Bb2 Bb3 | A2 A3 A2 A3 A2 A3 A2 A3 |
         D2 D3 D2 D3 D2 D3 D2 D3 | Bb2 Bb3 Bb2 Bb3 C3 C4 C3 C4 |
         D2 D3 D2 D3 G2 G3 G2 G3 | A2 A3 A2 A3 D2 D3 D2 . |
         F2 F3 F2 F3 F2 F3 F2 F3 | C3 C4 C3 C4 C3 C4 C3 C4 |
         Bb2 Bb3 Bb2 Bb3 Bb2 Bb3 Bb2 Bb3 | A2 A3 A2 A3 A2 A3 A2 A3 |
         D3 D4 D3 D4 D3 D4 D3 D4 | Bb2 Bb3 Bb2 Bb3 C3 C4 C3 C4 |
         A2 A3 A2 A3 A2 A3 A2 A3 | A2 A3 A2 A3 D2 D3 D2 . |""",
      mel=(2, 9, -1, 3), bas=(2, 6, -1, 2),
      drum="""K h S h K K S h | K h S h K K S h | K h S h K K S h | K h S h K S S S |
              K h S h K K S h | K h S h K K S h | K h S h K K S h | K S K S K . S . |
              K . S . K K S . | K . S . K K S . | K . S . K K S . | K h S h K S S S |
              K h S h K K S h | K h S h K K S h | K h S h K K S h | K S K S K . S . |""", drum_k=0.6)

# Mini-games: "Ready, Set, Bounce" -- G major, light and springy, drums.
track('GAME', 'readysetbounce', True, 214,
      """G4 B4 D5 G5 . D5 B4 . | C5 E5 G5 C6 . G5 E5 . | D5 . D5 E5 F#5 . A5 . | G5 F#5 E5 D5 B4 . G4 . |
         G4 B4 D5 G5 . D5 B4 . | C5 E5 G5 C6 . G5 E5 . | A5 . G5 F#5 E5 . D5 . | G5 . D5 . G4 . . . |""",
      """G2 . D3 . G2 . D3 . | C3 . G3 . C3 . G3 . | D3 . A2 . D3 . F#3 . | G2 . D3 . G2 . B2 . |
         G2 . D3 . G2 . D3 . | C3 . G3 . C3 . G3 . | D3 . A2 . D3 . F#3 . | G2 . D3 . G2 . . . |""",
      mel=(1, 8, -1, 2), bas=(2, 6, -1, 2),
      drum="""K . h . S . h . | K . h . S . h . | K . h . S . h . | K . h . S . S . |
              K . h . S . h . | K . h . S . h . | K . h . S . h . | K . S . K . . . |""", drum_k=0.7)

# Evolution: "Something New" -- a rising, shimmering key-change climb; once.
track('EVOLVE', 'somethingnew', False, 110,
      """C5 E5 G5 C6 E5 G5 C6 E6 | D5 F#5 A5 D6 F#5 A5 D6 F#6 | E5 G#5 B5 E6 G#5 B5 E6 G#6 |
         A5 - - - C#6 - - - | E6 - - - - - - - | - - - - - - - . |""",
      """C3 - - - - - - - | D3 - - - - - - - | E3 - - - - - - - |
         A2 - - - A3 - - - | A2 - - - - - - - | - - - - - - - . |""",
      mel=(0, 11, -1, 6), bas=(2, 8, 0, 0))

# Victory: "We Did It!" -- a bright, warm fanfare; once.
track('VICTORY', 'wedidit', False, 150,
      """G4 - C5 - E5 - G5 - - - E5 - G5 - - - | A5 - - - F5 - G5 - - - - - - - - . |
         E5 - G5 - C6 - - - - - - - - - - . |""",
      """C3 - - - C3 - - - C3 - - - C3 - - - | F3 - - - F3 - G3 - - - G2 - - - - . |
         C3 - G3 - C4 - - - - - - - - - - . |""",
      mel=(2, 11, -1, 5), bas=(1, 8, -1, 5))

# Rare discovery: "Twinkle Find" -- a sparkle and a held, shining note; once.
track('RARE', 'twinklefind', False, 90,
      """B5 E6 B6 . G#6 . E6 - - - - - B6 - - - - - - - . . . . |""",
      """E4 . B4 . E5 . . . . . . . E4 - - - - - - - . . . . |""",
      mel=(0, 10, -1, 5), bas=(1, 5, -1, 6))

# Daily gift: "Ta-da!" -- a small, playful reveal; once.
track('GIFT', 'tada', False, 120,
      """C5 . G4 . C5 E5 G5 - - . C6 - - - - . |""",
      """C3 . G2 . C3 . E3 - - . C3 - G3 - C4 . |""",
      mel=(2, 10, -1, 4), bas=(1, 7, -1, 4))


def header():
    L = ['// GENERATED by tools/gen_soundtrack.py - do not edit',
         '// TamaPoke original soundtrack (A8): every melody here was composed for this game.',
         '#pragma once', '#include "music.h"', '',
         'struct OrigTrack {',
         '  const MusicNote *ch1; uint16_t n1;',
         '  const MusicNote *ch2; uint16_t n2;',
         '  const MusicNote *dr; uint16_t nd;   // noise drums: freq = noise period, 0 = rest',
         '  bool loop;',
         '  const char *name;',
         '};', '']
    for sym, title, loop, ch1, ch2, dr in TRACKS:
        for nm, rows in (('CH1', ch1), ('CH2', ch2), ('DR', dr)):
            if not rows: continue
            L.append('static const MusicNote OM_%s_%s[%d] = {' % (sym, nm, len(rows)))
            L += ['  { %d, %d, %d, %d, %d, %d },' % r for r in rows]
            L.append('};')
    L.append('enum OrigId : uint8_t { %s, OM_COUNT };' % ', '.join('OM_' + t[0] for t in TRACKS))
    L.append('static const OrigTrack ORIG_TBL[OM_COUNT] = {')
    for sym, title, loop, ch1, ch2, dr in TRACKS:
        L.append('  { OM_%s_CH1, %d, OM_%s_CH2, %d, %s, %d, %s, "%s" },' % (
            sym, len(ch1), sym, len(ch2), ('OM_%s_DR' % sym) if dr else 'nullptr', len(dr), 'true' if loop else 'false', title))
    L.append('};')
    return '\n'.join(L) + '\n'


def render_wav(path, ch1, ch2, dr, loops=1, rate=22050):
    duties = {0: .125, 1: .25, 2: .5, 3: .75}
    def pulse(rows):
        out = []
        for _ in range(loops):
            for f, duty, vol, ed, ep, ms in rows:
                n = int(rate * ms / 1000)
                if not f: out += [0.0] * n; continue
                fr = 131072 / (2048 - f); d = duties[duty]
                for i in range(n):
                    t = i / rate
                    v = vol + ed * (t / (ep / 64)) if ep else vol
                    out.append(max(0, min(15, v)) / 15 * (1 if (t * fr) % 1 < d else -1))
        return out
    def noise(rows):
        out = []; rnd = random.Random(7)
        for _ in range(loops):
            for p, _, vol, ed, ep, ms in rows:
                n = int(rate * ms / 1000)
                if not p: out += [0.0] * n; continue
                hold = max(1, p // 2); cur = 1.0
                for i in range(n):
                    if i % hold == 0: cur = rnd.choice((-1.0, 1.0))
                    t = i / rate
                    v = vol + ed * (t / (ep / 64)) if ep else vol
                    out.append(max(0, min(15, v)) / 15 * cur)
        return out
    a, b = pulse(ch1), pulse(ch2)
    c = noise(dr) if dr else []
    n = max(len(a), len(b), len(c))
    a += [0.0] * (n - len(a)); b += [0.0] * (n - len(b)); c += [0.0] * (n - len(c))
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<h', int(7000 * (x + y + 0.6 * z) / 2.6)) for x, y, z in zip(a, b, c)))


if __name__ == '__main__':
    if '--wav' in sys.argv:
        d = sys.argv[sys.argv.index('--wav') + 1]; os.makedirs(d, exist_ok=True)
        for sym, title, loop, ch1, ch2, dr in TRACKS:
            p = os.path.join(d, '%s_%s.wav' % (sym.lower(), title))
            render_wav(p, ch1, ch2, dr, loops=2 if loop else 1)
            print('wav', p)
    else:
        here = os.path.dirname(os.path.abspath(__file__))
        with open(os.path.join(here, '..', 'music_original.h'), 'w', newline='\n') as f:
            f.write(header())
        for sym, title, loop, ch1, ch2, dr in TRACKS:
            print('%-8s %-18s %5.1f s %s' % (sym, title, sum(r[5] for r in ch1) / 1000.0, 'loop' if loop else 'once'))
