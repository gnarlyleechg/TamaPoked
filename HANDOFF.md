# Engineering handoff

## Objective and current state

Import the recovery package, preserve the existing TamaPoke engineering state, select a complete game base, and integrate only the approved Paint activity. The source baseline is `d42284197145c7b475279746ddf52aad527b662b`, based on PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3`. Assignment-start HEAD was `021a884da957fb2242df590ad4b6fe734da6ab65`. The separate local review branch is `codex/tamapoke-v324-development-candidate-2026-11-27`, based on that same HEAD. Current work remains local-only.

## Previously integrated source baseline and current records

- paint_game.cpp/.h: V4 circular Paint renderer, touch controls, separate Paint persistence, Clear/Home prompts, validation and save recovery.
- TamaPoke.ino: menu route and screen/lifecycle integration; existing pet/game behavior retained.
- i18n.cpp/.h: Paint labels appended for the existing languages.
- tools/emu/tests/paint_test.cpp, test runner and emulator touch/menu coverage: Paint regression and menu routing.
- docs/tamapoke/, root ROADMAP.md, STATUS.md, and this handoff: recovered project knowledge, accepted/rejected decisions, product milestones, verification evidence, and continuation.

The current continuation is authorized for local source work and local commits without a PR. It changes the Battle/mess hit test, Paint boundary clipping, secondary Gym/Pokédex text color, compiler warnings and diagnostics, generated dex sentinel initialization, SensorLib API use, and focused regressions. Changes remain in the working diff because the shared `.git` worktree metadata is read-only here (`git add` could not create `index.lock`). The current complete suite and clean target build both pass.

The original public main remains at 6cd04669572fb2980d8520a74ed7f5a4c86dbadb. PR #8 and the local Paint build-fix branch remain separate. Recovery contents, generated sprite files, preview images, build logs, and the new firmware image stay under ignored local-only storage.

## Verified commands and results

- SpriteCollab review recovered credited #668 Pyroar normal and shiny sheets in addition to the earlier #741 recovery. The existing packer generated local `p668.bin` and `ps668.bin`; the fixture contains 792 normal packs, 791 shiny pack files, and 809 thumbnail slots. Seventeen normal species packs remain absent: 514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, and 765. Original source sheets, credit files, and the CC BY-NC license text are local in the ignored review fixture; no asset was added to Git.
- `bash tools/emu/tests/run.sh` from `/tmp/tamapoke-v324-development-candidate-20261127-02`, a Linux-native clean archive: **47 suites passed, 0 failed**. `sprite_test` loaded 792 packs and reported 17 missing; `walk_test` verified Paint menu routing; the full suite includes existing Paint regressions.
- Current candidate `bash tools/emu/tests/run.sh`: **48 suites passed, 0 failed**. Coverage includes touch overlap, paint edge clipping, and the visual framebuffer assertions; the visual test failed when the old colors were temporarily substituted and passed after restoration.
- The run rebuilt the SDL2 emulator in Linux-native `/tmp/tamapoke-v324-candidate-fresh/tools/emu/tamapoke-emu`. Launch with `cd /tmp/tamapoke-v324-candidate-fresh/tools/emu && ./tamapoke-emu`; the updated Gym/Pokédex text was reviewed in local 466 × 466 emulator captures and remains legible within the approved cream/plum palette.
- Manual v3.24 WSLg review covered pet care and visible animation states, menu/Pokédex/Gym navigation, Wild battle and Run confirmation, and Paint V4 palette/paint/Undo/Clear/Home flows. Screens observed rendered without sprite corruption or clipping.
- A temporary Paint stress check passed a one-frame 306-pixel stroke without gaps and an exact-edge stroke without outside bleed. A fast drag from inside the circle to outside fails to paint the final segment to the edge. The temporary test source was restored; the log is preserved in ignored `local-only/review-v324-paint-current/artifacts/paint-stress.log`.
- Current clean pinned ESP32-S3 compile exited 0 using cached Arduino CLI 1.6.0 and ESP32 core 3.3.10. App 1,867,719/3,145,728 bytes (59%); globals 82,100/327,680 bytes (25%). It emitted 56 pinned GFX/ESP32 HAL/TinyUSB warnings and zero project-source warnings. App SHA-256 `6f598e4e831d7996ecd57b6b570b74c70ebd46b1dd4e204f14e72aba24e8dd86`; merged image SHA-256 `86d420e955adfc0ac10b9ad05c13b74340cbdf0be604254d9b67f7aa62040380`.

Four 466 × 466 Paint captures are in ignored local-only review storage. The fresh emulator source, build, sprite fixtures, save, target log, and firmware output are also in ignored local-only storage. The review window boots v3.24, reports 809 thumbnails, and uses its own save file.

## Limits, decisions, and safety

- Host suites and target compilation are software evidence only. No board was flashed or operated; no battery was connected; no physical or child-use testing or safety signoff occurred.
- Keep battery disconnected pending exact pack/charger identification and qualified review of the 4.221 V/4.2 V discrepancy.
- Keep the 17 remaining normal sprite gaps and any art without verified rights local. No assets were published.
- Battle/mess overlap correction now prevents taps within a visible poop sprite bound from opening Gyms; `touch_test` covers both the mess and Battle button center.
- Paint outside-jump handling now binary-searches the final in-circle point and appends it; `paint_test` checks edge pixels and no outside bleed.
- Gym ladder disabled/progress labels and Pokédex region/gallery counts use darker muted text. Local emulator captures confirmed legibility and visual hierarchy at 466 × 466.
- Confirmed format, dex sentinel, enum, volatile, deprecated SensorLib, unused-code, bounded-format, and touch-coordinate warnings are addressed in source. The clean target compile passed with zero project warnings; its 56 warnings are from pinned upstream GFX, ESP32 HAL, and TinyUSB dependencies.
- The first current full-suite attempt passed 46 suites and failed `touch_test` because the new regression left Gym picker state changed. The test now restores prior state; the final corrected full suite passes all 48 suites.
- The owner now grants standing local-only source/test/commit authorization recorded in `AGENTS.md`; no PR, push, Actions, merge, or publication is authorized.
- Local 466 × 466 Gym and Pokédex emulator captures were reviewed; muted text remains legible within the approved palette.
- No paid service, push, new PR, merge, purchase, hardware flash, battery connection, or physical activity was initiated. Remote `kids-version` and `main` remained at their recorded SHAs.
- Synchronization closeout: **LOCAL ONLY**.

## Next task

Next: continue authorized source checks for the 17 sprite gaps and keep unavailable or restricted artwork local. Physical acceptance remains out of scope; battery stays disconnected.
