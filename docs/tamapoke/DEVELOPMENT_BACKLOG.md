# Development backlog

This backlog records follow-up work. It is not approval to publish, spend money, flash hardware, print an enclosure, connect a battery, or perform physical tests.

## Completed on the local integration branch

- Selected PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3` as the full-game base; kept PR #8 and the local Paint build-fix separate.
- Integrated approved Paint V4 into the existing menu and firmware. Preserved the complete existing pet/game behavior, approved circular canvas, 22-color quick palette, curved controls, and Clear/Home confirmations.
- Kept Paint persistence in its separate SD file; verified no pet NVS change in host tests.
- Ran the complete WSL2 SDL/native suite from a clean archive: 47 suites passed, 0 failed. Restored 1,580 generated sprite fixtures locally; 790 species sprites loaded, while 19 source-pack sprites remain absent.
- Built the SDL2 emulator and generated local-only Paint frames for the main view, palette, Clear prompt, and Home prompt.
- The exact ESP32-S3 firmware compile also passed with warnings enabled; see [verification status](VERIFICATION_STATUS.md).

## P0 — Preserve safety, data, and publication boundaries

1. Keep the battery disconnected until the exact pack/charger data and qualified electrical review resolve the recorded 4.221 V calculation versus the seller's 4.2 V limit.
2. Preserve public `main`, PR #6, PR #8, and the local Paint Arduino build-fix branch independently. Keep the new integration branch local until the exact-branch synchronization gate is satisfied.
3. Keep Paint storage separate from pet NVS and preserve existing NVS/SD contents in any later device work.
4. Keep family records, restricted artwork, recovery contents, and assets without verified distribution rights under ignored `local-only/`; do not publish generated sprites or review images.
5. No Actions, automatic merges, flashing, paid services, purchases, or physical testing without explicit authorization.

## P1 — Review and finish software/device handoff

1. Review the local Paint V4 captures and the candidate branch; current images are in ignored `local-only/review/`.
2. Resolve any owner-approved Paint review findings before treating the activity as ready for the device checklist.
3. After applicable approval, run the exact firmware on the confirmed Waveshare revision and verify touch geometry, first-touch wake, 22 palette colors, tool/size/undo, both Clear decisions, Home Stay/Exit, SD save/reload, missing/corrupt data, and unchanged pet NVS.
4. Re-run host tests only when code or fixture inputs change; keep software, board, and physical acceptance evidence distinct.

## P2 — Art and attribution

1. Trace sprite packs and embedded art arrays to per-file source and attribution; keep non-commercial restrictions visible.
2. Review the 19 source-pack gaps and confirm animation coverage by species/action before selecting any fallback or replacement.
3. Review candidate backgrounds, including the requested fishing scene, without treating previews as integrated firmware.
4. Review rights before distributing artwork, game screenshots, or derived art.

## P3 — Hardware identity and mechanical fit

1. Confirm actual Waveshare SKU/revision, speaker model/lead, connectors, fasteners, and display.
2. Measure plug rise and lead bend from known datums; reconcile later observations with R6's header-top model datum.
3. Confirm M2 thread depth, M2/M3 fasteners, insert dimensions, and PETG pilot/clearance assumptions.
4. Recover or regenerate the fit-coupon STL and review print orientation/profile only after applicable approval.
5. Revise speaker retention and battery cradle only from verified measurements.

## P4 — Physical/device evidence and release

1. After required approval, conduct any USB-only PETG fit work with the battery disconnected.
2. Complete the device checklist on the exact board and firmware; record save recovery, SD state, touch, audio, buttons, restart, temperature, and service behavior.
3. Obtain qualified review and evidence for applicable child-safety hazards before any child-use decision.
4. Complete per-asset license/attribution review before redistributing art or derived enclosure models.

## Hard gates

- Exact battery identity/charge behavior and qualified electrical review.
- Confirmed Waveshare revision, reconciled R6 connector datum, and physical fit evidence.
- Board verification of Paint touch, persistence, and save isolation.
- Art rights and species/action coverage.
- Qualified child-safety review and completed device checklist.