#!/bin/bash
# Records the Living Companion review clips from the real sketch.
#   bash tools/emu/clips/record.sh <out-dir>
# Needs the sprite fixture (tools/sdcard/mons) and a python with Pillow
# (PYTHON=... overrides). Output belongs in ignored local-only storage: the clips
# contain restricted artwork and must not be committed or published.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
EMU="$(cd "$HERE/.." && pwd)"
ROOT="$(cd "$EMU/../.." && pwd)"
OUT="${1:?usage: record.sh <out-dir>}"
PY="${PYTHON:-python3}"
mkdir -p "$OUT"
bash "$EMU/build.sh" >/dev/null          # regenerates sketch.cpp from TamaPoke.ino
g++ -std=c++17 -O1 -w -DTAMAPOKE_EMULATOR -I"$EMU" -I"$ROOT" -DSPRITE_DIR="\"$ROOT/tools/sdcard/mons\"" \
  -o "$OUT/companion_clips" "$HERE/companion_clips.cpp" \
  "$EMU/sketch.cpp" "$ROOT/paint_game.cpp" "$EMU/host_impl.cpp" "$EMU/font.cpp" "$EMU/clock.cpp" \
  "$ROOT/gbsynth.cpp" "$ROOT/pet.cpp" "$ROOT/i18n.cpp" "$ROOT/party.cpp" "$ROOT/battle.cpp" "$ROOT/link.cpp" "$ROOT/save.cpp" "$ROOT/chess.cpp"
cd "$OUT"
# name  fps  frames-before-event  frames-after-event  label
clip() {
  local name=$1 fps=$2 pre=$3 post=$4 label=$5 ev a b
  rm -f tamapoke.nvs
  ev=$(./companion_clips "$name" find | tail -1 | awk '{print $1}')
  if [ "$ev" -lt 0 ]; then echo "no event in $name" >&2; return 1; fi
  a=$((ev - pre)); [ $a -lt 0 ] && a=0; b=$((ev + post))
  rm -f tamapoke.nvs
  ./companion_clips "$name" rec $a $b $fps "$name.rgb"
  "$PY" "$HERE/make_gifs.py" "$name.rgb" "$name.gif" $fps "$label" 320
  rm -f "$name.rgb"
}
# the idle clip is the whole 30 s
rm -f tamapoke.nvs; ./companion_clips idle rec 0 450 15 idle.rgb; "$PY" "$HERE/make_gifs.py" idle.rgb idle.gif 15 "1 idle" 300; rm -f idle.rgb
clip greeting   15 5  70 "2 welcome home"
clip petting    15 5  110 "3 petting"
clip hungry     15 20 100 "4 hungry"
clip sleepy     15 45 80 "5 sleepy"
clip dirty      15 20 60 "5b dirty"
clip return_win  15 22 75 "6 back from a win"
clip return_loss 15 22 75 "6 back from a loss"
rm -f tamapoke.nvs; ./companion_clips seed awayhost away.nvs >/dev/null 2>&1
SEED=away.nvs clip bootaway 15 0 75 "2b power-on after 2 h"
ls -la "$OUT"/*.gif
