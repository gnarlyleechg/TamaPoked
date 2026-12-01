# Premium character artwork (A3) — Bulbasaur and the Kanto starters

A smooth, anti-aliased character drawn natively over the room, with its own
animation library, replacing the pixel sprite for one species. Everything here is
**software-verified only**; nothing was run on hardware.

## What ships in the repository, and what does not

| In Git | Local only (ignored) |
|---|---|
| `premium.h` — TPK3 format, decoder, alpha blitter, transition director | `tools/sdcard/mons/q001.bin` … `q009.bin` — one pack per starter |
| `tools/premium/pack_tpk3.py`, `svgrender.py` — generic packer and SVG renderer | `local-only/premium-bulbasaur/` — the vector rig, animation keyframes, renders and review media |
| | `Development/TamaPoke-PrivateArt/premium-kanto/` (private local repo, outside every worktree since 2026-12-01) — the creature kit, shared animation library and one module per species |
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

## A3.1 — artistic refinement of the master Bulbasaur

The A3 art (tag `a3-premium-bulbasaur`, commit `682b1bf`) was accepted as engineering but not
as the production standard. A critical look at it at 3x showed exactly what the review said:
a squashed-oval head, generic round eyes, geometric ovals for markings, pillar legs, a flat
leaf-like bulb with three creases, one outline weight everywhere. Nudging those shapes would
have been minor geometric adjustment, so the *drawing layer* was rebuilt while keeping the
`Pose` / `svg()` interface, the 39 clip ids, TPK3 and the renderer untouched.

What changed in the drawing (all of it in `rig.py` + the new `brush.py`, local-only):

- **Brush outlines.** Every contour is a bezier path rendered as a true variable-width ring:
  thinner toward the light, heavier in shadow, a hand-drawn wobble, and fading to nothing where
  a part grows out of another (legs from the body, the haunch from the back). Creases, lids and
  mouth lines are tapered strokes.
- **Anatomy.** A flatter, wider head with a brow plane, cheeks, a muzzle and a jaw; canonical
  slanted almond eyes (outer corner raised, heavy upper lid, no lashes); irregular seeded skin
  markings of varied size; thicker legs that blend into the body; a rounded lobed bulb with a
  tip cap, creases that fan out, base folds and faint veins.
- **Shading.** Gradients, reflected light along the shadow edge, core shadows, brow and jaw
  shadows, highlights, a lighter belly, tint in the shadows.
- **Floor contact.** A wide soft shadow, a tight dark one under the body and a small dark pad
  under each foot that lightens as the foot lifts.
- **New pose controls**: `lie` (a real lying posture), `face_turn` (the face turns within the
  head), `xscale` (the body pivots).

Candidates (same anatomy, three design directions), compared enlarged and at game scale in the
room: **K1** canon anime — slanted almond eyes, strong brush variation; **K2** soft painterly —
bigger rounder eyes, thin colored outline; **K3** sturdy game-art — heavy outline, small fierce
eyes, chunkier legs. **K1 was selected**: the most canonical eyes and brow, the best outline
modulation, and it stays crisp against the busy room at 466 px where K2's thin outline softens;
K3 reads sharpest but the small angry eyes and heavy head are less friendly for a child.

Animation work: the sleeping posture (belly down, paws forward, head resting on them; the
standing legs fold flat into the floor as it lies down); a real gait (planted feet travel back
at exactly the ground speed and the firmware now takes the walk pace from the premium clip, so
there is no skating, and the body holds still through turns, starts and stops); a turn where the
head leads, the body pivots with a squash and the facing flips at the narrowest point; larger,
more expressive glances and a look-around; the eating vine, which grows from the base of the
bulb over the shoulder to the berry.

Firmware polish: the day-time name and status text have a dark edge so they read against the
painted room; the bath's opaque foam blobs are replaced, when the premium character is on
screen, by small see-through bubbles (the creature stays visible).

## A3.2 — the Kanto starter families

The approved A3.1 Bulbasaur (`2d88ac9`) is the production standard and is unchanged. The other eight
starters are drawn to the same standard with a reusable kit instead of eight one-off rigs:

- `local-only/premium-kanto/kit.py` — the A3.1 drawing vocabulary made generic: brush outlines, form
  shading with reflected light, almond/round eyes with lids, mouths (smile, grin, roar...), blush,
  claws, a loop-safe flickering flame, water jets, bubbles, drops, slashes, berries and floor shadows.
- `animlib.py` — the 39-clip library (same clip ids as Bulbasaur) generated from per-species knobs:
  quadruped or biped gait (planted feet, no skating), tempo, stride, hop height, resting and lying
  poses, eating with a vine or with the hands, bath props, battle stance, attack and special keys,
  victory. `animcore.py` samples keyframes and gives every clip a loop position so secondary motion
  (flames, ears, fluffy tails, wings) loops seamlessly.
- `biped.py` — the shared two-legged assembly for the fire and water families (limbs about their
  joints, held berry/cup, tail, back and front layers, the lying-down pose, fire breath, impact).
- One module per species: `ivysaur.py`, `venusaur.py`, `charmander.py`, `charmeleon.py`,
  `charizard.py`, `squirtle.py`, `wartortle.py`, `blastoise.py`. `buildsp.py <species> master | grid |
  pack | preview` renders, reviews and packs; `krecord.sh <dex...>` records the in-game review.

Per-species direction, as built: Ivysaur — the bud opening on a short stalk among four broad leaves
that sway with its breathing; Venusaur — a heavy low body, a large five-petal flower over draping
fronds, slower tempo, Solar Beam; Charmander — round head and short snout, a tail flame that flares
with mood and burns low and safely behind it when it sleeps, Scratch and Ember; Charmeleon — taller,
crimson, the swept-back horn, a knowing smirk, Slash and Flamethrower; Charizard — folded wings and a
grounded stance at home, wings half-raised in battle, an airborne Wing Attack, Flamethrower, a
wings-wide victory and sleep with a wing folded over its back. Squirtle — playful, big round head,
red-brown eyes, carapace with a cream rim, yellow plastron and a curly tail, Tackle and Water Gun; Wartortle —
periwinkle, feathery curled ears and a billowing white tail that sway with its breathing and head movement, two
small fangs, Bite and Water Pulse; Blastoise — heavy and slow, a big shell, cannons from the shell at the
shoulders (the near one clear of the face), Skull Bash and Hydro Pump from the cannon.

### Reconstruction after the 2026-12-01 worktree loss

At 09:22 on 2026-12-01 the `.codex` worktree that held the ignored `local-only/` art sources and the
restricted packs was emptied by something outside the session. Committed work (`ac1194f`) survived; no copy of
the A3.2 kit or species sources survived anywhere searched (session transcripts, Claude file history, temp and
task outputs, WSL, git objects, Downloads, Recycle Bin). The approved A3.1 Bulbasaur (source and pack,
SHA-256 `8bbc7fc7…`) was recovered exactly from its review ZIP. The kit and all eight other starters were
**redrawn**, not recovered, using the surviving in-game recordings and transparent renders as reference, so the
new packs are not byte-identical to the lost ones. Art now lives outside any worktree in the private local
repository `Development/TamaPoke-PrivateArt` (never pushed), with checkpoint backups under
`Development/TamaPoke-Backups` and a mirror on the WSL filesystem.

Reconstruction design notes: `quad.py` generalises the A3.1 Bulbasaur anatomy (the grass family shares it and
it is meant for future four-legged species); `biped.py` is the two-legged assembly with a two-segment shaded
limb, a ribbon tail, and a seated doze for sleep (the earlier belly-down lie looked unnatural on chibi
proportions); the arm convention is "positive raises the arm forward".

### Priority family 1 — Pichu, Pikachu, Raichu (`q172`, `q025`, `q026`)

Pikachu — energetic and affectionate, long black-tipped ears, red cheeks that spark when it is delighted, brown
back stripes and a bolt-shaped tail, Thunder Shock and Quick Attack. Pichu — tiny and bouncy, a big head, wide
black-edged ears, a dark collar, a short kinked tail, a small fizzing Thunder Shock. Raichu — orange with a cream
belly, brown-tipped ears with yellow curls, yellow cheeks and a long thin tail ending in a bolt, Thunderbolt.
Shared effects: `elecfx.py`. Evolution requirements are unchanged.

Runtime changes (all in Git, no format change): the reserved TPK3 header field now carries each
species' walk stride; the loader measures each pack's floor band from its home clips so every
character stays inside the circle, off the side buttons and below the name/status text; evolution
captures the old form's premium silhouette before its pack is released (one pack resident at a
time), flashes between the two premium outlines, then loads the new form's pack and plays a short
celebration; a director priming bug that could swallow that celebration was fixed.

Rejected or reworked during review (recorded so they are not repeated): a frog-like first Charmander
head (no muzzle, both eyes frontal) and slab limbs; a squashed "melting" lie-down transition; claw
slashes on Squirtle's Tackle; sawtooth paddle ears and tail on Wartortle; a chimney-like single
cannon and a floating head on Blastoise; a 3.44 MB Charizard pack whose victory wings reached into the
header text (home scale reduced, a smaller home celebration, wings only fully spread in battle).
