# TamaPoke migration status

- Updated: 2026-11-27
- Synchronization: LOCAL ONLY — migration branch is not published.

## Repository checkpoint

- Repository: `gnarlyleechg/TamaPoked` (public; existing local checkout reused).
- Branch: `codex/tamapoke-recovery-migration-2026-11-27`.
- Assignment-start local HEAD: `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`.
- Assignment-start read-only GitHub `main` SHA: `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`.
- Closeout read-only comparison confirms GitHub `main` remains at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`.
- The task changes are documentation and a `.gitignore` boundary only. No game, firmware, artwork, CAD, or hardware changes were made.
- Closeout branch HEAD is reported in the final migration report. No publish approval was verified for this exact branch, so no remote branch was created or pushed.

## Migration result

The recovery ZIP is preserved intact under the ignored `local-only/` directory (SHA-256 `33E7B9767D4198AEB9274A46CC7E00EA0EBD3F6CF95FD90427005BD9970A9724`, 183 extracted files, 166 manifest data rows). See [migration audit](docs/tamapoke/MIGRATION_AUDIT.md), [project knowledge base](docs/tamapoke/README.md), [roadmap](ROADMAP.md), and [backlog](docs/tamapoke/DEVELOPMENT_BACKLOG.md).

## Current playable and approved artifacts

- The current public repository baseline is `main` v3.11. The SDL2 host emulator built and rendered a 466 × 466 headless frame during this migration.
- The latest approved Paint reference is the standalone quick-palette HTML v4 in `local-only/`; it is not integrated in the current public firmware. Static source/screenshot review passed, but interactive behavior was not run because browser policy rejected the local `file:` URL.
- A private v3.24 installer is only an owner-reported historical install. PR #6 and PR #8 remain separate open drafts; neither is a verified release.

## Fresh verification and limits

- Environment: WSL2 Ubuntu 24.04.5 LTS, x86_64, GCC 13.3.0, SDL2 2.30.0.
- Existing `bash tools/emu/tests/run.sh`: 35 suites passed; `sprite_test` failed because generated sprite assets were absent (`tools/sdcard/mons`: 0 loaded, 809 missing). No test was weakened and no asset pack was added.
- Headless emulator capture: succeeded, firmware v3.11, 466 × 466 PPM. This is host simulation only.
- Paint: 22 palette choices and required controls/dialog markup found; dynamic interaction and integrated return-to-game are not verified.
- No ESP32 target compile, board flash, physical test, print/fit check, battery connection/charge, child-use test, or safety signoff occurred.
- Detailed evidence is in [verification status](docs/tamapoke/VERIFICATION_STATUS.md); local-only command logs and Paint reference remain ignored.

## Immediate next task

Review existing public branch/PR metadata for privacy content before any future publication, then compare PR #6, PR #8, and the existing local Paint build-fix branch against the public `main` baseline without editing source. Produce an ancestry/conflict and feature matrix, then recommend one integration base for explicit owner review. Do not start Paint implementation until migration review is accepted.
