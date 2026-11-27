# TamaPoke integration status

- Updated: 2026-11-27
- Synchronization: **LOCAL ONLY** — this integration branch was not published.

## Repository checkpoint

- Repository: gnarlyleechg/TamaPoked (public).
- Existing checkout at assignment start: branch `codex/tamapoke-recovery-migration-2026-11-27`, local HEAD `b3d681175f2ac8521c7f0a7b17d06492f875c12f`; retained clean and unchanged.
- Integration branch: codex/tamapoke-paint-integration-2026-11-27.
- Selected full-game base: PR #6 at 7d904449cd186eedaabe51a8157b24186747e6d3.
- Paint source commit: d42284197145c7b475279746ddf52aad527b662b.
- Read-only public main SHA at assignment start and closeout: 6cd04669572fb2980d8520a74ed7f5a4c86dbadb (unchanged).
- PR #6, PR #8, and fix/paint-arduino-build-20261126 remain separate; PR #8 and the local Paint build-fix supplied Paint-only reference work and were not merged wholesale.
- Recovery ZIP remains intact under the existing ignored local-only area (SHA-256 33E7B9767D4198AEB9274A46CC7E00EA0EBD3F6CF95FD90427005BD9970A9724; 183 extracted files, 166 manifest data rows).
- Public main and remote branches were not changed. No PR, push, Actions run, merge, or publication occurred.

## Integration result

The PR #6 full-game candidate (v3.24) now includes the approved quick-palette V4 Paint activity. Existing pet characters, animations, care, progression, saves, other playable games, approved game direction, Waveshare target, and R6 enclosure decisions are retained. Paint uses the large circular canvas, 22 colors, curved bottom controls, Clear/Home confirmations, and a separate Paint save file; it does not alter pet NVS. The separate full Creative Corner remains out of scope.

## Verified evidence

- WSL2 Ubuntu 24.04.5, x86_64, GCC 13.3.0, SDL2 2.30.0.
- Generated sprite fixtures restored only in ignored local snapshots: 1,580 loose files. The sprite audit loaded 790 species and identified 19 source-pack assets still absent.
- Clean-archive bash tools/emu/tests/run.sh: **47 suites passed, 0 failed**.
- Focused bash tools/emu/tests/run.sh paint_test: **1 suite passed, 0 failed**.
- bash tools/emu/build.sh: SDL2 emulator built; firmware identifies as v3.24.
- ESP32-S3 firmware compile passed with Arduino CLI 1.6.0, ESP32 core 3.3.10, and the repository-pinned libraries. FQBN: esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB. Warnings enabled; 106 warning lines, 0 errors. Sketch uses 1,867,415 bytes (59% of the 3 MiB app partition); globals use 82,100 bytes (25% of dynamic memory). Build log and generated image remain local-only.
- Four 466 × 466 Paint frames are available locally: main view, 22-color palette, first Clear prompt, and Home prompt. The interactive SDL window was not opened because this WSL environment has no DISPLAY or WAYLAND_DISPLAY.

See docs/tamapoke/VERIFICATION_STATUS.md for exact scope and the engineering handoff for files and next work.

## Unverified and open

- No hardware was flashed, connected, powered, or physically tested.
- Board behavior (touch, SD, timing, audio, save recovery), R6 fit, battery operation/charging, child use, and safety acceptance remain unverified.
- Keep the battery disconnected until exact pack/charger data and qualified electrical review resolve the recorded 4.221 V versus 4.2 V discrepancy.
- Art provenance and the 19 missing source-pack sprites remain open; restricted or unverified art stays local.

## Next milestone

Review the local Paint frames and integration branch. Then complete the per-file art provenance and missing-sprite audit alongside the exact Waveshare SKU/revision and component-measurement intake. Any device checklist work remains behind applicable owner approval, battery-disconnected conditions, and qualified safety review.
