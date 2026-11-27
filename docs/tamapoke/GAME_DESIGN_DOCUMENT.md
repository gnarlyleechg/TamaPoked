# Game design document

## Product experience

The existing game supports short care sessions on a 466 × 466 round touch display. The player checks a companion, responds to its needs, plays activities, and returns later to continue saved progress. Existing firmware and repository README remain authoritative for exact availability at a given commit.

## Preserve the established pet loop

- Keep the existing Pokémon roster and identity; do not invent replacement characters.
- Preserve the established idle, movement, sleep, eating, hurt, attack, pose, nod, and breathing animation directions where the source and licensed assets support them.
- Keep the established care needs: food, joy, energy, and hygiene. Feed, clean, play, pet, train, and sleep actions must retain their existing effects and save behavior.
- Preserve egg/hatch, leveling, evolution, collection, party/box, and Pokédex progression. Do not break NVS save compatibility when working on these systems.
- Preserve the established battle, item, training, and regional progression decisions. Verify a feature against the branch being tested before describing it as installed or device-ready.

## Activities and supporting systems

Recovered product records identify training, fishing, treasure, penalty play, chess, shop/coins, audio, settings, and collection screens across different firmware candidates. They are not all present in the same verified release. The current root README and source at the selected commit determine what the public baseline can do; candidate branches remain distinct until reconciled.

The requested fishing setting is a Lake Charles location inspired by Prien Lake Park. Its integration is not verified. Farm and album were not ported in an earlier design decision because party/box and the Pokédex gallery cover similar collection functions.

## Paint activity boundary

Paint is the approved creative activity for this project. Preserve its approved standalone screen and required interactions as specified in [PAINT_ACTIVITY_SPECIFICATION.md](PAINT_ACTIVITY_SPECIFICATION.md). Do not import the full creative suite or unrelated cat activities from another project.

The HTML reference stores pictures in browser storage and can export PNG. The firmware candidate proposes separate SD storage. These are different implementations; browser saving does not demonstrate firmware persistence.

## Interface and data rules

- Keep touch targets clear and positioned for the round screen.
- Do not show children's names or unnecessary branding on Paint.
- Confirm before clear and home/exit actions; cancellation must preserve the drawing and current view.
- Keep Paint saves separate from pet NVS data. Preserve existing NVS and SD contents during future tests.
- Retain the game's original progression and save behavior; additions must prove migration and recovery behavior before device use.
