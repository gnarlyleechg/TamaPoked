# Verification status

## Current integration candidate

- Repository: `gnarlyleechg/TamaPoked`
- Branch: `codex/tamapoke-paint-integration-2026-11-27`
- Full-game source base: PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3`
- Paint source commit: `d42284197145c7b475279746ddf52aad527b662b`
- Public `main` remained at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb` in the read-only closeout check.
- Synchronization state: `LOCAL ONLY`.

| Check | Result | Scope and limitation |
|---|---|---|
| Generated emulator sprite fixtures | `python3 tools/unpack_emulator_assets.py --out tools/sdcard/mons web/sprites-*.pak` restored 1,580 loose assets in an ignored clean snapshot. | Local fixture generation only; no new art or generated assets were committed. The sprite audit loaded 790 species and identified 19 assets absent from the available source pack. This is not a complete 809/809 art pack. |
| Complete WSL2 SDL/native suite | `bash tools/emu/tests/run.sh`: 47 suites passed, 0 failed. | Run from a clean Git archive of the integration commit in WSL2 Ubuntu 24.04.5, x86_64, GCC 13.3.0, SDL2 2.30.0. Includes the existing game tests and Paint integration regression. |
| Paint regression | `bash tools/emu/tests/run.sh paint_test`: 1 suite passed, 0 failed. | Covers menu entry, sleep wake, pet-care isolation, circle clipping, 22 palette values/order, stroke color, swipes, Undo, no-SD save, separate Paint save/reload, two-step Clear and cancellation, Home Stay/Exit, corrupt data and unchanged NVS. The complete suite also includes this test. |
| SDL2 emulator build | `bash tools/emu/build.sh` succeeded from the clean archive; firmware identifies as v3.24. | Hardware is stubbed. WSL `DISPLAY` and `WAYLAND_DISPLAY` are unset, so an interactive window was not launched in this environment. The local SDL2 executable and source/assets remain under ignored `local-only/`. |
| Paint review frames | Four 466 × 466 PNG captures were generated from the firmware framebuffer: main view, expanded palette, Clear confirmation, and Home confirmation. | Captures contain only Paint UI; no family names or unverified character artwork. Stored under ignored `local-only/review/`. |
| ESP32-S3 firmware compile | Passed with Arduino CLI 1.6.0, ESP32 core 3.3.10, GFX Library for Arduino 1.6.9, SensorLib 0.5.1, XPowersLib 0.3.3, and U8g2 2.36.19. | arduino-cli compile --warnings all --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB from the clean, folder-correct Git archive. 106 warning lines, 0 errors; app 1,867,415/3,145,728 bytes (59%), globals 82,100/327,680 bytes (25%). Log and binary remain local-only. Compile success does not prove board behavior. |

The code-level Paint tests run firmware sources against emulator hardware stubs. They do not establish touch feel, real SD persistence, display timing, audio, power, physical fit, battery safety, child use, or device acceptance.

## Historical migration baseline

The initial recovery migration used public `main` at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`. Before Paint integration, its clean WSL2 run had 35 passing suites and one `sprite_test` failure because generated sprites were absent. A later clean PR #6 baseline, after local fixture generation, had 46 passing suites. These are historical baselines; the 47-suite result above is the current integrated candidate.

## Historical CAD and hardware evidence

The private R6 records report digital geometry, assembly/retention, lead-path, margin, vendor-interface and preview checks under their recorded tool versions. A measurement-intake utility reported 8/8 synthetic self-tests but returned INCOMPLETE with 22 USB-only measurement fields missing and build approval false. This task did not rerun those CAD checks.

## Not verified

- The current firmware has not been flashed or exercised on a board.
- Physical display/touch, audio, battery, charging, enclosure fit, temperature, serviceability, child use, and safety signoff remain unverified.
- The battery remains disconnected; the pack/charger identity and recorded 4.221 V versus 4.2 V discrepancy remain unresolved.
- Per-file art rights and full sprite/action coverage are incomplete.
- No purchase, paid service, GitHub Actions run, remote branch, PR, or merge occurred.