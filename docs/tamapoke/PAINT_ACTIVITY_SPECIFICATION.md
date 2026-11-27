# Paint activity specification

## Approved reference

The latest approved standalone screen is `Paint_Activity_Quick_Palette.html`, recovery version 4. It and its screenshot reference are preserved in the Git-ignored local recovery area. The older standalone playtest is historical and is not the current approved screen.

This is an approved HTML design reference, not integrated firmware and not a device-tested feature.

## Layout and controls

- A large circular canvas takes priority and uses most of the screen.
- One compact **Color** button opens the quick palette.
- The palette contains 22 color choices. Selecting a color closes the palette and returns to drawing.
- Brush-size controls sit near the lower edge of the canvas.
- Drawing tools, undo, clear, and save follow the curved bottom of the round frame, outside the canvas.
- Keep unnecessary branding and children's names off the screen.
- A home/exit control is visible, with a confirmation before leaving.

The supplied screenshot visually confirms the circular canvas, compact Color control, size controls, and curved row of seven bottom controls.

## Required behavior

| Action | Required result |
|---|---|
| Choose Color | Open a quick palette with 22 swatches; apply the choice and close the palette. |
| Draw | Accept touch/pointer strokes in the drawing area. |
| Change size | Increase or decrease the brush size within the prototype's limits. |
| Choose a tool | Select pencil, marker, brush, or eraser. |
| Undo | Restore the previous supported stroke state. |
| Clear | Ask before clearing. Cancel/Keep preserves the drawing; only the final clear action removes it. |
| Save | Save in browser storage or export a PNG when browser storage is unavailable. |
| Home/exit | Ask before leaving. Stay preserves the current view; Exit returns to the main screen in the integrated experience. |

## Implementation and verification boundary

The HTML currently uses browser `localStorage` and PNG export. PR #8 proposes `/pawpaint.bin` on the SD card, separate from pet NVS. That firmware proposal is a draft and has not been tested for persistence, invalid data, missing SD, or data separation on hardware.

In the standalone HTML, confirmed Exit posts `paintActivityExit` to a parent page when embedded. Otherwise it navigates back when browser history is available, then asks the user to use browser Back. The standalone file does not contain the game home screen, so it cannot itself demonstrate integrated return-to-game behavior.

Migration inspection counted 22 swatches and found markup/handlers for clear and exit dialogs, save, tools, undo, and brush size; the screenshot matches the approved layout and the HTML contains no children's names. Browser execution was blocked because the browser policy rejects `file:` URLs. These are static-source and visual checks only; dynamic interactions, storage, and touch behavior remain unverified.

## Device acceptance coverage

- Exercise all colors and drawing tools across the full canvas.
- Verify controls do not overlap drawing or trigger adjacent actions.
- Verify Clear cancellation preserves the drawing and final Clear removes it.
- Verify Home cancellation stays in Paint and confirmed Exit returns to the game.
- Save, leave, reopen, and restart; verify Paint data stays separate from the pet save.
- Test missing/corrupt Paint data and missing SD without changing pet progress.
- Verify the first tap after wake does not also draw or activate a control.
