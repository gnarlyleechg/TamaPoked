# Device checklist

Software Paint coverage and a target compile are complete on the local candidate; no device checklist item is checked. Fill in the exact board revision, firmware commit, test date, tester, SD-card state, and save backup before any future device test.

## Before power or data changes

- [ ] Confirm the delivered Waveshare board SKU and revision.
- [ ] Keep the battery disconnected; verify the USB-only configuration.
- [ ] Back up pet NVS/save data and SD contents before firmware or file changes.
- [ ] Record the firmware SHA, SD state, and test conditions.
- [ ] Verify that no CAD, battery, or safety assumption is being treated as a physical test.

## Main game and touch

- [ ] Verify wake-on-first-tap does not also activate a control.
- [ ] Exercise home/menu/settings, swipes, care, sleep, play, and battle controls.
- [ ] Check text, touch targets, brightness, audio, and save/restart behavior.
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

## Physical enclosure

- [ ] Compare the actual board, mated plugs, speaker, USB-C plug, card, actuator, and fasteners to the design.
- [ ] Reconcile the approximately 6 mm plug and 9 mm relaxed lead observations with the R6 datum.
- [ ] Recover or regenerate the fit coupon; do not treat model hole sizes as fit acceptance.
- [ ] After applicable approval, dry-fit a USB-only case with the battery disconnected.
- [ ] Check glass support, ports, controls, seams, leads, speaker retention, screw engagement, and service access.
- [ ] Complete qualified retention, edge, access, drop, and snag checks; record evidence and limitations.

## Battery and child-use gate

- [ ] Identify exact pack model, chemistry, protection, connector, polarity, and authoritative charge limits.
- [ ] Verify AXP2101 reset/run settings against those limits and resolve the recorded 4.221 V vs. 4.2 V discrepancy.
- [ ] Obtain independent qualified electrical review before connecting or charging a pack.
- [ ] Define and complete qualified temperature, sound, retention, small-part, access, drop, and abuse checks.
- [ ] Obtain the applicable safety and owner approval before child use.
