# TamaPoke project master

- Project: TamaPoke handheld virtual pet
- Record updated: 2026-11-27
- Repository: `gnarlyleechg/TamaPoked` (public)
- Verified repository baseline: `main` at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`
- Migration branch: `codex/tamapoke-recovery-migration-2026-11-27`

## Product scope

TamaPoke is a round-touchscreen handheld virtual pet based on the existing public firmware. Preserve the established Pokémon characters, animations, care loop, progression, save behavior, and playable activities in the source repository. Do not replace the game with a new design or invent substitute species.

The recovered creative activity for this project is Paint only. It is not the full creative suite from a separate project. The approved standalone screen uses a large circular drawing area, an expanded quick palette, controls along the lower curve, and confirmation before clearing or leaving. The current firmware branch does not yet include the approved Paint implementation.

Keep unnecessary branding and children's names out of the Paint screen. Preserve the existing pet save and SD contents; any future Paint storage must remain separate from pet NVS data and must fail safely.

## Current product and release state

| Area | Current record | Status |
|---|---|---|
| Public firmware | `main` at `6cd0466`; emulator identifies it as v3.11. | Current public baseline; host emulator built and captured in this migration. |
| Later owner-reported firmware | A v3.24 private installer was reported as installed in the recovered records. | Historical owner report only; no independent current device evidence. |
| Firmware candidate | PR #6, head `7d904449cd186eedaabe51a8157b24186747e6d3`. | Open draft; not merged or confirmed installed. Historical verification applies to its recorded source/test commits, not current `main`. |
| Paint firmware candidate | PR #8, head `281e2a8026dc6952e5731876b9aaa148196f4830`, based on `kids-version` at `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43`. | Open draft; separate from PR #6 and not board-tested. |
| Paint design | Standalone quick-palette HTML, recovery version 4. | Latest approved screen; kept local-only. Visual source and markup reviewed; browser interaction was not executed. |
| Local Paint build work | `fix/paint-arduino-build-20261126` at `c18548d3f1637cb077eb907590c4b256780359e5`, parent PR #8 head. | Existing separate worktree/branch preserved; not folded into this migration. |
| Enclosure | R6 shallow Pokéball-inspired PETG concept. | Digital only; physical fit and safety are open. |
| Hardware | Waveshare ESP32-S3-Touch-AMOLED-1.75 target. | Delivered SKU/revision and battery identity remain unconfirmed. |

The main branch is a public baseline, not the latest owner-reported firmware and not the latest draft candidate. Use exact revisions and evidence instead of version labels alone.

## Operating boundaries

- Keep the current source tree and other local worktrees intact. The recovery package's partial source subset is reference material and must not be overlaid onto the repository.
- Keep family records, owner hardware photos, restricted artwork, mixed-rights screenshots, enclosure exports, and unverified generated assets local.
- Keep code, character art, Pokémon IP, generated backgrounds, and derived enclosure geometry as separate rights classes.
- Do not treat a passing host test or digital CAD check as board, safety, fit, child-use, or release approval.
- Use the project [roadmap](../../ROADMAP.md), [backlog](DEVELOPMENT_BACKLOG.md), [verification record](VERIFICATION_STATUS.md), and root [handoff](../../HANDOFF.md) for continuation.
