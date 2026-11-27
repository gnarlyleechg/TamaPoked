# Character and art direction

## Approved direction

- Use the existing Pokémon species and characters; do not invent replacement species.
- Preserve each character's recognizable identity and readability on the round display.
- Improve visual quality and smoothness only within the approved character direction and cleared source material.
- Preserve the existing care and animation states in the firmware: idle, walk, sleep, eat, hurt, attack, pose, nod, and deep breathing, where authored assets exist.
- Keep animation fallback behavior explicit. A missing authored frame must not silently render a different species.

The recovered PR #6 verification record reports 790 sprites loaded and 19 absent in its checked fixture pack. That is historical evidence for that fixture and commit, not a current asset-completeness result. The migration's clean Linux clone had no generated sprite pack, so the current `sprite_test` could not verify sprite coverage.

## Background and activity art

Recovered material includes a painted training/gym atlas, scene data, preview images, and generated environmental references. Final selection, integration status, per-scene approval, and redistribution rights are not established for every item. A location inspired by Prien Lake Park was requested for fishing, but its integration is unverified.

Do not treat full-screen screenshots as clean background assets. Keep screenshots containing the game UI or character sprites local until every embedded asset has been reviewed.

## Rights and handling

- The repository's MIT license covers source code, not Pokémon names, character designs, sprite art, or all data embedded in the firmware.
- The repository credits PMD SpriteCollab art as CC BY-NC 4.0; retain required per-artist attribution and non-commercial restrictions if an individual asset is redistributed.
- Badge art has a separate CC BY 3.0 credit.
- Some embedded art/data arrays and recovered background assets have separate or unverified origins.
- Generated environmental references do not grant rights to official characters or marks.

Keep restricted artwork, screenshots, source archives, and any assets without verified distribution rights in the Git-ignored local recovery area. Do not label generated art as official Pokémon or publish it until its origin, license, credits, and audience are reviewed.
