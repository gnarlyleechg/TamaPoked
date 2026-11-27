# Verification status

## Fresh checks in this migration

| Check | Result | Scope and limitation |
|---|---|---|
| Repository baseline | Local `main` and GitHub `main` both reported `6cd04669572fb2980d8520a74ed7f5a4c86dbadb` at task start. | Read-only comparison; remote SHA is refreshed at closeout in `STATUS.md`. |
| WSL2 environment | Ubuntu 24.04.5 LTS, x86_64, GCC 13.3.0, SDL2 2.30.0. | Existing verified WSL environment; no packages installed. |
| Existing emulator suite | `bash tools/emu/tests/run.sh`: 35 suites passed, 1 failed (`sprite_test`). | Clean Linux clone pinned to `main` SHA above. `sprite_test` lacked `tools/sdcard/mons` generated assets: 0 loaded, 809 missing. Assets are ignored/not in the public clone. All other suites completed and passed. |
| SDL2 emulator build/headless capture | `tools/emu/tests/run.sh` built the emulator; `tamapoke-emu --shot main` wrote a 466 × 466 PPM. | Emulator identified firmware v3.11. No sprite pack or thumbnails were present. This is host simulation, not ESP32 firmware compilation or board behavior. |
| Paint reference layout/source | Screenshot visually matches the circular canvas, Color control, size controls, and curved bottom tool row; source inspection found 22 swatches, clear/exit dialog markup and handlers, and no children's names. | Static source and visual inspection only. Browser access rejected the local `file:` URL; no interactive browser test was performed. Standalone Exit signals an embedding page or uses browser history; it does not implement an integrated game home screen by itself. |

The full local-only WSL command output is retained under the ignored local verification area. The temporary Linux clone's tracked worktree remained clean after the check.

## Historical software evidence from the recovered records

- The 25 Nov record reports a pinned ESP32-S3 compile at PR #6 code commit `3a6dfae92e020b9ee08fc2da6c97fd7dc2df9bc4` and 46/46 host suites at test head `af929dcb61abeff511a2e3fd98c8b79657688058`. This migration did not reproduce those checks on PR #6.
- That record reports 790 sprites loaded and 19 absent in its checked fixture pack, plus selected battle, save, shop, item, and RUN checks. These results apply to that candidate and fixture.
- PR #8 is separate and has no recorded firmware compile, emulator run, SD test, persistence test, or board test.

## Historical digital CAD evidence

The private R6 records report geometry, assembly/retention, lead-path, margin, vendor-interface, preview, and related checks under pinned Python/build123d/trimesh versions. A measurement-intake utility reports 8/8 synthetic self-tests but returned INCOMPLETE with 22 USB-only measurement fields missing and build approval false. This migration did not rerun those CAD checks.

## Not verified

- No current ESP32 target firmware compile was run in this task.
- No board was flashed or exercised; no physical device, touch, audio, battery, SD, or save-recovery behavior was verified.
- The Paint HTML was not dynamically exercised because the browser policy rejected the local-file URL.
- No R6 print, physical fit, battery connection/charging, child-use test, or safety signoff occurred.
- No art-rights or distribution approval was granted.
