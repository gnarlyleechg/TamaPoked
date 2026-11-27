# Paint activity specification

## Approved reference and integration status

The latest approved standalone screen is `Paint_Activity_Quick_Palette.html`, recovery version 4. The source and reference art remain under Git-ignored `local-only/`. The full Creative Corner from the separate TamaPup project is out of scope.

A firmware implementation is integrated into the local PR #6-based candidate on `codex/tamapoke-paint-integration-2026-11-27`. It remains unpublished and has not been exercised on a physical board.

## Layout and controls

- Target the existing 466 × 466 round Waveshare display.
- Keep a large circular drawing area centered near `(233, 228)`, radius near 160 px. Clip strokes and touch input to the circle.
- Keep a compact Color control and Home control at the top, brush-size controls near the lower canvas edge, and seven drawing/action controls following the round screen's bottom curve.
- The V4 quick palette has 22 colors, shown in this order:
  `#ef5b89`, `#ff884d`, `#ffd45a`, `#58bf82`, `#35b7b1`, `#4d93e6`, `#9064d7`, `#d56bb8`, `#433649`, `#ffffff`, `#ffd1dc`, `#e83e5b`, `#ffb38a`, `#e2a400`, `#a6d84a`, `#28724b`, `#83d8ff`, `#254c8c`, `#b69aff`, `#8b5a3c`, `#a6a1ad`, `#19151f`.
- Preserve Pencil, Marker, Brush, Eraser, Undo, Clear and Save controls.
- Do not show a title, product logo, static family names, or unrelated branding on the Paint screen. Preserve the existing editable pet/trainer naming mechanics elsewhere in the game.

## Required behavior

| Action | Required result |
|---|---|
| Choose Color | Open the 22-color quick palette; selecting a swatch applies that color and closes the palette. |
| Draw | Accept strokes only within the circular drawing area. |
| Change size | Increase/decrease brush size within the existing limits. |
| Choose a tool | Select pencil, marker, brush, or eraser. |
| Undo | Restore the previous supported stroke state. |
| Clear | First ask Cancel/Continue, then Keep It/Clear Now. Cancellation at either step preserves the drawing and saved file; only Clear Now removes them. |
| Save | Persist Paint data separately from pet NVS. Missing SD must fail safely. |
| Home/exit | Ask Stay/Exit. Stay keeps the player in Paint; Exit returns to the game and preserves the drawing. |

## Firmware implementation boundaries

- Paint is reachable from the existing game menu and uses the existing 466 × 466 framebuffer.
- Save data uses the Paint-only SD file `/pawpaint.bin` on device and `pawpaint.bin` in the emulator working directory. It does not change the pet NVS layout or namespace.
- Keep the atomic temporary-file/rename save path, size limits, and input validation. Unsupported, corrupt or truncated Paint data is rejected safely.
- Paint input must not directly change pet care, progression, or the pet save state. The ordinary pet clock/care update continues while the activity is open.
- Existing palette, circle-boundary, save/reload, clear/home confirmation, no-SD, wake, and NVS-isolation behavior has firmware-driven host regression coverage.

## Verification boundary

The current software candidate has WSL2 native emulator evidence and local framebuffer captures for the main Paint view, expanded palette, first Clear confirmation, and Home confirmation. See [verification status](VERIFICATION_STATUS.md). Captures and generated sprites stay Git-ignored and local.

A passing host suite or ESP32 source compile does not establish board behavior. Device acceptance remains open for physical touch, actual SD behavior, power, battery, enclosure fit, child use, and safety review.

## Device acceptance coverage

- Exercise all colors and drawing tools across the full canvas.
- Verify controls do not overlap drawing or trigger adjacent actions.
- Verify Clear cancellation preserves the drawing and final Clear removes it.
- Verify Home cancellation stays in Paint and confirmed Exit returns to the game.
- Save, leave, reopen, and restart; verify Paint data stays separate from the pet save.
- Test missing/corrupt Paint data and missing SD without changing pet progress.
- Verify the first tap after wake does not also draw or activate a control.