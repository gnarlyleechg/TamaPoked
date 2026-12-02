# Engineering handoff

## Objective and current state

Import the recovery package, preserve the existing TamaPoke engineering state, select a complete game base, and integrate only the approved Paint activity. The source baseline is `d42284197145c7b475279746ddf52aad527b662b`, based on PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3`. Original assignment-start HEAD was `021a884da957fb2242df590ad4b6fe734da6ab65`. The 2026-11-28 continuation began at HEAD `d3b35cf4c3b1da94a93f84aa214e7077b59a8a10` on `codex/tamapoke-v324-development-candidate-2026-11-27`; latest firmware/test source commit is `4e80f59` (NVS retry fix), preceded by `b85d8f3` and `52bd58a`. Subsequent handoff and verification updates are also committed locally. The latest read-only remote SHAs from the prior closeout were `kids-version` `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43` and `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`. Current work remains local-only; GitHub DNS was unavailable during this continuation, so remote SHAs were not refreshed.

## Previously integrated source baseline and current records

- paint_game.cpp/.h: V4 circular Paint renderer, touch controls, separate Paint persistence, Clear/Home prompts, validation and save recovery.
- TamaPoke.ino: menu route and screen/lifecycle integration; existing pet/game behavior retained.
- i18n.cpp/.h: Paint labels appended for the existing languages.
- tools/emu/tests/paint_test.cpp, test runner and emulator touch/menu coverage: Paint regression and menu routing.
- docs/tamapoke/, root ROADMAP.md, STATUS.md, and this handoff: recovered project knowledge, accepted/rejected decisions, product milestones, verification evidence, and continuation.

The current continuation is authorized for local source work and local commits without a PR. It changes the Battle/mess hit test, Paint boundary clipping, secondary Gym/Pokédex text color, compiler warnings and diagnostics, generated dex sentinel initialization, SensorLib API use, pet NVS write-result handling/retry, and focused regressions. These changes are committed locally; the complete suite and pinned target build pass. No remote action was taken.

The original public main remains at 6cd04669572fb2980d8520a74ed7f5a4c86dbadb. PR #8 and the local Paint build-fix branch remain separate. Recovery contents, generated sprite files, preview images, build logs, and the new firmware image stay under ignored local-only storage.

## Verified commands and results

- SpriteCollab review recovered credited #668 Pyroar normal and shiny sheets in addition to the earlier #741 recovery. The existing packer generated local `p668.bin` and `ps668.bin`; the fixture contains 792 normal packs, 791 shiny pack files, and 809 thumbnail slots. Seventeen normal species packs remain absent: 514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, and 765. Original source sheets, credit files, and the CC BY-NC license text are local in the ignored review fixture; no asset was added to Git.
- Historical Linux-native baseline `bash tools/emu/tests/run.sh`: 47 suites passed; it predates the current defect fixes.
- Latest current-candidate `bash tools/emu/tests/run.sh`: **50 suites passed, 0 failed** from Linux-native WSL2 storage. It rebuilt the SDL2 emulator and covers touch overlap, Paint boundary clipping, a long fast stroke between sparse samples, save-backup recovery/fault handling, pet NVS write failures/retries, and framebuffer readability.
- `nvs_write_test` passes its first-boot marker and field-write failure controls, confirms pending state and one-minute retry throttling, then reloads the successfully retried value.
- Focused `bash tools/emu/tests/run.sh paint_test`: **1 suite passed, 0 failed**. It checks long sparse-sample stroke continuity, edge clipping, and whole-stroke Undo in addition to existing palette, save/reload, confirmation, corruption, and NVS-isolation behavior.
- New `backup_test` exercises the actual `backupsd.cpp` against an SD fault-injection test double: missing SD, newest/previous generation rotation, corrupt-newest fallback, short write, failed final rename, and deleting only managed backup files. It passed within the full suite.
- The current candidate emulator is built in Linux-native `/home/justinlabove/tamapoke-review-b85d8f3/tools/emu/tamapoke-emu`. Launch with `cd /home/justinlabove/tamapoke-review-b85d8f3 && tools/emu/tamapoke-emu --scale 1 --save review.nvs --sprites tools/sdcard/mons`; it uses an isolated review save and the local sprite fixture. Gym/Pokédex text remains legible in the reviewed 466 × 466 captures.
- Manual v3.24 WSLg review covered pet care and visible animation states, menu/Pokédex/Gym navigation, Wild battle and Run confirmation, and Paint V4 palette/paint/Undo/Clear/Home flows. Screens observed rendered without sprite corruption or clipping.
- A temporary Paint stress check passed a one-frame 306-pixel stroke without gaps and an exact-edge stroke without outside bleed. A fast drag from inside the circle to outside fails to paint the final segment to the edge. The temporary test source was restored; the log is preserved in ignored `local-only/review-v324-paint-current/artifacts/paint-stress.log`.
- Fresh pinned ESP32-S3 compile exited 0 using cached Arduino CLI 1.6.0 and ESP32 core 3.3.10. Program 1,868,723/3,145,728 bytes (59%); globals 82,108/327,680 bytes (25%). The saved build log contains 56 dependency warnings and zero project-source warnings. App SHA-256 `2fa90eaf68e0489ee2b05432d8a858bcfa502348caeabcfae050e43a72607ad3`; merged image SHA-256 `aecd2326bd18f38c4dab37a950e80a3046e073a1a3a553a327ce6ecfd9cbb08f`. The log and candidate-specific binary images are ignored under `local-only/review-v324-paint-current/verification-20261128/`; compile only, no flash.
- The user-approved enclosure research is captured locally at `local-only/review-v324-paint-current/hardware-compatibility-2026-11-28.md`. Public board specs and private R6 digital evidence are kept distinct; no private CAD or artwork is copied into Git.

Four 466 × 466 Paint captures are in ignored local-only review storage. The fresh emulator source, build, sprite fixtures, save, target log, and firmware output are also in ignored local-only storage. The review window boots v3.24, reports 809 thumbnails, and uses its own save file.

## Limits, decisions, and safety

- Host suites and target compilation are software evidence only. No board was flashed or operated; no battery was connected; no physical or child-use testing or safety signoff occurred.
- Keep battery disconnected pending exact pack/charger identification and qualified review of the 4.221 V/4.2 V discrepancy.
- Keep the 17 remaining normal sprite gaps and any art without verified rights local. No assets were published.
- Battle/mess overlap correction now prevents taps within a visible poop sprite bound from opening Gyms; `touch_test` covers both the mess and Battle button center.
- Paint outside-jump handling now binary-searches the final in-circle point and appends it; `paint_test` checks edge pixels and no outside bleed.
- Gym ladder disabled/progress labels and Pokédex region/gallery counts use darker muted text. Local emulator captures confirmed legibility and visual hierarchy at 466 × 466.
- Confirmed format, dex sentinel, enum, volatile, deprecated SensorLib, unused-code, bounded-format, and touch-coordinate warnings are addressed in source. The clean target compile passed with zero project warnings; its 56 warnings are from pinned upstream GFX, ESP32 HAL, and TinyUSB dependencies.
- Historical test-fixture failure: the earlier touch regression left Gym picker state changed. It now restores the prior state; the latest full suite passes all 50 suites.
- The owner now grants standing local-only source/test/commit authorization recorded in `AGENTS.md`; no PR, push, Actions, merge, or publication is authorized.
- Local 466 × 466 Gym and Pokédex emulator captures were reviewed; muted text remains legible within the approved palette.
- No paid service, push, new PR, merge, purchase, hardware flash, battery connection, or physical activity was initiated. Remote `kids-version` and `main` remained at their recorded SHAs.
- Synchronization closeout: **LOCAL ONLY**.

## Next task

Next: continue the emulator quality pass on the current local build, especially pet/battle progression and Paint multi-segment save/reload. Continue the 17-pack source search only where per-file reuse rights can be established; maintain the separate enclosure acceptance record. Physical tests remain outside scope; battery stays disconnected.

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

## Latest continuation — 2026-11-28

- Current branch and source commit: `codex/tamapoke-v324-development-candidate-2026-11-27` at `becfa460d7d57dbdbc07a056823a8c81720724ee`; **LOCAL ONLY**.
- `saveImport()` now rejects known-key type mismatches, invalid boolean encodings, and strings that cannot fit the firmware buffer before clearing NVS. Tests cover a forged `nick` type and invalid `init` boolean, including unchanged emulator NVS on rejection.
- ESP Clang 21.1.3 / Xtensa GCC 15.2.0 header syntax check (`-Wall -Wextra -fsyntax-only`) passed for `save.cpp` and `tools/emu/tests/save_test.cpp`; `git diff --check` passed. Regression execution and the pinned Arduino firmware build remain unverified because WSL2 returns `WSL_E_ACCESSDENIED` and Arduino CLI/PlatformIO are unavailable. GitHub DNS also prevented refreshing remote SHAs; last confirmed values are in `STATUS.md`.
- No physical testing, battery connection, flashing, paid services, or remote changes.
- Next: restore the verified WSL2 build environment, run focused and complete regressions, then rebuild the pinned ESP32-S3 firmware. Keep all work local.

## Save-export integrity continuation — 2026-11-28

- Current local source commit: `d0bbf1cdbd0ef00158bf2ae2fd6edfd137f8672e`; branch `codex/tamapoke-v324-development-candidate-2026-11-27`; **LOCAL ONLY**.
- Export now fails closed on oversized or unreadable stored blobs and strings rather than silently omitting or truncating save fields. Regression coverage was added for both cases. Pinned Arduino-ESP32 3.3.10 Preferences source confirms the relevant length and failure return behavior.
- ESP Clang 21.1.3 / Xtensa GCC 15.2.0 header syntax check with `-Wall -Wextra -fsyntax-only` passed for changed save code and tests; `git diff --check` passed. Runtime regressions and firmware build remain pending because WSL2 returns `WSL_E_ACCESSDENIED`, and Arduino CLI/PlatformIO are unavailable.
- GitHub read-only API refreshed remote heads: `kids-version` `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43`, `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`. Official SpriteCollab source-path checks found no credit files for the 17 listed missing packs; no artwork was imported.
- Next task: run focused save regressions, the full native suite, and the pinned target compile from the verified WSL2 environment. No hardware or batteries connected; no remote changes.

## Duplicate-field save guard — 2026-11-28

- Current source/test HEAD at implementation close: `91e20b339f80c9fde03bc3983420251727921390`, local branch `codex/tamapoke-v324-development-candidate-2026-11-27`.
- Known duplicate backup records now fail validation before NVS mutation; regression covers a checksum-valid duplicate key and unchanged emulator storage. The available Xtensa-targeted Clang syntax check (`-Wall -Wextra -fsyntax-only`) and `git diff --check` passed. No runtime suite ran.
- WSL2 returns `WSL_E_ACCESSDENIED`; emulator, regression execution, and pinned firmware build remain pending. Remote branch SHA values are refreshed in STATUS.md; no remote changes.
- Next: execute focused and full native regressions and compile the pinned target when WSL2 is available. Physical testing remains out of scope.

## Verified baseline — 2026-11-29

- HEAD `42f6bef` is now runtime-verified: focused save/backup/NVS suites pass, full native suite **50 passed, 0 failed**, pinned ESP32-S3 compile exit 0 (59% program, 25% globals, 0 project-source warnings). Exact numbers and hashes are in STATUS.md. The earlier WSL2 blocker is cleared.
- Working method that succeeded: export HEAD with `git -c core.autocrlf=false archive` (a CRLF export breaks `run.sh` under WSL), run from Linux-native storage, build with the cached `~/.cache/tamapup-rc-compile-20261127/arduino-cli.yaml`.
- Still open: 17 sprite packs without credited source; hardware, battery and enclosure acceptance unchanged. Living Companion V1 is at the creative review checkpoint; nothing implemented.

## Living Companion V1 — 2026-11-29

- Source `879c28e` (local only), after verified baseline `42f6bef` and docs `99876e5`. Full suite 52/52; pinned build exit 0, 1,872,575 B program (59%), 82,180 B globals (25%), 0 project warnings. Details and hashes: STATUS.md; design: `docs/tamapoke/LIVING_COMPANION_V1.md`.
- Files: new `companion.h` (pure decisions), glue in `TamaPoke.ino` (`behNext`, `drawPetPMD`, `drawNeedCue`, `companionLoop/Pet/Offer/Interrupt`), RAM-only hooks in `pet.h/.cpp`, runaway removed (`pet.cpp/.h`, console `RUN`/`ABANDON`, button), tests `companion_test`, `companion_flow_test` (needs the local sprite pack; reports SKIP without it), sfx log in `tools/emu/host_impl.cpp`, tooling `tools/emu/clips/` (record.sh, playable.sh).
- Stopped at the creative review checkpoint: do not extend to the other archetypes before Bulbasaur’s real behaviour is judged. Review questions: is POSE (open mouth) right for a gentle greeting; are the berry bubble and “z”s legible; should evolutions inherit the profile; want a yawn/glance/low-hop art pass.
- Next after approval: physical checks in `DEVICE_CHECKLIST.md` (Living Companion section) once hardware work is authorized; otherwise the remaining archetypes as new `profileFor()` rows.

## A2.2 Care recovery and interaction refinement — 2026-12-01

- Local branch `codex/tamapoke-v324-development-candidate-2026-11-27`, on `705a82a`; changes in `pet.h/.cpp`, `companion.h`, `TamaPoke.ino`, `companion_test.cpp`, `companion_flow_test.cpp`. Evidence and limits: STATUS.md.
- Full suite 52/52; pinned build exit 0. Not tested on hardware.
- Stopped at the creative review checkpoint. Open: the reboot loophole (needs a save change, deferred) and judging NOD as the greeting on the device.

## A3 Premium Bulbasaur — 2026-12-01

- Local branch `codex/tamapoke-v324-development-candidate-2026-11-27` on top of `2797b89`. New: `premium.h`, `tools/premium/`, `premium_test`, `premium_flow_test`; edited `TamaPoke.ino`, `sdmon.cpp`, emulator stubs and clip recorder. Evidence and numbers: STATUS.md; decisions: `docs/tamapoke/PREMIUM_ARTWORK.md`.
- To run it: copy `q001.bin` into the SD `/mons/` folder (emulator: `tools/sdcard/mons/`). The art source is local-only under `local-only/premium-bulbasaur/` (`build.py pack` rebuilds the pack from `rig.py` + `anims.py`).
- Stopped at the creative review checkpoint. Open: judge the art on the real display; Bulbasaur evolutions; reusing the rig approach for Charmander, Squirtle and Pikachu; measuring SD load time and frame cost on hardware once hardware work is authorized.

## A3.1 Premium Bulbasaur refinement — 2026-12-01

- Local branch `codex/tamapoke-v324-development-candidate-2026-11-27`, on top of A3 (`682b1bf`; tag `a3-premium-bulbasaur`). Source: `local-only/premium-bulbasaur/` (`rig.py` + `brush.py` + `anims.py`; `build.py pack` regenerates `q001.bin`; `a3_checkpoint/` holds the previous art). Committed: `premium.h` (walk pace constants, `Director::holding()`), `TamaPoke.ino` (header text edge, bath bubbles, walk pace), tests, packer tolerance knob.
- Stopped at the creative review checkpoint: Ivysaur, Venusaur and other species are not started. Open: judge the refined art on the real display; PSRAM headroom check; decide whether the vector approach is the production standard or whether hand-painted key art is wanted for the remaining species.

## A3.2 Kanto starters — grass and fire checkpoint — 2026-12-01

- Local branch `codex/tamapoke-v324-development-candidate-2026-11-27`, on A3.1 `2d88ac9`. Committed: `premium.h` (stride in header, measured floor band, `Mask`/`silhouette`/`blitShape`, director priming fix), `TamaPoke.ino` (`startEvolution`, premium evolution flash and celebration, per-pack walk pace and floor band), `pack_tpk3.py` (`walk_px`), tests, `companion_clips.cpp` (`SPECIES=<dex>`, `evolve` scenario). Evidence: STATUS.md.
- Art source (local only): `local-only/premium-kanto/` — `python buildsp.py <species> pack` writes `out/<species>/q00N.bin`; copy it into `tools/sdcard/mons/`. In-game review: `bash krecord.sh <dex...>` (WSL) → `~/premium-work/kreview/<dex>/`.
- Next: the water family (Squirtle, Wartortle, Blastoise) to the same bar, then the consolidated review package. Hardware checks remain unauthorized.

## Resume here (after the 2026-12-01 worktree loss) — supersedes the paths above

- Never develop in `~/.codex/worktrees` again. Game: `C:\Users\Justin.LaBove\Development\TamaPoked-A32` (git worktree of `Development\TamaPoked`, branch `claude/tamapoke-a32-kanto-2026-12-01`). Restricted art: `C:\Users\Justin.LaBove\Development\TamaPoke-PrivateArt` (local git, never pushed) — read its `LEDGER.md` first.
- WSL commands (from the art repo): `bash premium-kanto/k.sh <species> master|grid|preview|pack`, `bash premium-kanto/kpack.sh <species...>` (build + install into `tools/sdcard/mons`), `bash tests.sh [filter]`, `bash tools/krecord.sh <dex...>`, `bash tools/pinned_build.sh`, `bash backup.sh <label>` (run at every checkpoint).
- A new species = one module in `premium-kanto/` on `quad.py` (four legs) or `biped.py` (two legs) plus a family effects file; add its dex to the ROSTER lists in `premium_test.cpp` and `premium_flow_test.cpp`.

## Gameplay expansion — 2026-12-01 (evening)

The roster is fixed at 36 premium species for the first release. Adding Pokémon is deferred, but the pipeline
above is unchanged.

**Gameplay modules (pure rules, host-tested):**
- `explore.h` — destinations, spots, finds and trips.
- `gifts.h` — daily gift, 24 treasures, favourite activity per archetype.

**Where it lives in `TamaPoke.ino`:**
- Explore is `actState` 4.
- `exploreMusicSync()` runs from `loop()`.
- `btlSyncFoePremium()` loads the premium foe only when free PSRAM passes the check.
- The gift box is drawn after the droppings.
- `drawTrainBuddy()` draws the companion in the three training games.

**Music:** `tools/gen_explore_music.py` writes `music_explore.h` (an original tune). `MUS_EXPLORE` selects it
in `audio.cpp`.

**Saves:** new keys `gday` (gift day) and `trsr` (treasure bits), both in `save.cpp` `SAVE_FIELDS`.

**Tests:** `explore_test`, `battle_visual_test`, `gifts_test` and `training_visual_test`, each with an optional
screenshot directory. Use `bash tools/shots.sh <test> <ENV>` in the art repo.
