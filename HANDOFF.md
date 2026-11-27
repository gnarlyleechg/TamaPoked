# Engineering handoff

## Objective and current state

Import the supplied TamaPoke recovery package into the existing `TamaPoked` checkout, retain existing engineering work, keep restricted payloads local, and leave the repository ready for the next owner decision. This migration is complete as a local documentation checkpoint on `codex/tamapoke-recovery-migration-2026-11-27`, based on public `main` `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`.

The package is preserved under Git-ignored `local-only/`. Tracked project records are collected in [docs/tamapoke/README.md](docs/tamapoke/README.md); the [roadmap](ROADMAP.md) and [development backlog](docs/tamapoke/DEVELOPMENT_BACKLOG.md) establish next steps. No game behavior, firmware, artwork, CAD, or hardware was changed.

## Known-good baseline and candidate branches

- Public `main`: `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`, emulator identifies v3.11.
- PR #6: open draft, head `7d904449cd186eedaabe51a8157b24186747e6d3`; historical code/build and test revisions are documented in `VERSION_HISTORY.md`.
- PR #8: open draft, head `281e2a8026dc6952e5731876b9aaa148196f4830`, based on `kids-version`.
- Existing local branch `fix/paint-arduino-build-20261126`: `c18548d3f1637cb077eb907590c4b256780359e5`; kept separate and unchanged.
- Approved standalone Paint quick-palette v4: local-only HTML and screenshot; not integrated in public firmware.

## Evidence and limitations

WSL2 Ubuntu 24.04.5 with GCC 13.3.0 and SDL2 2.30.0 built the existing emulator. The suite reported 35 passing suites and one `sprite_test` failure due absent generated sprite assets (0 loaded, 809 missing). A headless capture produced a 466 × 466 PPM for firmware v3.11. Logs, script, and capture are under ignored `local-only/verification/`.

Paint markup and screenshot were reviewed statically. Browser policy rejected the local `file:` URL, so dynamic clear/save/exit, touch, and storage behavior remain unverified. Confirmed Exit in the standalone page delegates to an embedding parent or browser history; game-home return must be verified after firmware integration.

R6 remains digital CAD. No print, physical fit, board, battery, charging, child-use, or safety verification occurred. Keep the exact battery disconnected; confirm the pack and charge behavior and obtain qualified review before connection or charging. Preserve NVS and SD contents. Confirm art and derived enclosure rights before any distribution.

## Next task

Review public branch/PR metadata for privacy content before any future publication. Then prepare a read-only comparison of PR #6, PR #8, and the local Paint build-fix branch against the public baseline. Record ancestry, overlapping file changes, feature deltas, and relevant existing check evidence. Recommend an integration base. Keep the task source-read-only and do not begin additional game/Paint development until the owner accepts the migration checkpoint.

## Synchronization gate

At handoff, the read-only comparison confirmed GitHub `main` remains at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`. Verify the latest local HEAD and complete outgoing history; leave the result `LOCAL ONLY` unless the existing engineering synchronization gate explicitly approves this exact non-default branch. Do not create a remote branch, push, launch Actions, or merge automatically.
