# Paint V4 integration specification

## Scope and integration base

Integrate the approved quick-palette Paint activity into the complete firmware candidate from PR #6 (`7d904449cd186eedaabe51a8157b24186747e6d3`, v3.24). Preserve PR #6 game behavior, saves, assets and engineering decisions. Use PR #8 only as a reference for its unfinished Paint implementation and use the local Paint build-fix as a compile-safety reference; do not merge either older source branch wholesale.

This is a Paint integration task only. No other game mechanics, pet art, animation, balance, or progression changes are in scope.

## Approved screen and behavior

- Target the existing 466 × 466 round Waveshare display.
- Keep a large, true circular drawing region centered near `(233, 228)` with a radius near 160 px. Drawing touch, stored strokes and stroke rendering must remain inside the circle.
- Keep a compact Color control and visible Home control at the top, brush-size controls near the lower canvas edge, and seven drawing/action controls following the round screen's bottom curve.
- The quick palette must include these 22 V4 colors, in order: `#ef5b89`, `#ff884d`, `#ffd45a`, `#58bf82`, `#35b7b1`, `#4d93e6`, `#9064d7`, `#d56bb8`, `#433649`, `#ffffff`, `#ffd1dc`, `#e83e5b`, `#ffb38a`, `#e2a400`, `#a6d84a`, `#28724b`, `#83d8ff`, `#254c8c`, `#b69aff`, `#8b5a3c`, `#a6a1ad`, `#19151f`.
- Preserve Pencil, Marker, Brush, Eraser, Undo, Clear and Save controls. Do not add a heading, product logo, static family names, or unrelated branding to the Paint screen or elsewhere in the game interface. Preserve the existing editable pet/trainer naming mechanics.
- Clear uses two deliberate steps: Cancel/Continue, followed by Keep It/Clear Now. A cancel at either step preserves the drawing; only Clear Now removes it.
- Home opens a Stay/Exit confirmation. Stay remains in Paint. Exit returns to the game and preserves the current drawing.
- Paint actions must not directly mutate pet care, progression, or pet NVS. The existing pet clock/care update continues normally while Paint is open.

## Storage and failure handling

- Persist Paint strokes in the Paint-only SD file (`/pawpaint.bin` on device; `pawpaint.bin` in the emulator working directory), separate from pet NVS.
- Keep the atomic temporary-file/rename save path, size limits, and input validation. Invalid, truncated or unsupported Paint data is ignored safely. Missing SD must show a save error and must not damage pet progress. Verify that only the final Clear Now action removes the persisted file.
- Keep generated sprite fixtures and Paint review screenshots local and ignored; do not add new artwork or bundle contents.

## Acceptance evidence

1. The selected clean-archive WSL2 SDL/native run passes all 47 suites, including Paint, generated-sprite, and screen-flush coverage.
2. New firmware-driven Paint tests cover menu entry, circular touch clipping, all 22 ordered palette colors, tool/size/undo actions, both clear steps and cancellation paths, Stay/Exit behavior, persistence/reload, corrupt/truncated data, missing-SD save failure, first-touch-after-wake, and separation from pet save state.
3. The SDL2 emulator builds and produces reviewable Paint frames for the main view, expanded palette, Clear prompt, and Home prompt. An interactive SDL window is available when WSLg/display support exists; this WSL session has no display variables.
4. The exact ESP32-S3 build target and dependency versions from `.github/workflows/build-firmware.yml` compile locally; this does not run GitHub Actions, flash hardware, or validate physical behavior.
5. Documentation records the selected base, accepted decisions, evidence, remaining physical gates, and the next engineering task.

Physical fit, touch feel, audio, SD hardware behavior, battery safety, child use and enclosure acceptance remain unverified by software work.
## Closeout evidence

- Clean-archive WSL2 host suite: 47 passed, 0 failed; Paint-focused suite: 1 passed, 0 failed.
- SDL2 emulator build succeeded. The main, palette, Clear, and Home Paint frames are available only in ignored local-only storage because this WSL session has no display variables.
- The ESP32-S3 compile with the exact FQBN and pinned versions passed with 106 warning lines and 0 errors. No board was flashed or operated.
- The integration branch remains LOCAL ONLY; private recovery and unverified artwork remain local.