# Development backlog

This backlog records follow-up work; it is not approval to change product behavior, spend money, publish, print, flash, connect a battery, or perform physical tests. Migration is the only work completed in this task.

## P0 — Preserve safety and data boundaries

1. Keep the battery disconnected until exact pack/charger data and qualified electrical review resolve the 4.221 V calculation versus the recorded 4.2 V seller limit.
2. Preserve current public `main`, the PR #6 and PR #8 drafts, and the local Paint Arduino build-fix branch separately. Do not overlay archived source subsets.
3. Keep Paint storage separate from pet NVS and preserve existing SD/save contents during future tests.

## P1 — Reconcile software candidates and Paint

1. Compare PR #6, PR #8, and the existing local Paint build-fix branch against current `main`; choose and document an integration base before changing source.
2. Resolve the standalone Paint exit contract in the firmware integration: its HTML demo signals an embedding page or uses browser history, while the game integration must return to the game home after confirmation.
3. Run the repository's existing SDL2/native tests on the selected source revision. Provide the generated sprite fixtures needed for `sprite_test` without publishing or replacing licensed art.
4. Verify all Paint controls, the 22-color palette, clear/home cancel paths, persistence, invalid data, missing SD, and wake-on-first-tap.
5. Review Easy mode balance and confirm mini-game coverage for the selected firmware revision.

## P2 — Art and attribution

1. Trace sprite packs and embedded art arrays to per-file source and attribution; keep non-commercial restrictions visible.
2. Verify animation coverage by species and action, including the historical 19 missing frames, before choosing any fallback or replacement.
3. Select and review background assets, including the requested fishing scene, without treating previews as integrated firmware.
4. Review licenses and audience before sharing any game screenshots, art packs, or derived art.

## P3 — Hardware identity and mechanical fit

1. Confirm actual Waveshare SKU/revision, board documentation, speaker model/lead, connectors, and USB-C access.
2. Measure plug rise and lead bend from known datums and reconcile the later observations with R6's header-top model datum.
3. Confirm M2 thread depth, M2/M3 fasteners, insert dimensions, and PETG pilot/clearance behavior.
4. Recover or regenerate the missing fit-coupon STL; validate print orientation/profile before relying on the case.
5. Revise speaker retention and battery cradle only after verified component measurements; use an inert battery surrogate.

## P4 — Physical/device evidence and release

1. After required approval, perform USB-only enclosure fit work with the battery disconnected.
2. Complete the device checklist on the exact board and firmware; record saves, SD state, touch, audio, buttons, controls, and restart behavior.
3. Obtain qualified review and evidence for applicable child-safety hazards before any child-use decision.
4. Complete a per-asset license/attribution review before redistributing artwork, screenshots, or derived enclosure models.

## Hard gates

- Battery identity/charge behavior and qualified electrical review.
- R6 connector datum conflict and physical fit.
- Paint firmware integration and board verification.
- Art rights and species/action coverage.
- Qualified child-safety review and completed device checklist.
