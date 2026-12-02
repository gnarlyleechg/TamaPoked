# TamaPoke integration status

- Updated: 2026-11-28
- Synchronization: **LOCAL ONLY** — this integration branch was not published.

## Repository checkpoint

- Repository: gnarlyleechg/TamaPoked (public).
- Assignment-start checkout: branch `codex/tamapoke-v324-development-candidate-2026-11-27`, local HEAD `021a884da957fb2242df590ad4b6fe734da6ab65`.
- Resumed continuation assignment began on branch `codex/tamapoke-v324-development-candidate-2026-11-27`, local HEAD `d3b35cf4c3b1da94a93f84aa214e7077b59a8a10`. Latest firmware/test source commit is `4e80f59`; subsequent handoff and verification updates are also committed locally. The last confirmed read-only remote heads remain `kids-version` `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43` and `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`; a fresh read failed because GitHub DNS was unavailable. No remote write was attempted.
- Integration branch: codex/tamapoke-paint-integration-2026-11-27.
- Separate local review branch: `codex/tamapoke-v324-development-candidate-2026-11-27`, based on the same v3.24 source HEAD. Standing owner authorization permits local source edits and commits without a PR; the current candidate changes are committed locally. No remote actions are authorized.
- Selected full-game base: PR #6 at 7d904449cd186eedaabe51a8157b24186747e6d3.
- Paint source commit: d42284197145c7b475279746ddf52aad527b662b.
- Read-only remote `kids-version` SHA at start and closeout: `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43` (unchanged).
- Read-only public `main` SHA at start and closeout: `6cd04669572fb2980d8520a74ed7f5a4c86dbadb` (unchanged).
- PR #6, PR #8, and fix/paint-arduino-build-20261126 remain separate; PR #8 and the local Paint build-fix supplied Paint-only reference work and were not merged wholesale.
- Recovery ZIP remains intact under the existing ignored local-only area (SHA-256 33E7B9767D4198AEB9274A46CC7E00EA0EBD3F6CF95FD90427005BD9970A9724; 183 extracted files, 166 manifest data rows).
- No public branch was changed. No PR, push, Actions run, merge, or publication was initiated.

## Integration result

The PR #6 full-game candidate (v3.24) now includes the approved quick-palette V4 Paint activity. Existing pet characters, animations, care, progression, saves, other playable games, approved game direction, Waveshare target, and R6 enclosure decisions are retained. Paint uses the large circular canvas, 22 colors, curved bottom controls, Clear/Home confirmations, and a separate Paint save file; it does not alter pet NVS. The separate full Creative Corner remains out of scope.

## Verified evidence

- WSL2 Ubuntu 24.04.5, x86_64, GCC 13.3.0, SDL2 2.30.0, with WSLg display available.
- SpriteCollab review recovered credited #668 Pyroar normal and shiny source sheets in addition to the earlier #741 recovery. The project packer generated local `p668.bin` and `ps668.bin`; the local fixture now has 792 normal packs, 791 shiny packs, and 809 thumbnail slots. Seventeen species still have no usable credited normal source pack: 514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, 765. Source sheets, credit records, license text, and generated packs remain ignored/local-only.
- Historical `bash tools/emu/tests/run.sh` from a clean Linux-native baseline: **47 suites passed, 0 failed**; this predates current source changes.
- Current full `bash tools/emu/tests/run.sh`: **50 suites passed, 0 failed** from Linux-native WSL2 storage. The run rebuilt the SDL2 emulator and covers Battle/mess separation, Paint edge clipping and sparse long strokes, SD backup recovery, pet NVS write failure/retry, and Gym/Pokédex framebuffer readability. The visual test's low-contrast negative control failed as expected.
- New `nvs_write_test` reproduces first-boot marker and pet-field write failures. Failed writes stay pending, frame-loop retries are throttled to one per minute, and the updated value survives reload after a successful retry.
- Focused `bash tools/emu/tests/run.sh paint_test`: **1 suite passed, 0 failed** with an assertion that checks continuous long-stroke pixels, canvas clipping, and complete-stroke Undo. `bash tools/emu/tests/run.sh backup_test` passes the real `backupsd.cpp` implementation against an SD fault-injection shim.
- Interactive emulator: current Linux-native build is open in WSLg. Restart with `cd /home/justinlabove/tamapoke-review-b85d8f3 && tools/emu/tamapoke-emu --scale 1 --save review.nvs --sprites tools/sdcard/mons`; it uses a dedicated review save and local sprite fixture. Local Gym and Pokédex captures were reviewed at 466 × 466.
- Manual WSLg review of the v3.24 local-only build covered first-run region/starter selection and hatch, pet idle/hatch/feed/drink/sleep/wake animation states, care controls, menu and Pokédex, Gym and LAN Battle selection, a Wild battle turn/run confirmation, and the integrated Paint V4 path. The 22-color palette, paint dot, Undo, both Clear decisions, and Home Stay/Exit were visibly exercised. No corrupt or clipped art was observed in these screens.
- Battle/mess overlap and Paint boundary fixes pass the full Linux-native suite. The suite also covers gameplay, save behavior, and emulator interactions; it does not substitute for device testing.
- Fresh pinned ESP32-S3 compile after the NVS fix exited 0 using Arduino CLI 1.6.0 and ESP32 core 3.3.10. Program use: 1,868,723/3,145,728 bytes (59%); globals: 82,108/327,680 bytes (25%). It emitted 56 pinned dependency warnings and zero project-source warnings. Current app SHA-256 `2fa90eaf68e0489ee2b05432d8a858bcfa502348caeabcfae050e43a72607ad3`; merged image SHA-256 `aecd2326bd18f38c4dab37a950e80a3046e073a1a3a553a327ce6ecfd9cbb08f`. The ignored local log and candidate-specific binaries are in `local-only/review-v324-paint-current/verification-20261128/`.
- Four 466 × 466 Paint frames remain in ignored local review storage: main view, expanded 22-color palette, Clear confirmation, and Home confirmation.
- All restored sprites, screenshots, emulator saves, build logs, and firmware outputs remain ignored/local-only.

See docs/tamapoke/VERIFICATION_STATUS.md for exact scope and the engineering handoff for files and next work.

## Unverified and open

- No hardware was flashed, connected, powered, or physically tested.
- Board behavior (touch, SD, timing, audio, save recovery), R6 fit, battery operation/charging, child use, and safety acceptance remain unverified.
- Keep the battery disconnected until exact pack/charger data and qualified electrical review resolve the recorded 4.221 V versus 4.2 V discrepancy.
- Seventeen normal sprite packs remain without usable source; the separate candidate copy has 791 shiny pack files. Restricted or unverified art stays local.
- Project-source format, sentinel, enum, volatile, deprecated SensorLib, unused-code, bounded-format, and touch-coordinate warning fixes are committed in the current candidate. The additional uncommitted work at this closeout is regression coverage and documentation only.

## Next milestone

Continue hands-on emulator review and targeted save/Paint reliability work. In parallel, keep the 17 missing sprite packs local unless an authorized credited source appears; physical acceptance remains unverified and prohibited in this work.

## CEO overview — three suggested next steps

1. Review the current playable v3.24 emulator, focusing on multi-segment Paint save/reload and the care/battle progression flows.
2. Continue gameplay reliability work by converting any newly observed issue into a focused regression before changing working behavior.
3. Continue credited-source checks for the 17 missing species packs and preserve the private enclosure acceptance roadmap without publishing restricted files.

## Save-import recovery continuation — 2026-11-28

- Assignment resumed at local HEAD `1b56822268e23d0bd52f95baf44fb72d4e107af5` on `codex/tamapoke-v324-development-candidate-2026-11-27`; the save-import source, tests, and handoff are captured in local commit `59fe33f`. Native verification remains pending.
- `saveImport()` now checks namespace open/clear and per-field Preferences write results. It captures the current serialized save and attempts an in-process rollback if applying a valid incoming save reports a write failure. This preserves the v1 save format. Empty strings are verified by readback because the pinned Preferences API returns zero for a successful empty string; zero-length blobs are treated as absent because that API rejects zero-length blob writes. Export rejects a failed read-only namespace open. API return behavior was checked against the official [ESP32 core 3.3.10 Preferences.cpp](https://github.com/espressif/arduino-esp32/blob/3.3.10/libraries/Preferences/src/Preferences.cpp).
- Regression coverage was added for empty-string import, failed newest-generation field writes, failed namespace clear, and preservation of the original save after a one-shot field-write failure. Those source tests have **not yet run in this session**.
- Authorized sprite-source recheck: the official `PMDCollab/SpriteCollab` `master` at `72b906e7dae9a4c2f1477e7c538c8f2fd8c225a5` has no `sprite/NNNN` directory for any of the 17 remaining missing species (514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, 765). A current-worktree check also found none of those `.bin` files in `tools/sdcard/mons` or any of the seven existing regional `web/sprites-*.pak` indexes; each TPAK index and payload size parsed consistently. No per-species source or credit record was available, so no artwork was imported. The repository use policy requires non-commercial use and appropriate credit for submitted community material.
- Digital battery-compatibility recheck: the official Waveshare-hosted X-Powers AXP2101 datasheet gives a 4.2 V power-on reset charge target and ±0.5% accuracy at 25 °C, yielding a theoretical 4.221 V upper bound. `rtcbat.cpp` does not configure charge voltage. This is not a board measurement; exact battery and register state remain unknown, and the battery stays disconnected. Details are in ignored local-only `local-only/review-v324-paint-current/hardware-compatibility-2026-11-28.md`.
- Additional source-level safety finding: the firmware workflow pins XPowersLib 0.3.3, whose AXP2101 `initImpl()` disables TS-pin temperature measurement and selects the TS mode that does not affect charging. Waveshare's schematic labels RP4 as a 10 kOhm thermistor and shows the AXP2101 TS pin, but its relationship to the pack and thermal coupling are unverified. The battery remains disconnected; the child-safety record and device checklist now carry this explicit gate. No charge or TS setting was changed.
- Read-only GitHub closeout confirms `kids-version` is still `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43` and `main` is still `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`; no remote write was made.
- Additional local syntax check: ESP Clang 21.1.3, targeting Xtensa with headers from the installed Xtensa GCC 15.2.0 toolchain, passed `-fsyntax-only -DTAMAPOKE_EMULATOR` for `save.cpp`, `tools/emu/tests/save_test.cpp`, `tools/emu/tests/backup_test.cpp`, and `backupsd.cpp`. This verifies parsing only; it does not execute tests or replace the pinned Arduino build.
- Resumed validation attempt: `wsl.exe --list --quiet` again returned `WSL_E_ACCESSDENIED`. Installed ESP Clang 21.1.3 with Xtensa GCC 15.2.0 headers passed current `-fsyntax-only -DTAMAPOKE_EMULATOR` parsing for `save.cpp`, `tools/emu/tests/save_test.cpp`, `tools/emu/tests/backup_test.cpp`, and `backupsd.cpp`. This is a parse check only. The Linux-native regression suite and pinned ESP32-S3 build remain **not run** for the save-import changes; historical 50-suite and firmware build results predate them.
- Limitation: the rollback is best effort for a reported in-process write failure. It is not power-loss atomic, and a persistent storage failure can prevent rollback. Hardware and battery restrictions remain unchanged.
- Next concrete task: restore access to the verified WSL2 Ubuntu environment, sync the current candidate tree into Linux-native storage, run `save_test`, `backup_test`, the full regression suite, then compile the pinned ESP32-S3 target. Keep the work local and do not flash hardware. Keep the battery disconnected until the exact board, pack, thermistor path, charge settings, and qualified review are resolved.

## Save-import semantic validation — 2026-11-28

- Current branch: `codex/tamapoke-v324-development-candidate-2026-11-27`; source/test commit `becfa460d7d57dbdbc07a056823a8c81720724ee`.
- Fixed a data-loss path: a checksum-valid backup could label a known key such as `nick` with the wrong type. The importer previously treated it like an unknown extension, cleared NVS, and returned success after dropping that known field. The validation pass now rejects type mismatches, noncanonical booleans, and strings that exceed the firmware buffer or contain embedded NUL bytes before it clears NVS. Unknown keys remain skipped for format compatibility.
- Added save regression coverage for a checksum-valid known-key type mismatch and malformed boolean, including verification that the live emulator NVS map remains unchanged on rejection.
- Current verification: ESP Clang 21.1.3 targeting Xtensa ESP32-S3 with the installed Xtensa GCC 15.2.0 headers parsed `save.cpp` and `tools/emu/tests/save_test.cpp` with `-Wall -Wextra -fsyntax-only`; exit 0 and no diagnostics. `git diff --check` exited 0. This does not execute the regression.
- Current blockers: `wsl.exe --list --quiet` returns `WSL_E_ACCESSDENIED`; Arduino CLI and PlatformIO are not installed in the Windows environment; `git ls-remote` cannot resolve `github.com`. Therefore the changed save test, full Linux-native suite, and pinned ESP32-S3 firmware build have not run. The previous 50-suite pass and firmware compile predate this change. Last known remote SHAs remain `kids-version` `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43` and `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`; a fresh read was attempted and failed at DNS.
- Synchronization: **LOCAL ONLY**. No remote operation, paid service, hardware, or physical test was used.
- Next task: once verified WSL2/Arduino CLI access is available, run the focused save test, full regression suite, and pinned target compile against the current commit. Continue the save and gameplay review only after these checks.

## Save-export integrity and source refresh — 2026-11-28

- Current local source commit: `d0bbf1cdbd0ef00158bf2ae2fd6edfd137f8672e` on `codex/tamapoke-v324-development-candidate-2026-11-27`.
- `saveExport()` now distinguishes absent optional keys from present-but-unreadable data. It fails the export for oversized/zero-length/unreadable blobs and strings that exceed the fixed firmware buffer or cannot be fully read. This prevents incomplete data from being silently omitted or truncated into a valid-looking backup. Tests cover oversized stored blobs and strings.
- The behavior matches the pinned Arduino-ESP32 3.3.10 Preferences API: `getStringLength()` exposes the stored length; `getBytesLength()`/`getBytes()` use zero to report read/type/buffer failures, and zero-length blobs cannot be written. The emulator stub now supports `getStringLength()`.
- ESP Clang 21.1.3 targeting Xtensa ESP32-S3 with Xtensa GCC 15.2.0 headers parsed the changed source and save regression test with `-Wall -Wextra -fsyntax-only`; exit 0 and no source diagnostics. `git diff --check` passed. This is syntax evidence only; the tests were not executed.
- WSL2 remains inaccessible (`WSL_E_ACCESSDENIED`); Arduino CLI/PlatformIO are absent. The focused save suite, complete Linux-native regression suite, and pinned firmware build are still pending for commits `becfa46` and `d0bbf1c`.
- Read-only GitHub API lookups refreshed the remote heads: `kids-version` `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43`, `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`; both match the prior known values. No remote write was made.
- Current official SpriteCollab default-branch lookups returned 404 for the `sprite/NNNN/credits.txt` path of each remaining missing species: 514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, 765. No asset or credit record was available to import; all remain missing and restricted art stays local.
- Synchronization: **LOCAL ONLY**. Next task: once WSL2 is available, execute the focused save tests, the full regression suite, and the pinned ESP32-S3 build against current HEAD.

## Duplicate-field import guard — 2026-11-28

- Current source/test commit: `91e20b339f80c9fde03bc3983420251727921390` on the local development candidate.
- `saveImport()` now rejects repeated records for any known save key during pass-one validation. Generated exports contain one record per key; accepting duplicates made the restored value depend on record order. A regression builds a checksum-valid duplicate `init` record and checks rejection leaves the emulator NVS map unchanged.
- ESP Clang 21.1.3 targeting Xtensa ESP32-S3 with Xtensa GCC 15.2.0 headers parsed `save.cpp` and `tools/emu/tests/save_test.cpp` using `-Wall -Wextra -fsyntax-only`; exit 0, no diagnostics. `git diff --check` passed. The test executable was not run.
- WSL2 still returns `WSL_E_ACCESSDENIED`; the regression suite, complete native suite, current emulator rebuild, and pinned ESP32-S3 compile remain unverified on this source state. Do not treat the historical 50-suite run or earlier firmware build as current proof.
- Read-only remote SHA refresh remains `kids-version` `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43` and `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`. No remote writes, hardware access, battery connection, paid service, or physical test.
- Next task: run focused save regressions and the full Linux-native suite as soon as the verified WSL2 environment is accessible, then build the pinned ESP32-S3 target.

## Verified baseline at HEAD 42f6bef — 2026-11-29

- **Supersedes the "unverified" and "WSL2 still returns WSL_E_ACCESSDENIED" statements in the three save-import sections above.** WSL2 (Ubuntu-24.04, GCC 13.3.0) is accessible again; no environment was reinstalled or replaced.
- Exact source verified: commit `42f6bef5a58f75de0ddeafee1d18fcc4d6ed9d72` on `codex/tamapoke-v324-development-candidate-2026-11-27`, exported with `git archive` (LF line endings) into Linux-native storage. Includes the save-import, rollback, export-integrity and duplicate-field changes after v3.24 (`1b56822`).
- Focused: `save_test` 2 suites passed, 0 failed; `backup_test` 1 passed; `nvs_write_test` 1 passed.
- Full `bash tools/emu/tests/run.sh`: **50 suites passed, 0 failed**, exit 0.
- Pinned ESP32-S3 compile (Arduino CLI 1.6.0, ESP32 core 3.3.10, existing cached config) exited 0. Program 1,869,223 / 3,145,728 bytes (59%); globals 82,108 / 327,680 bytes (25%). 56 warnings, all in pinned dependencies; **0 project-source warnings**. App SHA-256 `17fe038e9451b02108857e37d67d2c3a35c777cca0d0086a483a8d0cb436c81b`; merged image SHA-256 `fa735d38960fd450877cc14c1e4bbaab135b8325e3883ad827e3f428b1309aa0`.
- No defect was found, so no source was changed. Logs and images: ignored `local-only/review-v324-paint-current/verification-20261128-head-42f6bef/`.
- Limits: host tests and a compile; no hardware, flashing or battery. The save rollback remains best-effort, not power-loss atomic. An emulator pass does not prove device behavior.
- Housekeeping: `AGENTS.md` now distinguishes the private Workshop repository's PR #2 (enclosure) from this repository's PR #2 (touch brightness / chess preview).

## Living Companion V1 (Bulbasaur) — 2026-11-29

- **LOCAL ONLY.** Source commit `879c28e` on `codex/tamapoke-v324-development-candidate-2026-11-27`, on top of docs checkpoint `99876e5` (verified source baseline `42f6bef`). Design and limits: `docs/tamapoke/LIVING_COMPANION_V1.md`.
- Delivered: behaviour director with a gentle Bulbasaur profile (legacy behaviour for all other species), welcome-home greeting, calm hungry/sleepy/dirty/lonely body language (the HURT-pose “sad” is gone), affectionate petting response, brief reactions after battles/training/mini-games, and **removal of the permanent runaway ending** (neglect can no longer lose the creature; care mistakes, bond cooling and evolution delay remain, and every need recovers with care). No save-schema change, statistic, currency, artwork or audio was added; all companion state is RAM only.
- Verified (exact commit `879c28e`, exported with LF endings, WSL2 Ubuntu 24.04): full `bash tools/emu/tests/run.sh` **52 suites passed, 0 failed** (50 prior + `companion_test` 103 checks + `companion_flow_test` 76 checks; existing runaway assertions in sleep/hit/revive/persist/trainer tests were rewritten for the new rule). Ten deliberate mutations of the new rules each made a named check fail.
- Pinned ESP32-S3 compile (Arduino CLI 1.6.0, ESP32 core 3.3.10) exit 0: program **1,872,575 / 3,145,728 bytes (59%)** (+3,352 vs `42f6bef`); globals **82,180 / 327,680 bytes (25%)** (+72). 56 warnings, all in pinned dependencies; **0 project-source warnings**. App SHA-256 `438fe0b076f26a059446183f37a914b467e54c04a8f856803ee71c58da21b45c`; merged image SHA-256 `9676fc42502a378c3216e86966fa0652befeddbd06bf959dedc21e1f42431f9f`.
- Evidence (ignored `local-only/review-v324-paint-current/companion-v1-20261129/`): nine animated GIFs (idle, welcome home, power-on greeting, petting, hungry, sleepy, dirty, return from a win, return from a loss), contact sheets, the full-suite and build logs, and the two firmware images. Playable emulator build (WSL): `wsl.exe -d Ubuntu-24.04 -- bash /home/justinlabove/tamapoke-companion-v1/play.sh calm` (states: calm, hungry, sleepy, dirty, away; add `--fast 30` to pass time).
- Not verified: anything on hardware — motion feel, audio level, touch, power draw. Only Bulbasaur (#1) has the personality; its evolutions revert to the default behaviour. Clips inject battle outcomes at the same `Pet::noteActivity()` hook the battle code calls; mini-game and training reactions run through the real `playResult`/`trainStrength`.

## A2.2 Care recovery and interaction refinement — 2026-12-01

- **LOCAL ONLY.** Built on `705a82a`. Details: `docs/tamapoke/LIVING_COMPANION_V1.md` (A2.2 section).
- Delivered: care-mistake evolution penalty capped at 5 levels; one mistake forgiven per 60 accumulated good-care minutes (RAM counter, no save change); petting bond cooldown 60 s (visual response unchanged, other bond sources and the daily cap unchanged); greeting prefers NOD then BREATH then POSE, lonely invites with NOD/BREATH; a screen-only wake no longer wakes a sleeping creature (`Pet::notifyScreenOn()`); a care touch wakes an auto-sleeping creature but not the player's bedtime.
- Verified (WSL2 Ubuntu 24.04, working tree): `companion_test` and `companion_flow_test` pass, full `run.sh` **52 suites passed, 0 failed**. Pinned ESP32-S3 compile exit 0: program 1,872,739 / 3,145,728 B (59%), globals 82,188 / 327,680 B (25%).
- Deferred: the reboot loophole (`bondToday` and the petting cooldown are not persisted) needs a save-schema change, which A2.2 excludes.
- Test limit: the sketch skips `onTap()` on a wake-only touch via `swallowGesture`; the flow test checks `notifyScreenOn()` and the sleeping outcomes through the real loop, not the touch pipeline itself. No hardware, flashing or publishing.

## A3 Premium Bulbasaur artwork and animation — 2026-12-01

- **LOCAL ONLY**, on top of `2797b89`. Design, format and decision record: `docs/tamapoke/PREMIUM_ARTWORK.md`. The character art itself (`tools/sdcard/mons/q001.bin`, the vector rig, renders and review media) is restricted Pokemon artwork: ignored by Git, never to be published.
- Delivered: a hand-authored layered SVG rig of Bulbasaur (rendered with the system librsvg/cairo, no downloads, no paid services), a 39-clip / 475-frame animation library (B1 idle, B2 personality, B3 movement, B4 care, B5 rest, B6 combat), a new TPK3 pack format (palette alpha, deduplicated predictive-coded images, checksum, full validation at load), and firmware/emulator integration that draws it over the room with real alpha and day/night tint. The companion still decides in PMD terms; `premium.h` maps those decisions to richer clips and adds settle/wake, turn, step-off/stop and shake-off transitions. Shiny, other species, a missing pack, a damaged pack or a failed PSRAM allocation all fall back to the previous drawing path.
- Verified (WSL2 Ubuntu 24.04, working tree): full `run.sh` **54 suites passed, 0 failed** (52 + `premium_test` 90 checks incl. real-pack validation and 40 random corruptions, + `premium_flow_test` through the real sketch). Pinned ESP32-S3 compile exit 0: program **1,878,051 B (59%)** (+5,312 vs 2797b89), globals **84,652 B (25%)** (+2,464), 0 project-source warnings.
- Measured: pack 1,752,640 B on SD (rendered frames 3.8 MB without predictive coding); PSRAM while Bulbasaur is on screen = pack 1.75 MB + a 27,768 B decode buffer; host validate-on-load 10-12 ms; worst frame decode+blit 0.21 ms (mean 0.04 ms), a home frame 0.245 ms with premium vs 0.204 ms with the PMD sprite (host x86, not the device).
- Not verified: anything on hardware. SD read time for the 1.75 MB pack (load happens once per species change), per-frame cost on the Xtensa core, PSRAM headroom (the emulator models 4 MB; the board is expected to carry 8 MB PSRAM but this was not confirmed this session), and how the art looks on the real AMOLED. Only Bulbasaur (#1, normal colours) is premium; its evolutions, shinies and every other species keep their pixel sprites, so battle foes still look pixel-styled next to it.

## A3.1 Premium Bulbasaur artistic refinement — 2026-12-01

- **LOCAL ONLY**, on top of A3 (`682b1bf`, tag `a3-premium-bulbasaur`). The A3 rig, keyframes and pack are kept as a recoverable checkpoint in the ignored `local-only/premium-bulbasaur/a3_checkpoint/`. Decisions and method: `docs/tamapoke/PREMIUM_ARTWORK.md` (A3.1 section). Art stays local-only.
- Delivered: the drawing layer was rebuilt (`brush.py` + `rig.py`, same `Pose`/`svg()` interface, so the 39 clips, TPK3 and the renderer are unchanged): variable-width brush outlines, a flatter structured head, canonical slanted almond eyes, irregular skin markings, legs that blend into the body, a rounded lobed bulb with tip cap, form shading with reflected light, floor-contact shadows. Three candidates (K1 canon anime, K2 soft painterly, K3 sturdy) were compared enlarged and at game scale; **K1 selected**. Clips reworked: lying-down sleep (settle/sleep/wake), a real gait with no foot skating, a pivoting turn, expressive glances/look-around, an attached eating vine. Firmware polish: day-time name/status text edged for legibility, see-through bath bubbles when premium is drawn, walk pace read from the premium clip and body held still through turns/starts/stops.
- Verified (WSL2 Ubuntu 24.04, working tree): full `run.sh` **54 suites passed, 0 failed**; `premium_test` / `premium_flow_test` extended (walk speed equals the clip's foot speed, body holds through turns, edged header text, bath foam over the creature 560 px vs 8,596 with the old foam). Pinned ESP32-S3 compile exit 0, 0 project-source warnings: program **1,878,415 B (59%)** (+364 vs A3), globals **84,652 B (25%)** (unchanged).
- Measured: pack **2,126,478 B** (A3 1,752,640 B, +21% for richer shading; a looser colour tolerance gave 1,829,376 B but showed visible banding at zoom and was rejected), 487 frames / 441 distinct images, decode buffer 28,050 B, host validate-on-load 16.7 ms, worst frame decode+blit 0.25 ms (mean 0.055 ms), home frame 0.377 ms vs 0.326 ms with the pixel sprite (host x86).
- Not verified: anything on hardware (SD read of the 2.1 MB pack, frame time on the Xtensa core, PSRAM headroom — worst-case concurrent PSRAM is now about 4.5 MB, so the board's real PSRAM size, expected 8 MB, still needs confirming — and appearance on the real AMOLED). Remaining artistic limits are listed in the A3.1 review package (`LIMITATIONS_A31.md`).

## A3.2 Kanto starters — grass and fire families checkpoint — 2026-12-01

- **LOCAL ONLY**, on top of A3.1 (`2d88ac9`). Method and per-species direction: `docs/tamapoke/PREMIUM_ARTWORK.md` (A3.2 section). All character art (`tools/sdcard/mons/q00N.bin`, `local-only/premium-kanto/`) is restricted Pokemon artwork: ignored by Git, never published.
- Delivered: premium Ivysaur, Venusaur, Charmander, Charmeleon and Charizard (Bulbasaur unchanged), each with the full 39-clip library; per-species walk stride in the TPK3 header; per-pack floor band measured at load; premium-to-premium evolution flash with one pack resident and a post-evolution celebration; director priming fix; `premium_test` validates every installed starter pack; `premium_flow_test` checks every installed species (loads, stays clear of bezel/buttons/text, walks at its own stride, sleeps/eats/battle-ready in its own clips), repeated party changes, and the real evolutions #1→#2→#3 and #4→#5→#6 (two premium outlines alternate, new form drawn in premium and celebrates, level/bond/care unchanged).
- Verified (WSL2 Ubuntu 24.04, working tree): full `run.sh` **54 suites passed, 0 failed** (premium real-pack checks ran for #1-#6; #7-#9 SKIP, not yet installed). Pinned ESP32-S3 compile exit 0, 0 project-source warnings: program **1,879,719 B (59%)** (+1,304 vs A3.1), globals **84,676 B (25%)** (+24).
- Measured (host x86): Bulbasaur 2,126,478 B · Ivysaur 2,529,063 B · Venusaur 2,536,862 B · Charmander 2,108,933 B · Charmeleon 2,420,865 B · Charizard 2,825,890 B; 487 frames each; decode buffers 28-41 KB; host load+validate 20-39 ms; worst frame decode+blit under 0.25 ms. Peak premium PSRAM is one pack + its decode buffer (largest: Charizard, about 2.87 MB); during evolution an idle-frame silhouette (under 41 KB) is added and the old PMD pack stays loaded as before.
- In-game review recordings (day, night, care, bath, sleep, walk, battle, returns, evolution) were inspected for #1-#6; defects found were fixed (Venusaur scale, Charizard header overlap and bezel clipping in battle, fire clipped at the canvas edge).
- Not verified: anything on hardware (SD read time of 2-2.9 MB packs per species change, Xtensa frame time, real PSRAM size and headroom, appearance on the AMOLED). Squirtle, Wartortle and Blastoise follow in the next checkpoint.

## A3.2 complete (reconstructed) + roster expansion — 2026-12-01

- **Incident.** At 09:22 the `.codex` worktree holding the ignored art sources and restricted packs was emptied externally. Commits survived (`ac1194f`, tag `a32-grass-fire`); the ignored art did not and no copy existed anywhere searched. Preserved first: `Development/TamaPoke-Backups/20261201-121921-incident-preservation/` (472 MB: WSL work, recordings, logs, session records, review ZIPs, git bundle of all 26 refs; checksums and test extraction verified). Development moved permanently to `Development/TamaPoked-A32` (branch `claude/tamapoke-a32-kanto-2026-12-01`); art moved to the private local repo `Development/TamaPoke-PrivateArt` with verified checkpoint backups (`backup.sh`) on two filesystems of the same disk (not protection against drive loss).
- **Recovered exactly:** A3.1 Bulbasaur source and `q001.bin` (SHA-256 `8bbc7fc7…`, from the A3.1 ZIP); the pixel fallback fixture (1,584 files, from the surviving WSL copy). **Reconstructed (redrawn, not byte-identical):** the kit and all eight other starters, plus new: Pichu, Pikachu, Raichu, Eevee, Vaporeon, Jolteon, Flareon — 16 premium species, 39 clips each.
- **Verified (WSL2 host):** premium suites 2/2 pass for all 16 species (floor band/text/buttons/bezel geometry, own walk stride, sleep/eat/battle clips, repeated species changes, evolutions #1→#2→#3, #4→#5→#6, #7→#8→#9, #172→#25→#26, Eevee's random branch with premium and PMD outcomes); the "species without premium art" check now uses Meowth (#52). Pinned ESP32-S3 compile exit 0, program 1,879,719 B (59%), globals 84,676 B (25%), 0 project warnings (firmware unchanged by this work). In-game recordings of 13 scenarios per starter (day, night, care, bath, sleep, walk, battle, returns, evolution) inspected.
- **Measured packs (bytes · floor band · top row):** Bulbasaur 2,126,478 · 162..304 · 150; Ivysaur 2,239,169 · 174..292 · 167; Venusaur 2,454,187 · 190..276 · 160; Charmander 2,411,803 · 184..282 · 128; Charmeleon 2,525,584 · 191..275 · 130; Charizard 2,780,733 · 179..287 · 133; Squirtle 1,945,571 · 179..287 · 125; Wartortle 2,321,334 · 190..276 · 119; Blastoise 1,527,291 · 165..301 · 157; Pichu 1,928,379; Pikachu 1,868,583; Raichu 2,061,146; Eevee 2,368,747; Vaporeon 2,189,298; Jolteon 2,364,914; Flareon 2,227,499. Decode buffers 29-49 KB. One pack resident at a time.
- Not verified: hardware (unchanged list above).

## A9 final release preparation — 2026-12-02

**Care balance** (`tools/emu/tests/care_sim_test.cpp`: deterministic simulation on the real `Pet` rules, 400
seeds):
- Hygiene is now -1 every 2 min, plus -1 per dropping every 3 min; droppings come at 8 %/min (constants in
  `pet.h`). With no care, hygiene turns red after a **median 66 min** (p10–p90: 57–84); hunger 76, joy 66,
  energy 76.
- **Screen-off time** (school, pocket, bedtime before midnight) now stops needs at `AWAY_FLOOR` 15, the same
  as switched-off time, and counts no care mistakes. Before, the same absence was harsh or gentle depending on
  which button was pressed.
- **Care mistakes** count to 5 at most (the most that can delay evolution), so they are forgiven within about
  a day of ordinary care.

**Touch calibration:**
- What was kept: the existing 5-point per-axis fit.
- First start: a one-time offer.
- Verification screen with KEEP, AGAIN and FACTORY. The previous mapping is kept until KEEP; BOOT cancels.
- Recovery: hold BOOT for 5 s, or send `TOUCHCAL RESET` over serial.
- Corrupt or implausible records fall back to factory mapping. The calibration is stored apart from the save.
- Tests: `touchcal_flow_test`, plus more cases in `touchcal_test`.

**Reliability:**
- Fixed: setting the clock back no longer hands out another daily gift; a far-future date that is
  corrected is forgiven.
- Treasure persistence across a restart is now tested.

**Usability:**
- Release says "leaves for good", with YES red and NO green.
- Retire costs are shown at full size, word-wrapped.
- Treasures sit on pale plates.
- Readable treasure names and coin line.
- New and A8 lines are localised in all six languages.

**Diagnostics:** `HEALTH` adds `psram_largest`, the resident premium packs and frame times; new `TOUCHCAL`
command.

## A8 professional polish — 2026-12-01 (night)

**Design system (one warm, toy-like look):**
- **Text:** smooth anti-aliased lettering everywhere. `uitext.h` is a canvas subclass that overrides `write()`,
  and `uifont.h` holds Ubuntu Mono Bold glyphs (Ubuntu Font Licence) generated by `tools/gen_uifont.py`. It
  sits on the classic 6×8 grid, so every layout and tap area is unchanged; size-1 text keeps the pixel font.
- **Tokens and helpers:** colour tokens live in `species.h` (paper, warm brown edge, text, accent, green, gold,
  red, blue, sand). The helpers are in the design-system block of `TamaPoke.ino`:
  - `uiButtonFace` / `uiButton` (lip, highlight, outline) and `uiCard`
  - `uiBar`, `uiTitle`, `uiDim` (modal scrim), `uiShadow` (blended contact shadow)
  - `uiPanelFrom`, `uiIris`
  - `uiMenuBackdrop`: the living room frosted behind every menu.
- **Screens:**
  - Menu rows are colour-grouped.
  - The home care panel has bars clear of their labels, toy care buttons with a still red dot when a need is
    low, a gold LIGHT button while asleep, and readable BATTLE/MENU labels.
  - Dialogs, the shop and the settings sound switch use the new style.
  - Low-contrast secondary text now uses the readable muted colour.
- **Battles:**
  - Paper name plates with large names and HP.
  - Colour-coded FIGHT/ITEM/POKEMON/RUN, and move buttons tinted by type.
  - Readable narration and blended ground shadows.
  - Damage numbers pop in with an impact burst.
  - A golden iris opens on the arena.
  - A gentle "Good try!" after a loss.
  - Mechanics, memory guard and fallbacks are unchanged.
- **Exploration:**
  - Biome-specific bushes, rocks and sparkles; sparkles glow at night.
  - Spots shift a little each trip, and night-only surprises appear after dark.
  - A burst and pop when something is found.
  - A paper panel with larger hints.
- **Treasures:** a wooden cabinet with six shelves, one per place. Each of the 24 keepsakes is drawn as what it
  is called; unfound ones show as outlines.
- **Daily gift:** sits on a shadow and opens with the lid popping off, rays, and the prize (coin, berries,
  potion or star) rising, with its own jingle.
- **Sound:**
  - An original soundtrack (`tools/gen_soundtrack.py` → `music_original.h`): home (once), evening lullaby
    (once, at bedtime), wild battle, gym battle, mini-games, plus evolution, victory, rare-find and gift
    jingles. Battles get a noise-drum line, and the battle loops are about 25 s.
  - Music belongs to an activity and stops with it; it never plays to a dark or switched-off screen.
  - The old Game Boy themes are preserved in `music.h` behind `TAMAPOKE_CLASSIC_MUSIC` and are not used by
    default.
  - Effects have their own voice (duty, level, decay, harmony); the tap is softer. New coin and discovery
    effects.
  - The settings speaker cycles sound+music → effects only → mute (saved as `mus`).
  - Previews: `tools/emu --wav … --demo orig:<name>`, rendered with the real synth. These are not the
    speaker.
- **Art (private repo):**
  - Charizard: mature build, big half-open wings.
  - Blastoise: heavier, cannons from the shell.
  - Arcanine: tall and regal with a mane.
  - Pidgey line: distinct proportions.
  - Dragonite: bigger wings.
  - Snorlax: sleeps on its back.
  - Eevee forms: individual eyes and expressions.
  - 16 packs rebuilt.

## Gameplay expansion — 2026-12-01 (evening)

Roster fixed at **36 premium species** by direction (all eight Eevee forms now premium; more Pokémon deferred until after the first release; the pipeline stays ready).

- **Explore** (Activities, first row; `explore.h`): pick one of today's three destinations (meadow, beach, forest, volcano, mountain, snowfield — the battle backdrops; the companion's home biome always offered), then tap a bush, a rock or a sparkle. The companion walks over in its personality's way and finds berries, coins (activities' daily cap), battle-bag items, surprises, treasures, or a wild Pokémon of that biome that can be battled or greeted peacefully. Every spot gives something; nothing is taken away.
- **Battles**: the foe is drawn from its own premium pack when it has one and measured free PSRAM leaves 1.2 MB spare after loading it (`premiumFileSize()` checks before any read); otherwise its PMD sprite. Released when the foe changes or the battle ends. Floating damage numbers over the side that was hit.
- **Daily discoveries** (`gifts.h`): once a day a gift box waits beside the companion (berries, coins, a potion, or a treasure); 24 collectible treasures (four per biome) on a shelf (Explore > TREASURES), found as rare exploration finds and in gifts; a favourite activity per personality. No streaks or penalties; a day away is simply no gift. New save keys `gday`, `trsr` (old saves load defaults; in the backup schema).
- **Fishing** uses the companion's premium art (watches, perks up at a bite, cheers a catch).
- **Training** (ball, punching bag, reaction game): the companion takes part in premium art (chases the ball, punches beside the bag, readies beside the targets, cheers the result); PMD fallback.
- **Exploring music**: "Over the Next Hill", an original 25.6 s two-voice walking tune (`tools/gen_explore_music.py` → `music_explore.h`, same note format and synth as the battle themes), plays only while on a trip; stops for a wild battle, on leaving, when the screen is switched off or nearly dark. Audio level not verified on hardware; a square-wave PC preview is in the private review folder.
- Tests added: `explore_test` (incl. music on/off), `battle_visual_test`, `gifts_test`, `training_visual_test` (all with optional screenshot dirs), `premium_flow_test` covers all eight Eevee outcomes under controlled Pokédex conditions.

## Roster expansion, personalities and pet reactions — 2026-12-01 (afternoon)

- **Premium roster: 31 species** (all 39 clips, packed, in-game recorded): the 9 Kanto starters; Pichu, Pikachu, Raichu; Eevee, Vaporeon, Jolteon, Flareon; Caterpie, Metapod, Butterfree; Pidgey, Pidgeotto, Pidgeot; Gastly, Haunter, Gengar; Dratini, Dragonair, Dragonite; Growlithe, Arcanine; Snorlax. New reusable rigs (private art repo): segmented crawler, hovering flyer, bird (wings as arms, pecking), floating ghost, serpent. Packs 0.9-2.8 MB, all < 3 MB; one resident at a time.
- **Personalities** (`companion.h`): gentle, energetic, playful, curious, confident, sleepy as profile rows; `archetypeFor()` assigns them by species (others keep the default). `premium.h` `gestureFor()`/`reactionFor()` express the archetype through the premium clips (curious sniffs and looks around, playful hops and grins, sleepy yawns; pats are answered with a happy wriggle, a dignified nod or a contented sigh). Needs always override personality; neglect stays recoverable, sleep/greetings/bond cooldown unchanged; nothing is saved (derived from species).
- **Verified (host):** premium suites pass for all 31 installed species incl. evolutions #1-#18 lines, #58→#59, #92→#93→#94, #147→#148→#149, Eevee's random branch; companion suites pass (personalities well-formed, calm, measurably different: energetic > curious > gentle > sleepy strolling); full suite and pinned build: see the final checkpoint commit message.
