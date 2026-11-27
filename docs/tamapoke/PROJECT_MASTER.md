# TamaPoke project master

- Project: TamaPoke handheld virtual pet
- Record updated: 2026-11-27
- Repository: `gnarlyleechg/TamaPoked` (public)
- Public baseline: `main` at `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`
- Local integration branch: `codex/tamapoke-paint-integration-2026-11-27`
- Selected full-game base: PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3`
- Latest Paint integration source commit: `d42284197145c7b475279746ddf52aad527b662b`

## Product scope

TamaPoke is a round-touchscreen handheld virtual pet based on the existing firmware. Preserve the established Pokémon characters, animations, care loop, progression, saves, playable activities, and engineering decisions. Do not replace the game with a new design or invent substitute species.

The recovered creative activity for this project is Paint only. It is not the full creative suite from a separate project. The approved V4 activity now has a firmware implementation on the local integration branch: large circular drawing area, 22-color quick palette, curved bottom controls, and Clear/Home confirmations. The separate HTML reference and recovery materials remain Git-ignored under `local-only/`.

## Current product and release state

| Area | Current record | Status |
|---|---|---|
| Public firmware | `main` at `6cd0466`; emulator identifies it as v3.11. | Public baseline; unchanged by this assignment. |
| Full-game candidate | PR #6 source at `7d904449`, v3.24. | Selected integration base; existing game and save behavior preserved on the local candidate. |
| Paint integration | Quick-palette V4 ported on `codex/tamapoke-paint-integration-2026-11-27`; source commit `d422841`. | Local-only candidate. Host tests and framebuffer captures are available; no board test. |
| PR #8 | Separate older Paint candidate based on `kids-version`. | Used only as a source reference for Paint-specific behavior; not merged wholesale. |
| Local Paint build work | `fix/paint-arduino-build-20261126` at `c18548d3f1637cb077eb907590c4b256780359e5`. | Preserved separately; not overwritten. |
| Characters and art | Existing candidate roster, source art and animation behavior. | Existing game tests pass with generated fixtures; 19 source-pack sprites remain absent and per-file distribution rights are unresolved. Keep mixed-rights material local. |
| Hardware | Waveshare ESP32-S3-Touch-AMOLED-1.75 target. | Exact delivered SKU/revision remains unconfirmed. |
| Enclosure | Shallow Pokéball-inspired PETG R6 concept. | Digital only; connector datums and physical fit remain unresolved. |
| Battery and child safety | Existing pack/charger questions and child-safety review gates. | Battery remains disconnected; no qualified electrical or child-safety signoff. |

Public `main` remains unchanged. The integration branch has not been pushed, published, or merged. Exact current head and verification details are in [STATUS](../../STATUS.md), [HANDOFF](../../HANDOFF.md), and [verification status](VERIFICATION_STATUS.md).

## Firmware compile evidence

The local candidate compiled for the exact ESP32-S3 FQBN with ESP32 core 3.3.10 and the repository-pinned libraries. The warning-enabled build reported 106 warning lines and no errors. This does not establish board or device behavior.

## Operating boundaries

- Keep the current source tree, prior worktrees, PR #6/PR #8 drafts, and local Paint build-fix branch intact.
- Do not overlay partial archived source subsets onto the full-game candidate.
- Keep family records, owner hardware photos, restricted artwork, mixed-rights screenshots, enclosure exports, and generated assets with unverified rights local.
- Keep code, character art, Pokémon IP, generated backgrounds, and derived enclosure geometry as separate rights classes.
- Do not treat host tests or a digital CAD check as board, safety, fit, child-use, or release approval.
- The first proposed enclosure fit phase remains USB-only with the battery disconnected and requires applicable approval.
- Use the [roadmap](../../ROADMAP.md), [backlog](DEVELOPMENT_BACKLOG.md), [verification record](VERIFICATION_STATUS.md), and root [handoff](../../HANDOFF.md) for continuation.