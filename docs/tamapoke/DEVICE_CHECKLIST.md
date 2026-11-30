# Device checklist

Software Paint coverage and a target compile are complete on the local candidate; no device checklist item is checked. Fill in the exact board revision, firmware commit, test date, tester, SD-card state, and save backup before any future device test.

## Before power or data changes

- [ ] Confirm the delivered Waveshare board SKU and revision.
- [ ] Keep the battery disconnected; verify the USB-only configuration.
- [ ] Back up pet NVS/save data and SD contents before firmware or file changes.
- [ ] Record the firmware SHA, SD state, and test conditions.
- [ ] Verify that no CAD, battery, or safety assumption is being treated as a physical test.

## Display

- [ ] Record the display/board revision, firmware SHA, resolution, and test setup.
- [ ] Check the complete round image for clipped content, color/render errors, flicker, and brightness range.
- [ ] Check display sleep, wake, and first-frame behavior without treating emulator timing as physical evidence.

## Touch and main game

- [ ] Verify wake-on-first-tap does not also activate a control.
- [ ] Check calibration, round-edge hit areas, taps, drags, and swipes across the screen.
- [ ] Exercise home/menu/settings, care, sleep, play, and battle controls.
- [ ] Check text legibility, touch-target reach, brightness, and save/restart behavior.
- [ ] Exercise each included activity, shop/item path, and supported progression path for the selected firmware revision.
- [ ] Confirm existing saves survive update, backup, restore, and restart.

## Paint integration

- [ ] Open Paint from the game and confirm all 22 colors.
- [ ] Draw across the full circle and verify no control overlaps drawing.
- [ ] Exercise each tool, size adjustment, undo, and save.
- [ ] Cancel Clear and confirm the drawing remains; confirm Clear and verify only Paint data is removed.
- [ ] Cancel Home and remain in Paint; confirm Home and return to the game screen.
- [ ] Save, leave, reopen, and restart; confirm Paint data stays separate from pet NVS.
- [ ] Test missing/corrupt SD or Paint data without harming pet progress.
- [ ] Confirm no children's names or unnecessary branding appear in Paint.

## SD storage and audio

- [ ] Record card identity, filesystem state, and a backup before the test.
- [ ] Verify card initialization, sprite/thumbnail reads, save writes, and recovery after a restart.
- [ ] Confirm missing or corrupt files fail safely and do not alter existing pet progress.
- [ ] Verify care/activity sound cues, music, volume settings, speaker path, and restart behavior.

## Physical enclosure

- [ ] Compare the actual board, mated plugs, speaker, USB-C plug, card, actuator, and fasteners to the design.
- [ ] Reconcile the approximately 6 mm plug and 9 mm relaxed lead observations with the R6 datum.
- [ ] Recover or regenerate the fit coupon; do not treat model hole sizes as fit acceptance.
- [ ] After applicable approval, dry-fit a USB-only case with the battery disconnected.
- [ ] Check glass support, ports, controls, seams, leads, speaker retention, screw engagement, and service access.
- [ ] Complete qualified retention, edge, access, drop, and snag checks; record evidence and limitations.

No device or physical checklist item has been completed by this software review. Any future enclosure fit step remains approval-gated and USB-only with the battery disconnected.

## Living Companion V1 (Bulbasaur) — physical checks, all still open

- [ ] On the real AMOLED, watch several minutes of idle: motion reads as relaxed and alive, not twitchy; nothing touches the round bezel.
- [ ] Welcome-home greeting after a real 30+ minute absence, and after a power-off of the same length; confirm a screen wake or menu visit does not greet.
- [ ] A pat gives one clear affectionate reaction with the purr at a comfortable level; rapid tapping does not stutter or repeat the sound.
- [ ] Hungry, sleepy and dirty cues are noticed by a child without being alarming; confirm none of them looks distressed.
- [ ] Mute and sleep: with sound off nothing plays; a sleeping creature is never woken or greeted.
- [ ] Return from a battle, training and a mini-game reacts once, briefly, and calmly after a loss.
- [ ] Measure battery/CPU draw during idle behaviour (expected unchanged; not measured).
- [ ] Confirm existing saves load unchanged and a neglected creature is never lost.

## Battery and child-use gate

- [ ] Identify exact pack model, chemistry, protection, connector, polarity, and authoritative charge limits.
- [ ] Verify AXP2101 reset/run settings against those limits and resolve the recorded 4.221 V vs. 4.2 V discrepancy.
- [ ] Verify the exact board's RP4 thermistor wiring and thermal relationship to the pack; verify whether the pinned XPowersLib initialization disables charger temperature monitoring and define a qualified safe configuration.
- [ ] Obtain independent qualified electrical review before connecting or charging a pack.
- [ ] Define and complete qualified temperature, sound, retention, small-part, access, drop, and abuse checks.
- [ ] Obtain the applicable safety and owner approval before child use.
