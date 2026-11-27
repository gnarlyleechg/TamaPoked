# Game design document

## Product experience

The existing game supports short care sessions on a 466 × 466 round-touch display. The player checks a companion, responds to its needs, plays activities, and returns later to continue saved progress. Existing firmware and repository README remain authoritative for exact availability at a given commit.

## Preserve the established pet loop

- Keep the existing Pokémon roster and identity; do not invent replacement characters.
- Preserve the established idle, movement, sleep, eating, hurt, attack, pose, nod, and breathing animation directions where the source and licensed assets support them.
- Keep the established care needs: food, joy, energy, and hygiene. Feed, clean, play, pet, train, and sleep actions must retain their existing effects and save behavior.
- Preserve egg/hatch, leveling, evolution, collection, party/box, and Pokédex progression. Do not break NVS save compatibility when working on these systems.
- Preserve the established battle, item, training, and regional progression decisions. Verify a feature against the branch being tested before describing it as installed or device-ready.

## Activities and supporting systems

The PR #6-based integration candidate retains the complete v3.24 game candidate and adds the approved Paint activity. The branch remains local-only and is not a merged release. Other activities are governed by the source at the selected commit; candidate branch claims must stay distinct from public `main`.

Recovered records identify training, fishing, treasure, penalty play, chess, shop/coins, audio, settings, and collection screens across firmware candidates. The requested fishing setting is a Lake Charles location inspired by Prien Lake Park. Its integration is not verified. Farm and album were not ported in an earlier design decision because party/box and the Pokédex gallery cover similar collection functions.

## Paint activity boundary

Paint is the approved creative activity for this project. The integrated V4 screen preserves the large circular drawing area, 22-color quick palette, curved lower controls, Clear confirmations, and confirmed return to the game. See [PAINT_ACTIVITY_SPECIFICATION.md](PAINT_ACTIVITY_SPECIFICATION.md) for behavior and [VERIFICATION_STATUS.md](VERIFICATION_STATUS.md) for current evidence.

Do not import the full creative suite or unrelated cat activities from another project. The separate HTML reference stores pictures in browser storage and can export PNG; firmware persistence uses a separate SD file. Browser saving does not demonstrate firmware persistence.

## Interface and data rules

- Keep touch targets clear and positioned for the round screen.
- Do not show children's names or unnecessary branding on Paint.
- Confirm before clear and home/exit actions; cancellation must preserve the drawing and current view.
- Keep Paint saves separate from pet NVS data. Preserve existing NVS and SD contents during future tests.
- Retain the game's original progression and save behavior; additions must prove migration and recovery behavior before device use.