#!/bin/bash
# Packages a playable Living Companion build: the SDL emulator, the sprite pack,
# and one-command launchers that start Bulbasaur in the state under review.
#
#   bash tools/emu/clips/playable.sh <out-dir>
#   <out-dir>/play.sh [calm|hungry|sleepy|dirty|away] [emulator args, e.g. --fast 30]
#
# Needs SDL2 and the local sprite fixture (tools/sdcard/mons, not tracked). The
# bundle holds restricted artwork: keep it in ignored local-only storage.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
EMU="$(cd "$HERE/.." && pwd)"
ROOT="$(cd "$EMU/../.." && pwd)"
OUT="${1:?usage: playable.sh <out-dir>}"
mkdir -p "$OUT"
bash "$EMU/build.sh" >/dev/null
g++ -std=c++17 -O1 -w -DTAMAPOKE_EMULATOR -I"$EMU" -I"$ROOT" -DSPRITE_DIR="\"$ROOT/tools/sdcard/mons\"" \
  -o "$OUT/companion_clips" "$HERE/companion_clips.cpp" \
  "$EMU/sketch.cpp" "$ROOT/paint_game.cpp" "$EMU/host_impl.cpp" "$EMU/font.cpp" "$EMU/clock.cpp" \
  "$ROOT/gbsynth.cpp" "$ROOT/pet.cpp" "$ROOT/i18n.cpp" "$ROOT/party.cpp" "$ROOT/battle.cpp" "$ROOT/link.cpp" "$ROOT/save.cpp" "$ROOT/chess.cpp"
cp "$EMU/tamapoke-emu" "$OUT/tamapoke-emu"
rm -rf "$OUT/mons"; cp -r "$ROOT/tools/sdcard/mons" "$OUT/mons"
cat > "$OUT/play.sh" <<'EOF'
#!/bin/bash
# play.sh [calm|hungry|sleepy|dirty|away] [--fast N | other emulator args]
cd "$(dirname "$0")"
state="${1:-calm}"; [ $# -gt 0 ] && shift
rm -f session.nvs tamapoke.nvs
./companion_clips seed "$state" session.nvs >/dev/null 2>&1
echo "Starting Bulbasaur (Lv8) in state: $state   [close the window to quit; nothing is kept]"
exec ./tamapoke-emu --scale 1 --save session.nvs --sprites ./mons "$@"
EOF
chmod +x "$OUT/play.sh"
echo "playable build: $OUT/play.sh"
