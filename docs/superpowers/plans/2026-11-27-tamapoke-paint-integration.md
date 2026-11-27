# Paint V4 integration plan

## Repository and baseline

- Repository: `gnarlyleechg/TamaPoked`.
- Existing checkout at assignment start: `codex/tamapoke-recovery-migration-2026-11-27` at `b3d681175f2ac8521c7f0a7b17d06492f875c12f`; it remains clean and unchanged.
- Source base: PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3`; local branch: `codex/tamapoke-paint-integration-2026-11-27`.
- Read-only remote baseline: PR #6 remains at `7d904449cd186eedaabe51a8157b24186747e6d3`; public `main` was verified at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb` at assignment start.
- Migrated knowledge records are carried forward as local commit `e656c79` with the README conflict resolved by retaining PR #6 feature text and adding documentation links.
- WSL2 baseline: Ubuntu 24.04, GCC 13.3.0, SDL2 2.30.0. Existing bundled fixture extraction: 1,580 loose files in the ignored local test area; 790 usable species sprites and 19 absent in the candidate's sprite test.
- Baseline check: clean Linux snapshot from `git archive`, `bash tools/emu/tests/run.sh` → 46 suites passed, 0 failed.

## Execution

1. Add a narrow Paint regression suite and wire it into the existing emulator harness. Run it before source changes and retain the expected red result.
2. Selectively port the Paint screen and separated SD/emulator persistence from the older implementation. Integrate the menu/screen routing into PR #6, append six-language ASCII translations, and adapt the renderer and touch bounds to the approved V4 controls and circular canvas.
3. Make the regression suite pass, including negative controls for outside-circle drawing, clear/home cancellations, first touch after wake, corrupt/missing storage, deletion only after Clear Now, and ordinary menu navigation. Keep the existing pet and save tests unchanged.
4. Run all WSL2 suites and capture the Paint main screen, expanded palette, Clear confirmation, and Home confirmation from the emulator framebuffer. Build the SDL2 emulator; interactive launch is conditional on WSLg/display availability.
5. Use the repository's exact ESP32-S3 FQBN, Arduino ESP32 core, and library versions for a local compile. Do not invoke Actions, flash a board, connect a battery, or perform physical testing.
6. Update `STATUS.md`, `HANDOFF.md`, `ROADMAP.md`, the knowledge base/backlog, design-decision log, verification status, and device checklist. Keep screenshots, restricted assets, the recovery archive, and generated sprites local-only. Preserve the Pokeball-style PETG design, battery-disconnected gate, and open child-safety review.
7. Inspect the complete diff/history and report `LOCAL ONLY`; do not push, open a PR, merge, or trigger Actions.

## Stop conditions

- Any changed existing game behavior or pet NVS layout.
- Any artwork/asset rights uncertainty that would require adding recovered content.
- A test failure caused by the selected baseline or a failed ESP32 compile that cannot be resolved without changing unrelated firmware.
- Physical verification remains a later approved device task.
## Closeout record

- The selected PR #6 base at `7d904449cd186eedaabe51a8157b24186747e6d3` now carries integrated Paint V4 source at `d42284197145c7b475279746ddf52aad527b662b`; PR #8 and the local Paint build-fix remain separate.
- WSL2 clean-archive run: 47 suites passed, 0 failed. The 1,580 generated sprite fixtures were local-only; 790 species sprites loaded and 19 source-pack sprites remain absent.
- The SDL2 emulator built from the integrated commit. Four local-only PNG captures show Paint's main view, quick palette, Clear prompt, and Home prompt. WSLg/display variables are absent, so an interactive window was not launched in this environment.
- The pinned ESP32-S3 compile is recorded in `docs/tamapoke/VERIFICATION_STATUS.md` after completion.
- Synchronization remains `LOCAL ONLY`; no remote branch, PR, Actions run, merge, flash, battery connection, or physical test occurred.
