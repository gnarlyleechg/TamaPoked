# Design decisions

Use this file to distinguish accepted product decisions from draft candidates, historical reports, and items that are simply out of scope. The full source records remain in the local recovery archive.

## Approved direction

| Decision | Current status |
|---|---|
| Continue the existing Pokémon virtual-pet game and preserve its characters, care, animation, progression, and saves. | Approved; source at the selected commit is authoritative. |
| Use the standard Waveshare ESP32-S3-Touch-AMOLED-1.75 target. | Selected; delivered SKU/revision still needs confirmation. |
| Use a shallow Pokéball-inspired PETG enclosure rather than a full sphere. | Appearance direction approved; R6 fit remains unresolved. |
| Use tool-opened shell fasteners: recessed M3 screws into heat-set inserts; keep PCB M2 fasteners separate. | Direction approved; physical dimensions and fit remain provisional. |
| Keep the existing Pokémon; improve visual clarity and movement without inventing species. | Direction approved; art coverage and per-file rights remain incomplete. |
| Use the classic FIGHT / ITEM / POKÉMON / RUN battle menu and make Easy mode easier. | Direction recorded; the later candidate exists, and full Easy balance review remains open. |
| Use the two side buttons for BATTLE and MENU and retain bottom-edge swipe navigation. | Approved after a rendered layout review; verify behavior on the selected firmware revision. |
| Include Paint as the creative activity for this project. | Approved; do not import the separate full creative suite. |
| Use the large circular Paint canvas, 22-color quick palette, curved bottom controls, and confirmations for Clear and Home. | Approved standalone HTML reference. |
| Keep names and unnecessary branding off the Paint screen. | Approved interface requirement. |
| Preserve existing NVS and SD contents. | Required for all future engineering and testing. |

## Rejected alternatives and explicit exclusions

- Magnets, a horizontal shell hinge, and loading the speaker against the battery pouch were explicitly rejected.
- A full sphere was rejected in favor of a shallow handheld shell.
- Farm and album were not ported because the party/box and Pokédex gallery cover those collection functions.
- The full creative suite and unrelated cat activities from the other project are outside this product's scope.
- Hide-and-Seek Kitty belongs to the separate virtual-pet project, not TamaPoke.
- Generated adventure concepts and wearable/watch ideas are not part of the current Pokémon direction. Their absence here does not imply a general rejection in other projects.

## Candidate or unresolved, not release decisions

- PR #6 is an open draft firmware candidate; it is not merged or confirmed installed.
- PR #8 is a separate open draft Paint candidate based on an older branch. It is not reconciled with PR #6 and is not device-tested.
- The local Paint Arduino declaration-fix branch is preserved separately; this migration does not integrate it.
- R6 is a digital enclosure candidate. Later connector observations have not been reconciled to the model's datum.
- Painted or textured environments are candidate assets; final scene selection, integration, and rights are incomplete.
- A battery-enabled build is not approved. The first proposed mechanical fit work is USB-only with the battery disconnected.

## Decision handling

Prefer later direct owner decisions over older proposals. Keep owner-reported observations, measurements, CAD assumptions, compile results, and physical acceptance distinct. Do not turn an omitted concept into a general rejection, or a draft into an approved release.

## Firmware integration decision — 2026-11-27

- Use PR #6 at `7d904449cd186eedaabe51a8157b24186747e6d3` as the full-game integration base. PR #8 and the local Paint compile-fix branch are source references for the Paint-only delta; do not merge their older game code wholesale.
- Integrate the latest quick-palette V4 as this project's Paint activity. Keep the round canvas, 22 colors, curved controls, two-step Clear check, and confirmed Home exit. Preserve the pet save namespace and write Paint data to its separate SD file.
- The integrated Paint screen has no family names or unnecessary branding. The separate project's full Creative Corner remains out of scope.
- Source build and emulator evidence do not satisfy board, enclosure, battery, child-use, or safety acceptance.
