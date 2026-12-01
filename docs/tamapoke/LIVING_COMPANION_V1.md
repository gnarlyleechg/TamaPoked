# Living Companion V1 (Bulbasaur)

Goal: Asher should feel he has a living Pokémon in the Pokéball, not a sprite
surrounded by menu buttons. V1 implements one personality — **Bulbasaur: gentle,
affectionate, relaxed, occasionally curious** — and the machinery the other
archetypes will reuse. It adds no save fields, statistics, currencies, artwork or
audio.

## What the player sees

| Behaviour | What happens | Assets used |
|---|---|---|
| Idle | Mostly resting and breathing; now and then a soft nod, rarely a bigger pose, short strolls. Never the same gesture twice in a row; at least 3.5 s of quiet between gestures. | Bulbasaur IDLE, BREATH, NOD, POSE, WALK |
| Welcome home | After ≥ 30 min without a touch (or a power-on after ≥ 30 min off) the first touch back starts a ~1 s POSE/NOD and the existing heart chime. Same warm greeting for 30 min or 3 days. Never over sleep, a bath, the food menu or a dialog; a pending greeting that never gets a clear moment expires after 20 s. Screen wakes and menu use never greet. | POSE/NOD, `SFX_HEART` |
| Petting | A short lean-in (NOD, then POSE on the next pat), plus the existing heart and purr. Rapid taps keep earning hearts/bond but do not restart or machine-gun the reaction (purr at most every 0.9 s). Sway ≤ 3 px, hop ≤ 2 px. | NOD/POSE, `SFX_PURR`, heart sprite |
| Hungry | Calm sighing breaths and less walking; every ~11 s a small berry thought-bubble grows in for ~2.6 s. | BREATH, drawn berry |
| Sleepy | Slow-motion idle, sits 2 px low, no wandering, drifting “z”s, and a brief doze. | IDLE (half speed), SLEEP |
| Dirty | A little shake (±3 px) shedding a few specks. | IDLE + procedural |
| Lonely (joy low) | A larger share of the greeting pose, inviting a pat. | POSE |
| After a battle / training / mini-game | Win or good result: a short happy dance + heart chime. Weak/lost result: a calm nod, almost no movement, no sound. Leaving without finishing: no reaction. | POSE/NOD |

A need appears below 35 (the old “sad” mood still starts at 25), so a hint shows
before anything looks wrong. “Sad” no longer plays the flinching HURT pose: HAPPY
and SAD share one calm path. No dialogue boxes were added.

## Care consequences

The one-hour-at-zero **runaway ending is removed**: `canRunawayNow()`,
`startRunaway()`, `dbgRunawayReady()`, the neglect counter, the runaway button and
its audible warning are gone, along with the `RUN`/`ABANDON` console commands. The
creature can no longer be lost to neglect. What remains, and is covered by
`companion_test`: stats hit zero, care mistakes accumulate (each delays evolution
by one level), bond cools gently (floor 1), mood is sad — and every need recovers
as soon as it is fed, bathed, played with or rested. Offline absence is unchanged
(15 floor, no mistakes, no runaway, two-week cap). `CER_RUNAWAY` stays in the enum
so `lastEnd` values in existing saves keep their meaning; nothing starts it.

### A2.2 care recovery and interaction refinement

- **Evolution penalty is capped.** `canEvolveNow()` counts at most 5 care mistakes
  (`evolveLevel + min(careMistakes,5) + evoPen`), so any history of neglect still
  evolves at or below level `evolveLevel + 5`, and always before the level-100 cap.
- **Good care forgives.** While awake with every stat at or above 40, a RAM-only
  minute counter (`goodCareMin`) forgives one care mistake per 60 accumulated
  minutes. A bad minute pauses the counter; it does not reset it. Offline absence
  never adds mistakes and never counts as good care. The saved `mist` value simply
  shrinks, so existing saves load unchanged. The "no care mistakes" medal is
  re-earned once the count returns to 0.
- **Petting bond cooldown.** `caress()` keeps its joy, heart and visual response on
  every touch but awards bond at most once per 60 s (`petBondUntil`, RAM only). Other
  activities (cleaning, feeding, play) are not rate-limited; the daily cap is
  unchanged. **Deferred:** `bondToday` is not persisted, so a reboot still resets the
  daily cap and the cooldown. Fixing that needs a save-schema change, which A2.2
  excludes.
- **Greeting and sleep.** The welcome home prefers NOD, then BREATH, then POSE;
  POSE is left for celebrations, and a lonely creature invites with NOD/BREATH. A
  touch that only wakes the screen calls `Pet::notifyScreenOn()`, which does not wake
  a sleeping creature. A care touch (`caress()`) wakes an auto-sleeping creature, but
  never the player's own bedtime. The greeter still drops a welcome home while the
  creature sleeps; it is not replayed later.

## How it is built

- `companion.h` — pure decisions (no drawing, sound, clock, NVS): profiles,
  needs, the beat director, reactions with priorities, the greeter, the round-panel
  clamp. Header-only so any test can use it.
- `TamaPoke.ino` — glue only: `behNext()` asks the director; `drawPetPMD()` plays
  the chosen clip, a reaction overlay or a need cue; `companionLoop()` watches for a
  return from an activity; `companionPet()` / `companionInterrupt()` handle touches.
  Priorities: caress (3) > activity reaction (2) > greeting (1) > spontaneous (0);
  sleeping and eating own the creature outright.
- `pet.h/.cpp` — three RAM-only fields (`awayMinutes`, `activitySeq`,
  `activityGood`) and `noteActivity()`, called where playing/training/battling end.
  They are never saved (verified by a byte-identical `saveExport`).
- No extra wake-ups: nothing runs outside the existing frame loop; cues are pure
  arithmetic on the clock; sound goes through `sfxPlay()`, which already honours
  mute; screen-off still runs the loop at 80 MHz exactly as before.

## Fallbacks and limits

- Only dex #1 has the gentle profile. Ivysaur/Venusaur and every other species keep
  the previous behaviour (35 % walk / 25 % gesture / 2–5 s rest), now with the
  no-repeat rule. Evolving currently ends the personality — decide whether the line
  should inherit it.
- A species missing a clip falls back (POSE → NOD → BREATH → a bob on IDLE); a
  species with only IDLE just rests. HOP (too tall), SIT (faces away), ATTACK and
  HURT are never used for idle behaviour. About 75 % of species lack EAT/POSE/NOD/
  BREATH/SIT, so most will show fewer gestures.
- Every drawn position is clamped into the 466 px circle; Bulbasaur never needs it.
- Not verified: how it looks and feels on the physical AMOLED, touch feel, real
  audio level, battery effect. The idle-behaviour power draw is expected to be
  unchanged but was not measured.

## Creative review notes

- Bulbasaur’s POSE is a wide-open-mouth frame that can read as a shout. It is used
  for the greeting, celebration and the lonely invitation; NOD/BREATH might suit a
  gentle personality better — your call.
- The berry bubble and “z”s are drawn from primitives (no new art). Proper icons,
  a yawn/stretch, a head-turn glance and a low happy hop are the creative gaps.
- A caress alternates NOD/POSE; with no dedicated nuzzle art the lean is a ≤ 3 px
  sway.

## Evidence

- Host: `companion_test` (rules, geometry, neglect recovery, save compatibility) and
  `companion_flow_test` (real sketch: greeting, priority, petting, needs, activity
  returns, clipping, fallbacks, other species). Both need nothing but the host; the
  flow test needs the local sprite pack and reports SKIP without it.
- Negative controls: each of 10 deliberate breakages (repeat gestures, greet after
  1 min, caress losing to greeting, HURT for needs, greeting a sleeper, no clamp,
  interrupt not cancelling gestures/greetings, no activity reaction, no need cue)
  makes a named test fail.
- Clips and a playable build: `tools/emu/clips/record.sh` and `playable.sh`
  (outputs stay in ignored local-only storage: they contain restricted artwork).
