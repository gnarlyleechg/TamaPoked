# Recovery migration audit

- Audit date: 2026-11-27
- Repository: `gnarlyleechg/TamaPoked`
- Task branch: `codex/tamapoke-recovery-migration-2026-11-27`

## Scope and authority

The user's request authorized importing the supplied recovery package into the existing checkout and reconciling it with the public repository. The package's documents and scripts are preserved source evidence; embedded instructions were not treated as authorization to publish, spend, flash, merge, or perform physical work. The package was not overlaid on the repository. No game, firmware, CAD, or artwork implementation was changed.

Current repository state and exact revisions take precedence over stale package labels. Direct owner decisions in recovered records are recorded as historical product decisions, with drafts, owner reports, measurements, and actual verification kept distinct. The untouched archive remains the complete source record for details that are not repeated in this curated public-safe summary.

## Package preservation

- The supplied ZIP passed path/type validation and was extracted into the Git-ignored `local-only/` directory without replacing repository files.
- ZIP SHA-256: `33E7B9767D4198AEB9274A46CC7E00EA0EBD3F6CF95FD90427005BD9970A9724`.
- Extracted: 183 files; source manifest: 166 data rows.
- `git check-ignore -v` confirms that `/local-only/` ignores the extracted recovery and verification evidence.
- The original ZIP was left unchanged. The integrity note and WSL logs/scripts also remain local-only.

## Recovered material classes

The archive contains the dated project handoffs and decision records; firmware baseline and candidate notes; Paint prototype history and screenshots; asset provenance and scene/background references; R6 editable CAD sources, STL exports, previews, and print-pack records; hardware/electronics/measurement/safety notes; owner hardware photos; and a source manifest. Some payloads contain private family or workshop information, Pokémon artwork, or materials whose distribution rights are not established, so the raw package remains local.

The R6 fit-coupon STL is listed in source records but is absent from the recovered package. Digital scripts and print-pack documents do not demonstrate that anything was printed or fit-tested.

## Repository reconciliation

| Item | Read-only state at migration start | Reconciliation |
|---|---|---|
| Public default branch | `main`, SHA `6cd04669572fb2980d8520a74ed7f5a4c86dbadb`; local checkout matched GitHub. | Recorded as baseline; firmware and source tree left unchanged. |
| PR #6 | Open draft, head `7d904449cd186eedaabe51a8157b24186747e6d3`; historical code/build commit `3a6dfae92e020b9ee08fc2da6c97fd7dc2df9bc4`, test head `af929dcb61abeff511a2e3fd98c8b79657688058`. | Kept separate from `main`; historical verification is not represented as a current check. |
| PR #8 | Open draft, head `281e2a8026dc6952e5731876b9aaa148196f4830`, based on `kids-version` SHA `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43`. | Kept separate from PR #6 and not treated as an integrated Paint release. |
| Local Paint build fix | Existing branch `fix/paint-arduino-build-20261126`, SHA `c18548d3f1637cb077eb907590c4b256780359e5`. | Existing separate worktree/branch preserved; not folded into this migration. |
| Other Paint branch | Remote checklist-only branch at SHA `c5151300c396befd71e1ae783f80a203a04765bf`. | Not a newer playable game. |
| Enclosure | Recovered R6 digital baseline, nominal 74 × 33 mm. | CAD exports and evidence retained locally; no physical fit or print claim. |

The recovery package's partial source snapshot was not copied over tracked firmware. Existing linked worktrees and prior branches were left alone. No GitHub branch, pull request, Actions run, or merge was created.

Read-only closeout review also found pre-existing family references in some open public draft PR metadata. No external text was edited during this local migration; details are kept in the ignored local privacy review. Review the existing public metadata before any future publication.

## Product decisions retained

The knowledge base records continuation of the existing Pokémon care/progression game; current character identity and authored animation direction; Paint as the sole creative activity in this project; the large circular Paint canvas, 22-color quick palette, curved controls, and Clear/Home confirmations; removal of children's names and unnecessary Paint branding; the standard Waveshare ESP32-S3-Touch-AMOLED-1.75 target; shallow Pokéball-inspired PETG enclosure; tool-opened M3 shell screws and separate M2 PCB mounting; and preservation of existing saves and SD contents.

It also retains explicit exclusions: no full sphere, magnets, horizontal hinge, unrelated full Creative Corner, Farm/Album port, replacement species, or silent destructive/party overwrite behavior. Candidate changes such as PR #6, PR #8, R6, and battery settings remain candidates until their own acceptance evidence exists. Complete source decision records remain in the local archive.

## Privacy and distribution boundary

Tracked migration documents contain no children's names, private family identifiers, owner photographs, restricted art payload, Paint screenshots, private source snapshots, or CAD exports. They may describe product requirements and evidence classes. Raw family/workshop records, standalone Paint files and screenshots, artwork, generated asset packs, owner photos, and derived CAD/STLs stay ignored under `local-only/` pending rights and distribution review.

The repository's source license does not grant rights to Pokémon intellectual property, sprite packs, backgrounds, screenshots, or a derivative enclosure. No redistribution approval was inferred.

## Verification performed

- Public `main` SHA and repository metadata were read-only checked; closeout state is in [STATUS.md](../../STATUS.md).
- WSL2 Ubuntu 24.04.5, GCC 13.3.0, and SDL2 2.30.0 were verified. The existing emulator suite completed with 35 suites passing and only `sprite_test` failing because generated `tools/sdcard/mons` assets were absent (0 loaded, 809 missing).
- The SDL2 emulator built and produced a 466 × 466 headless capture identifying firmware v3.11. Host simulation does not prove an ESP32 build or board behavior.
- Paint v4 source and screenshot were statically reviewed: 22 swatches and clear/exit dialog handlers are present. A local browser `file:` URL was rejected by browser policy, so dynamic interactions remain unverified. Standalone Exit is not an integrated game-home implementation.
- No ESP32 target compilation, flash, physical fit, battery connection/charge, child-use, or safety acceptance was performed.

## Closeout

The public-safe project master, game and character direction, Paint specification, design log, asset inventory, hardware/enclosure and safety records, verification/version records, device checklist, roadmap, backlog, root status, and engineering handoff are linked from [the project knowledge base](README.md). The exact final local HEAD, refreshed remote SHA, outgoing history, and synchronization state are recorded in [STATUS.md](../../STATUS.md) and the task's closeout report.
