# Version and candidate history

| Revision or artifact | Evidence and relationship | Status |
|---|---|---|
| Public `main`, `6cd04669572fb2980d8520a74ed7f5a4c86dbadb` | Verified local and read-only GitHub default-branch SHA; emulator reports v3.11. | Current public baseline. |
| Private v3.24 installer, commit `489a3fd9cba2adabb047a208526b3a5961efbbbe` | Recovered record says an owner reported it installed. | Not independently confirmed on a device. Installer remains local-only. |
| PR #6 code/build commit `3a6dfae92e020b9ee08fc2da6c97fd7dc2df9bc4` | Historical compile record; separate test head `af929dcb61abeff511a2e3fd98c8b79657688058`; current PR head `7d904449cd186eedaabe51a8157b24186747e6d3` is documented as a docs-only follow-up. | Open draft; not confirmed installed or merged. |
| PR #8 Paint head `281e2a8026dc6952e5731876b9aaa148196f4830` | Based on `kids-version` head `34f5d1d55667f6b2ccdaa592c8450584fb6a8a43`, separate from PR #6. | Open draft; no device verification. |
| Local Paint build fix `c18548d3f1637cb077eb907590c4b256780359e5` | Existing branch `fix/paint-arduino-build-20261126`, parent PR #8 head; adds `paint_types.h` and adjusts Arduino declarations. | Separate local worktree/branch preserved, not integrated by this migration. |
| Remote checklist commit `c5151300c396befd71e1ae783f80a203a04765bf` | Separate branch commit changes `KIDS_CHECKLIST.md` only; no associated PR was found. | Checklist update, not a newer playable game. |
| Local Paint integration source commit d42284197145c7b475279746ddf52aad527b662b | PR #6 full-game base plus approved V4 Paint; 47/47 WSL2 suites and pinned ESP32-S3 compile pass. | Local-only candidate; unmerged, unflashed, and not device-accepted. |
| Paint quick-palette HTML, recovery version 4 | Updated 26 Nov; 22 swatches, curved bottom controls, clear/exit dialogs. | Latest approved design reference; V4 behavior is also integrated in the local candidate. |
| Earlier Paint playtest, recovery version 13 | Separate earlier standalone iteration. | Historical; superseded by quick-palette screen. |
| Enclosure R6 | Latest available digital CAD baseline, 74 × 33 mm nominal. | Physical fit not verified; later connector observations remain unreconciled. |

This chronology preserves the distinction between the current public baseline, owner reports, drafts, a pre-existing local compile-fix branch, and the approved standalone design.
