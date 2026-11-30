# Development backlog

This backlog records follow-up work. It is not approval to publish, spend money, flash hardware, print an enclosure, connect a battery, or perform physical tests.

## Completed on the local integration branch

- Selected PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3` as the full-game base; kept PR #8 and the local Paint build-fix separate.
- Integrated approved Paint V4 into the existing menu and firmware. Preserved the complete existing pet/game behavior, approved circular canvas, 22-color quick palette, curved controls, and Clear/Home confirmations.
- Kept Paint persistence in its separate SD file; verified no pet NVS change in host tests.
- Restored credited #668 normal/shiny packs locally in addition to the earlier #741 assets; 17 normal species-pack gaps remain.
- Built and launched the current v3.24 SDL2 emulator with 809 thumbnails and an isolated save; generated local-only Paint frames for the main view, palette, Clear prompt, and Home prompt.
- Fixed the Battle/mess touch-target overlap, Paint outside-boundary stroke clipping, and Gym/Pokédex secondary-text contrast; added touch, Paint, and framebuffer regression coverage.
- Added a host regression around the real SD backup implementation for generation rotation, corrupt-newest fallback, short writes, rename failure, and managed-file deletion boundaries.
- Added Paint coverage for a long fast stroke between sparse touch samples, canvas clipping, and whole-stroke Undo.
- Added `nvs_write_test`: pet saves verify all Preferences write results, preserve pending state on failure, retry the first-run marker, and throttle retry attempts to one per minute. A failed field write followed by recovery persists the new value through reload.
- Ran the complete suite from Linux-native WSL2 storage: **50 suites passed, 0 failed**. Focused NVS regression: **1 passed, 0 failed**; focused Paint suite: **1 passed, 0 failed**.
- Fresh pinned ESP32-S3 compile exited 0: program use 1,868,723/3,145,728 bytes (59%), globals 82,108/327,680 bytes (25%), 56 dependency warnings and zero project-source warnings. Save-retry build log, app, merged image and hashes are in ignored `local-only/review-v324-paint-current/verification-20261128/`.

- Living Companion V1 (Bulbasaur) implemented and verified locally at `879c28e`: behaviour director, welcome-home greeting, calm need cues, petting and activity reactions; permanent runaway removed. Awaiting creative review; other archetypes, evolution inheritance and a yawn/glance/hop art pass are not started. See [LIVING_COMPANION_V1.md](LIVING_COMPANION_V1.md).

## Current local development candidate — verified, local only

- Owner authorization for local firmware/test edits and commits without a PR is recorded in `AGENTS.md`. No remote publication, Actions, merge, hardware, batteries, or spending are authorized.
- Implemented the Battle/mess hit exclusion and added a focused touch regression; implemented Paint edge clipping and added edge/no-bleed assertions; darkened secondary Gym and Pokédex text.
- Corrected confirmed format, dex sentinel, enum, volatile, deprecated SensorLib, unused-code, and bounded-format warnings.
- Current full native suite and pinned target compile are verified; exact evidence is in [verification status](VERIFICATION_STATUS.md). The emulator review package and restricted asset fixtures remain local-only.

## P0 — Preserve safety, data, and publication boundaries

1. Keep the battery disconnected until the exact pack/charger data and qualified electrical review resolve the recorded 4.221 V calculation versus the seller's 4.2 V limit.
2. Preserve public `main`, PR #6, PR #8, and the local Paint Arduino build-fix branch independently. Keep the new integration branch local until the exact-branch synchronization gate is satisfied.
3. Keep Paint storage separate from pet NVS and preserve existing NVS/SD contents in any later device work.
4. Keep family records, restricted artwork, recovery contents, and assets without verified distribution rights under ignored `local-only/`; do not publish generated sprites or review images.
5. No Actions, automatic merges, flashing, paid services, purchases, or physical testing without explicit authorization.

## P1 — Review and finish software/device handoff

1. Continue interactive v3.24 playthrough review and turn newly observed defects into focused regressions before changing working code.
2. On emulator, inspect the long-stroke regression at multiple brush sizes/tools and check Undo, Save, and reload for multi-segment strokes.
3. Keep the emulator and asset fixtures in ignored local review storage; do not place restricted images in public documentation or Git.
4. For any future device phase, use the checklist on the exact Waveshare board and firmware; verify touch, wake, SD, save recovery, audio, buttons, restart, and Paint persistence.
5. Re-run host tests after relevant source or fixture changes and rebuild the pinned target at software milestones; keep emulator, compile, board, and physical evidence distinct.

## P2 — Art and attribution

1. Trace sprite packs and embedded art arrays to per-file source and attribution; keep non-commercial restrictions visible.
2. Review the 17 remaining normal source-pack gaps and confirm animation coverage by species/action before selecting any fallback or replacement. #668 normal/shiny is recovered locally with its source records; no substitute is authorized.
3. Review candidate backgrounds, including the requested fishing scene, without treating previews as integrated firmware.
4. Review rights before distributing artwork, game screenshots, or derived art.

## P3 — Hardware identity and mechanical fit

1. Confirm actual Waveshare SKU/revision, speaker model/lead, connectors, fasteners, and display.
2. Measure plug rise and lead bend from known datums; reconcile later observations with R6's header-top model datum.
3. Confirm M2 thread depth, M2/M3 fasteners, insert dimensions, and PETG pilot/clearance assumptions.
4. Keep any fit-coupon print, slicer-profile review, and fit work approval-gated; keep enclosure source and exports in their dedicated restricted project rather than copying them into this public repository.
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
