# Verification status

## Current local candidate changes — verified in software

- Added a `touch_test` regression for the visible mess/Battle overlap and retained Battle-center tappability.
- Added `paint_test` assertions for a fast inside-to-outside stroke reaching the circular edge without drawing outside.
- Updated Gym disabled/status labels and Pokédex region/gallery counts to use `UI_TEXT_MUTED`.
- Corrected confirmed project diagnostic format mismatches, generated dex-0 sentinel fields (including `tools/gen_dex.py`), mixed enum fallbacks, volatile head/tail initialization, deprecated SensorLib API use, unused code, and bounded formatting warnings.
- Updated the emulator touch stub for SensorLib's `TouchPoints` API and migrated the RTC include to `RtcDrv.hpp`.
- `tools/gen_dex.py` ran successfully with the pinned local Python and deterministically regenerated only the sentinel initializer; `git diff --check` passed.
- The touch-test state leak was corrected; focused touch and Paint suites passed, followed by the complete 48-suite Linux-native suite.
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
| Complete WSL2 SDL/native suite | Current candidate: **48 suites passed, 0 failed**. | `bash tools/emu/tests/run.sh` from Linux-native `/tmp/tamapoke-v324-candidate-fresh`; this run also rebuilt the SDL2 emulator and included the Gym/Pokédex framebuffer test. Shell line endings in the disposable Linux copy were normalized before the run. Log is local-only. |
| Paint regression | Current candidate: `bash tools/emu/tests/run.sh paint_test`, 1 suite passed, 0 failed. | Covers menu entry, sleep wake, pet-care isolation, circle clipping, fast outside-jump edge reach/no-bleed, 22 palette values/order, stroke color, swipes, Undo, separate Paint save/reload, Clear/Home confirmations, corruption, and unchanged NVS. |
| SDL2 emulator build and interactive launch | Current full-suite run rebuilt the candidate emulator at `/tmp/tamapoke-v324-candidate-fresh/tools/emu/tamapoke-emu`. | Launch with `cd /tmp/tamapoke-v324-candidate-fresh/tools/emu && ./tamapoke-emu`; click maps to touch and drag maps to swipe. Hardware is stubbed. |
| Manual v3.24 UI walkthrough | Observed first-run region/starter/hatch, pet idle/hatch/feed/drink/sleep/wake states, main menu, Pokédex, Gym/LAN Battle navigation, one Wild battle turn and Run confirmation, plus Paint V4 palette, point painting, Undo, Clear Cancel/Keep/Clear Now, and Home Stay/Exit. No corrupt or clipped art was seen in reviewed screens. | Emulator visual/interaction evidence only, not physical display/touch/audio validation. Long freehand Paint drag was inconclusive because touch injection may be too brief. The 18 species gaps remain outside the visible Bulbasaur interaction path. |
| Manual hit-target finding | Reproduced on the prior emulator: tapping visible home-floor mess opened the Gym picker. The sprite overlaps the Battle side-button's expanded hitbox. | Current focused `touch_test` passes: mess tap does not open Gym, Battle center remains tappable, and Gym progression still works. |
| Paint boundary regression | Current `paint_test` verifies a fast inside-to-outside drag reaches the circular edge without drawing outside; the full suite passes it. | Earlier temporary stress work found the defect; persistent regression coverage is now in `paint_test.cpp`. |
| Readability correction | Gym disabled/progress labels and Pokédex counts now use darker muted plum text. | Source and host suite verified; local Gym and Pokédex captures were reviewed at 466 × 466 and remain legible within the approved cream/plum palette. |
| Paint review frames | Four 466 × 466 PNG captures: main view, expanded palette, Clear confirmation, and Home confirmation. | Captures contain Paint UI only; no family names or unverified character artwork. Stored in ignored local review storage. |
| ESP32-S3 firmware compile | Current clean candidate compile exited 0 with the pinned FQBN. App: 1,867,719/3,145,728 bytes (59%); globals: 82,100/327,680 bytes (25%). **56 warnings, 0 project-source warnings**; all warnings are from pinned GFX, ESP32 HAL and TinyUSB sources. | Cached local Arduino CLI 1.6.0 and ESP32 core 3.3.10; clean output path `/tmp/tamapoke-v324-candidate-fresh/firmware-clean`. Firmware app SHA-256 `6f598e4e831d7996ecd57b6b570b74c70ebd46b1dd4e204f14e72aba24e8dd86`; merged image SHA-256 `86d420e955adfc0ac10b9ad05c13b74340cbdf0be604254d9b67f7aa62040380`. Software compilation only; not a flash or hardware test. |

The code-level Paint tests run firmware sources against emulator hardware stubs. They do not establish touch feel, real SD persistence, display timing, audio, power, physical fit, battery safety, child use, or device acceptance.

## Current verification run

- `bash tools/emu/tests/run.sh`: 48 suites passed, 0 failed on the current candidate, including `visual_test` for Gym and Pokédex text. Its negative control failed with the old low-contrast colors; the restored candidate then passed.
- Clean `arduino-cli --config-file ... compile --warnings=all --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB --build-path /tmp/tamapoke-v324-candidate-fresh/firmware-clean /tmp/tamapoke-v324-candidate-fresh/target/TamaPoke`: exit 0. It emitted 56 pinned dependency warnings and zero project warnings; app uses 59% flash and globals use 25% RAM.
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
