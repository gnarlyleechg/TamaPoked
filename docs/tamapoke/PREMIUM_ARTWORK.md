# Premium character artwork (A3) — Bulbasaur

A smooth, anti-aliased character drawn natively over the room, with its own
animation library, replacing the pixel sprite for one species. Everything here is
**software-verified only**; nothing was run on hardware.

## What ships in the repository, and what does not

| In Git | Local only (ignored) |
|---|---|
| `premium.h` — TPK3 format, decoder, alpha blitter, transition director | `tools/sdcard/mons/q001.bin` — the Bulbasaur pack |
| `tools/premium/pack_tpk3.py`, `svgrender.py` — generic packer and SVG renderer | `local-only/premium-bulbasaur/` — the vector rig, animation keyframes, renders and review media |
| loader glue in `sdmon.cpp`, `TamaPoke.ino`, emulator stubs | |
| `premium_test`, `premium_flow_test` | |

Bulbasaur is a Nintendo / Creatures / GAME FREAK character. The vector drawing of
it was authored for this private, non-commercial project and is treated like the
other restricted Pokémon art: **never committed, never published**. The tests run
without it (the format tests build their own synthetic packs) and report SKIP for
the real-pack checks when it is absent.

## Method (decision record)

Tools available on this machine: Python + Pillow, librsvg and cairo (system
libraries, driven through `ctypes`), g++. No Blender, Inkscape, ImageMagick or
ffmpeg; no image-generation capability; no paid services were used.

| Option | Verdict |
|---|---|
| Existing credited pixel sprites, upscaled | Rejected: still pixel art. |
| Image generation | Not available here. |
| Blender 3D render | Not installed; a faithful 3D Bulbasaur needs a sculpted model that cannot be produced reliably without one. |
| **Hand-authored layered SVG rig, rendered by librsvg, posed by keyframes** | **Chosen.** Resolution-independent, consistent identity across every frame (one rig), exact control of anatomy and expression, scriptable and reproducible, no network. |
| Procedural stretching of one drawing | Rejected: distorts anatomy. The rig moves parts about joints (head, ears, bulb, four legs) and swaps discrete expressions instead. |

Style candidates A (clean cel), B (soft painted) and C (A's heavier outline with
B's colour) and three proportion sets were rendered and compared in the real room
at scale. **C / "final" proportions was chosen**: the heavier outline holds up at
the 0.56 scale used on the 466 px panel where B's thin outline dissolves, the
colour matches the game's warm room, and slightly enlarged eyes and bulb read
best as friendly and unmistakably Bulbasaur.

## Format (TPK3)

Documented at the top of `premium.h`. Per clip: a shared 256-entry RGB565
palette with alpha (195 opaque shades ordered as a nearest-neighbour chain, plus
5 edge hues × 12 alpha levels for anti-aliasing and soft shadows), one tight
bounding box per clip, deduplicated images, and a frame table. Images are
op-coded (clear, keep, fill, literal, left/up predicted 4-bit steps, copy-above)
with delta images against the previous image; the encoder is closed-loop and
only merges opaque pixels the RGB565 panel cannot tell apart (±1/±2/±1 steps),
so silhouettes, edges and shadows stay exact. Only one image is ever held
decoded (the largest clip's `w*h` bytes); playback decodes at most the
distance to the nearest key image. The file carries an FNV-1a checksum and
the loader decodes every image once, so a truncated, bit-flipped or
inconsistent file is refused up front and the ordinary sprite is used.

## Library (39 clips, 475 frames)

B1 idle, deep breath, weight shift, relaxed rest · B2 welcome home, nod, happy,
curious glance, look around, sniff, nuzzle, enjoy petting, celebratory bounce ·
B3 walk, walk start/stop, turn, playful hop · B4 hungry, eating (a vine lifts a
berry), drinking, bathing, shake off, dry shake (the dirty cue), content ·
B5 sleepy, yawn, stretch, settle down, sleeping, wake up · B6 battle ready, vine
whip, leaf burst, take damage, victory, calm defeat (plus home-scale victory and
defeat for the return from a battle). Timings are per frame, not a fixed rate.

## How it is wired

The Living Companion still decides *what* happens (idle beats, needs, greetings,
reactions) in PMD terms and the PMD pack stays loaded. `premium::gestureFor`,
`reactionFor` and `Director` translate those decisions into the richer clips and
add the transitions the pixel sprite never had (settle/wake, turn, step off/stop,
shake after the bath). If the pack is absent, damaged, out of memory, or the
creature is shiny or another species, the previous drawing path runs unchanged.
Premium art is drawn in normal colours only; it follows the room's day/night.

See STATUS.md for measured sizes and the verification record, and the review
package for the animation catalogue.
