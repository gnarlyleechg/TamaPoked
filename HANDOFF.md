# Engineering handoff

## Objective and current state

Import the recovery package, preserve the existing TamaPoke engineering state, select a complete game base, and integrate only the approved Paint activity. Current branch is codex/tamapoke-paint-integration-2026-11-27, based on PR #6 at 7d904449cd186eedaabe51a8157b24186747e6d3. Paint source commit is d42284197145c7b475279746ddf52aad527b662b; this is a local-only review candidate, not a public release.

## Changed source and records

- paint_game.cpp/.h: V4 circular Paint renderer, touch controls, separate Paint persistence, Clear/Home prompts, validation and save recovery.
- TamaPoke.ino: menu route and screen/lifecycle integration; existing pet/game behavior retained.
- i18n.cpp/.h: Paint labels appended for the existing languages.
- tools/emu/tests/paint_test.cpp, test runner and emulator touch/menu coverage: Paint regression and menu routing.
- docs/tamapoke/, root ROADMAP.md, STATUS.md, and this handoff: recovered project knowledge, accepted/rejected decisions, product milestones, verification evidence, and continuation.

The original public main remains at 6cd04669572fb2980d8520a74ed7f5a4c86dbadb. PR #8 and the local Paint build-fix branch remain separate. Recovery contents, generated sprite files, preview images, and build outputs stay under ignored local-only storage.

## Verified commands and results

- python3 tools/unpack_emulator_assets.py --out tools/sdcard/mons web/sprites-*.pak: restored 1,580 generated files in a local snapshot; 790 species sprites loaded and 19 remain absent from the source pack.
- bash tools/emu/tests/run.sh from a clean WSL2 Git archive: 47 suites passed, 0 failed.
- bash tools/emu/tests/run.sh paint_test: 1 suite passed, 0 failed; covers menu entry, color order, circle clipping, care/NVS isolation, wake, save/reload, missing/corrupt data, Clear cancellations/final delete, and Home Stay/Exit.
- bash tools/emu/build.sh: SDL2 emulator built from the integrated candidate (v3.24). The current WSL session has no display variables, so manual interactive launch was unavailable.
- arduino-cli compile --warnings all --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB" <TamaPoke sketch>: passed with Arduino CLI 1.6.0, ESP32 core 3.3.10, GFX Library for Arduino 1.6.9, SensorLib 0.5.1, XPowersLib 0.3.3, and U8g2 2.36.19. There were 106 warning lines and 0 errors. Binary uses 1,867,415 bytes of the 3 MiB app partition; globals use 82,100 bytes. The compile log and firmware output remain local-only.

Four local Paint captures are under ignored local-only/review/. The SDL2 emulator and generated sprite fixtures are under ignored local-only/source-snapshot/. Captures contain only Paint UI and palette.

## Limits, decisions, and safety

- Host suites and target compilation are software evidence only. No board was flashed or operated; no battery was connected; no physical or child-use testing or safety signoff occurred.
- Keep battery disconnected pending exact pack/charger identification and qualified review of the 4.221 V/4.2 V discrepancy.
- Keep the 19 missing sprites and any art without verified rights local. No assets were published.
- No paid service, Actions workflow, remote branch, PR, merge, purchase, or physical activity was initiated.
- Synchronization closeout: **LOCAL ONLY**.

## Next task

Review the Paint frames and local branch, then complete per-file asset provenance/missing-sprite review and exact Waveshare SKU/component measurement intake. The device checklist remains a later, approval-gated task.