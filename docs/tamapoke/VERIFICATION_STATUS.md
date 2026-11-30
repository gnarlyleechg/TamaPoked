# Verification status

## Current local candidate changes — verified in software

- Added a `touch_test` regression for the visible mess/Battle overlap and retained Battle-center tappability.
- Added `paint_test` assertions for a fast inside-to-outside stroke reaching the circular edge without drawing outside.
- Updated Gym disabled/status labels and Pokédex region/gallery counts to use `UI_TEXT_MUTED`.
- Corrected confirmed project diagnostic format mismatches, generated dex-0 sentinel fields (including `tools/gen_dex.py`), mixed enum fallbacks, volatile head/tail initialization, deprecated SensorLib API use, unused code, and bounded formatting warnings.
- Updated the emulator touch stub for SensorLib's `TouchPoints` API and migrated the RTC include to `RtcDrv.hpp`.
- `tools/gen_dex.py` ran successfully with the pinned local Python and deterministically regenerated only the sentinel initializer; `git diff --check` passed.
- The touch-test state leak was corrected; focused touch/Paint suites passed, followed by SD-backup and Paint long-stroke coverage. The latest full run passed **50 suites, 0 failed**, including pet NVS failure/retry handling.
- `nvs_write_test` injects a failed first-boot `init` marker write and a failed pet field write, confirms the save remains pending, confirms retries are rate-limited, and verifies the updated value after a successful retry and reload.
- Added `visual_test.cpp`, which checks actual framebuffer color in Gym locked labels, Gym level text, and the Pokédex page count. Its negative control failed when the previous pale `UI_TRACK` color was substituted, then passed with `UI_TEXT_MUTED` restored.
- Initialized the touch-release coordinates after the target compiler identified a genuine `-Wmaybe-uninitialized` warning in `handleTouch()`.

## Current integration candidate

- Repository: `gnarlyleechg/TamaPoked`
- Source branch: `codex/tamapoke-paint-integration-2026-11-27`
- Separate local review branch: `codex/tamapoke-v324-development-candidate-2026-11-27`
- Full-game source base: PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3`
- Paint source commit: `d42284197145c7b475279746ddf52aad527b662b`
- Assignment-start HEAD: `021a884da957fb2242df590ad4b6fe734da6ab65`
- Read-only `kids-version` SHA remained `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43`; public `main` remained `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`.
- Synchronization state: `LOCAL ONLY`.

| Check | Result | Scope and limitation |
|---|---|---|
| Generated emulator sprite fixtures | Existing packer restored #741 and #668 normal/shiny pairs from credited SpriteCollab sources; #668 sources and rights notes are preserved locally. | 792 normal packs, 791 shiny pack files, and 809 thumbnail slots. Seventeen normal species packs remain absent: 514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, 765. All source sheets, credits, license text, and derived art remain ignored/local-only; no assets were committed. |
| Complete WSL2 SDL/native suite | Current candidate: **49 suites passed, 0 failed**. | `bash tools/emu/tests/run.sh` from a fresh Linux-native copy. It rebuilt the SDL2 emulator and included the Battle/mess, Paint, backup-recovery, and Gym/Pokédex readability tests. Full log is ignored at `local-only/review-v324-paint-current/verification-20261128/native-regression.log`. |
| Paint regression | Focused current candidate: **1 suite passed, 0 failed**. | Checks menu entry, wake, pet-care isolation, circle clipping, fast outside-jump edge reach/no-bleed, a 286-pixel sparse-sample stroke, whole-stroke Undo, 22 palette colors/order, Paint save/reload, Clear/Home confirmations, corruption, and unchanged NVS. Log: ignored `local-only/review-v324-paint-current/verification-20261128/paint-focused.log`. |
| SD save-backup regression | `backup_test` passed as part of the 49-suite run. | Builds the real `backupsd.cpp` with a test-only SD shim and checks rotation, corrupt-newest fallback, short writes, failed final rename, missing SD, and deletion scope. |
| SDL2 emulator build and interactive review | The suite rebuilt the candidate emulator on Linux-native storage. | The existing local review package remains under ignored `local-only/review-v324-paint-current/`; emulator click/drag input uses host stubs. No hardware behavior is inferred. |
| Manual v3.24 UI walkthrough | Observed first-run region/starter/hatch, pet care and idle/hatch/feed/drink/sleep/wake states, main menu, Pokédex, Gym/LAN Battle navigation, a Wild battle turn/run confirmation, and Paint V4 palette/point painting/Undo/Clear/Home flows. | Emulator visual/interaction evidence only. The new host regression proves continuous raster output across sparse, long Paint samples and verifies circular clipping; it does not validate physical touch sampling. No corrupt or clipped art was observed in reviewed screens. |
| Manual hit-target finding | Reproduced on the prior emulator: tapping visible home-floor mess opened the Gym picker. The sprite overlaps the Battle side-button's expanded hitbox. | Current focused `touch_test` passes: mess tap does not open Gym, Battle center remains tappable, and Gym progression still works. |
| Paint boundary regression | Current `paint_test` verifies a fast inside-to-outside drag reaches the circular edge without drawing outside; the full suite passes it. | Earlier temporary stress work found the defect; persistent regression coverage is now in `paint_test.cpp`. |
| Readability correction | Gym disabled/progress labels and Pokédex counts now use darker muted plum text. | Source and host suite verified; local Gym and Pokédex captures were reviewed at 466 × 466 and remain legible within the approved cream/plum palette. |
| Paint review frames | Four 466 × 466 PNG captures: main view, expanded palette, Clear confirmation, and Home confirmation. | Captures contain Paint UI only; no family names or unverified character artwork. Stored in ignored local review storage. |
| ESP32-S3 firmware compile | Fresh current-source compile exited 0 with the pinned FQBN. App: 1,867,719/3,145,728 bytes (59%); globals: 82,100/327,680 bytes (25%). **56 warnings, 0 project-source warnings**; all are from pinned GFX, ESP32 HAL and TinyUSB dependencies. | Cached local Arduino CLI 1.6.0 and ESP32 core 3.3.10. Ignored local log and images: `local-only/review-v324-paint-current/verification-20261128/`. App SHA-256 `941f1aa225a1aebc587398cfd56a3117a8c2ac5ad5164a7d08b0f3835d49e65a`; merged image SHA-256 `57ed61a9e7c8d36c515f3caca16fa72cf1ea8670f2fc328720c9cfcf75e1b8f2`. Compile only; not flashed or hardware-tested. |

The code-level Paint tests run firmware sources against emulator hardware stubs. They do not establish touch feel, real SD persistence, display timing, audio, power, physical fit, battery safety, child use, or device acceptance.

## Current verification run

- Latest Linux-native `bash tools/emu/tests/run.sh`: **50 suites passed, 0 failed**. Focused `bash tools/emu/tests/run.sh nvs_write`: **1 passed, 0 failed**. The full suite includes visual framebuffer, save-backup recovery, and sparse long-stroke Paint coverage.
- Pinned build using Arduino CLI 1.6.0 and ESP32 core 3.3.10: `arduino-cli --config-file /home/justinlabove/.cache/tamapup-rc-compile-20261127/arduino-cli.yaml compile --warnings all --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB --build-path /tmp/tamapoke-esp32-save-retry-20261128/build /tmp/tamapoke-esp32-save-retry-20261128/TamaPoke` exited 0. Program use 1,868,723/3,145,728 bytes (59%); globals 82,108/327,680 bytes (25%); 56 dependency warnings and zero project-source warnings. The log, app image, merged image, and SHA-256 record are ignored under `local-only/review-v324-paint-current/verification-20261128/`. Compile only; no hardware flash.
- `git diff --check`: passed; Git reports only expected LF-to-CRLF working-copy advisories for selected files.

## Compiler warning review

The initial post-edit target compile identified uninitialized `x` and `y` in the Paint touch-release path; both are now initialized before touch sampling. A clean build confirms zero project warnings. Its 56 warnings originate in the pinned GFX library, ESP32 flash HAL and TinyUSB sources; these upstream dependencies were not changed.

## Historical migration baseline

The initial recovery migration used public `main` at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`. Before Paint integration, its clean WSL2 run had 35 passing suites and one `sprite_test` failure because generated sprites were absent. A later clean PR #6 baseline had 46 passing suites; the integrated v3.24 baseline then had 47. All are historical results.

## Historical CAD and hardware evidence

The private R6 records report digital geometry, assembly/retention, lead-path, margin, vendor-interface and preview checks under their recorded tool versions. A measurement-intake utility reported 8/8 synthetic self-tests but returned INCOMPLETE with 22 USB-only measurement fields missing and build approval false. This task did not rerun those CAD checks.

## Not verified

- The current firmware has not been flashed or exercised on a board.
- Physical display/touch, audio, battery, charging, enclosure fit, temperature, serviceability, child use, and safety signoff remain unverified.
- The battery remains disconnected; the pack/charger identity and recorded 4.221 V versus 4.2 V discrepancy remain unresolved.
- Per-file art rights and full sprite/action coverage are incomplete; 17 normal species packs remain absent and some authored sprites omit optional action clips. #668 source credit/license records are preserved locally; no artwork was distributed.
- Owner standing authorization for local source/test edits and local commits without a PR is recorded in `AGENTS.md`. No remote publication or Actions are authorized.
- No purchase, paid service, GitHub Actions run, push, new PR, or merge occurred.

## Re-verification at 42f6bef — 2026-11-29

Focused `save_test` (2 suites), `backup_test` (1) and `nvs_write_test` (1) passed; full Linux-native suite **50 passed, 0 failed**; pinned ESP32-S3 compile exited 0 with program 1,869,223/3,145,728 bytes (59%), globals 82,108/327,680 bytes (25%), 56 dependency warnings and 0 project-source warnings. App SHA-256 `17fe038e…c81b`. This replaces the "pending" status of the post-v3.24 save-import work. Compile and host tests only; no hardware evidence.

## Living Companion V1 — 2026-11-29 (commit 879c28e)

Full Linux-native suite **52 passed, 0 failed** (`companion_test` 103 checks, `companion_flow_test` 76 checks, plus the 50 earlier suites with their runaway assertions rewritten). Ten mutation controls each fail a named check. Pinned ESP32-S3 compile exit 0: 1,872,575/3,145,728 bytes (59%), globals 82,180/327,680 bytes (25%), 56 dependency warnings, 0 project-source warnings; app SHA-256 `438fe0b0…b45c`. Emulator and compile evidence only — no hardware. Clips and the playable build are local-only because they contain restricted artwork.
