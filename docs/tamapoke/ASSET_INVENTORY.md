# Asset inventory and rights boundary

## Preserved local-only materials

The complete supplied recovery archive is unpacked under the Git-ignored `local-only/` directory. It contains approved and historical Paint prototypes, Paint screenshots, background references and packs, R6 CAD sources and available STL exports, hardware evidence photos, private project records, public-source snapshots, and a provenance manifest.

The archive was preserved intact. No firmware source, artwork, screenshots, CAD exports, or owner photos were copied over existing repository files or added to this task's tracked document set.

## Handling classes

| Material | Provenance / known terms | Handling |
|---|---|---|
| Firmware and tooling already in the public repository | Repository MIT license and upstream notices. | Keep source and required notices. The license does not cover every art or data file. |
| Pokémon names, characters, and designs | Nintendo / Game Freak / The Pokémon Company intellectual property. | Do not imply endorsement or treat the code license as covering these assets. |
| PMD SpriteCollab art | Terms vary by per-action credit record. For example, #668 normal art has a dated PMDCollab_2 reuse-with-credit grant; its shiny art is CC BY-NC 4.0. | Preserve source sheets, credits, and license text. Keep generated packs local under the owner's no-publication restriction and until all rights classes are cleared. |
| Badge art | Separate CC BY 3.0 credit in repository records. | Preserve its attribution; review asset-level terms before redistribution. |
| Embedded or data-only art arrays | Mixed or incompletely documented sources. | Keep local until traced and cleared. |
| Generated environment art, atlases, and SD packs | Generated or derived project materials; per-file release status is not established. | Keep local until individual provenance, selection, and distribution rights are reviewed. |
| Paint standalone HTML and screenshots | Recovered playtest source and visual references. | Keep local; no redistribution decision was made in this migration. |
| R6 enclosure design and exports | MakerWorld-derived design credited CC BY-NC-SA; exact version/complete attribution not recovered. | Keep editable source and exports local; do not publish derived models before rights and fit review. |
| Owner connector photos | Private physical evidence; unscaled. | Local only. Do not include in the public repository. |
| Vendor STEP board model | Vendor model; redistribution permission was not verified, and it is not in this archive. | Do not reconstruct or redistribute from another source without checking its terms. |

## Source and preservation rules

- Keep the original archive, its private Workshop records, and restricted payloads in the ignored local-only area.
- Do not copy full-screen screenshots with Pokémon art into public documentation.
- Keep rights classes separate: code, character/sprite art, backgrounds, screenshots, and derived enclosure files.
- The current migration documents contain no private family names, owner photos, source archive payloads, or unverified artwork.
- Review [the repository's `CREDITS.md`](../../CREDITS.md) and `LICENSE` before any future public distribution.

## 2026-11-27 local sprite coverage audit

After the earlier #741 recovery, the emulator fixture still lacked 18 normal species packs. The project packer’s source path and PMD SpriteCollab records were checked for usable `AnimData.xml` and credits. This review found credited #668 Pyroar normal and shiny source material. The existing packer generated `p668.bin` and `ps668.bin` locally; the fixture now contains 792 normal packs, 791 shiny pack files, 809 thumbnail slots, and 17 normal species gaps: 514, 516, 520, 522, 523, 538, 558, 564, 565, 591, 592, 616, 626, 732, 735, 756, and 765. No source art or generated pack was added to Git.

The upstream `PMDCollab/SpriteCollab` head was rechecked at `72b906e7dae9a4c2f1477e7c538c8f2fd8c225a5`; that commit only updates a credit link for species 448 and adds no sprite source for the 17 gaps. The previously audited sprite tree remains the parent commit `941748c769d8d8d4ccfd764a6bec57f4007f4a6f`. No additional authorized gap pack was recoverable from this update.

The #741 source record remains local with its prior attribution. The new #668 sources, complete credit records, and CC BY-NC license text are in ignored `local-only/review-v324-paint-current/tools/pmd_cache/`; provenance and source links are recorded in `668-source-manifest.md`. The normal #668 record's PMDCollab_2 term grants reuse with contributor credit for the covered works; the shiny record is CC BY-NC 4.0. The packer supports Idle/Walk actions only, which produce Idle, WalkL, and WalkR clips. Some other source species omit optional actions and one shiny variant uses its normal pack; no substitute art or animation was invented.
