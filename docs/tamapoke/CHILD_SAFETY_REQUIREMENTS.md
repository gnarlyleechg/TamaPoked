# Child safety requirements and open gates

This is an engineering risk record, not a safety certification. A recovered owner brief defines an age and supervision concept, but that concept does not establish safe use or approval. The device is not approved for child use; qualified review must define the intended age group, supervision model, and applicable acceptance criteria against confirmed hardware and use.

## Design constraints to preserve

- Keep the battery pouch, board, speaker, wires, screws, inserts, SD card, actuator, and display protected from access and movement during normal play and foreseeable handling.
- Keep fasteners and wiring away from the pouch, seam, sharp edges, glass, USB-C plug path, and moving/contact areas.
- Protect the display glass edge and prevent sharp, split, or brittle PETG surfaces.
- Keep the shell tool-opened. No loose magnets are part of the approved design.
- Retain the speaker and leads without compression, pinch, force, or rattle.
- Do not add a neck cord. Assess loop snag/entanglement behavior.
- Preserve pet saves and keep future Paint data separate. Missing or corrupt SD data must not damage pet progress.
- Adults handle charging and service in the recovered product concept; that concept is not evidence of safe operation.

## Critical and high open risks

| Risk | Evidence needed before closure |
|---|---|
| Battery mismatch, reversed polarity, excessive charge voltage/current, ineffective temperature sensing, or thermal event | Identify the exact pack and protection, connector/polarity, authoritative limits, AXP2101 reset/run behavior, and whether the battery thermistor is active in the charger path; verify with qualified review and instrumented evidence before connecting or charging. |
| Pouch compression, puncture, abrasion, or seam/fastener damage | Confirm the pack, use an inert surrogate first, verify non-compressing cradle and keep-outs, then complete appropriate qualified physical review. |
| Loose or accessible small parts; shell opens | Tool-access and retention review for screws, inserts, actuator, band, card, and internal components under suitable criteria. |
| Broken glass, sharp PETG, loop/boss failure, or snag | Verify edge protection, rounded surfaces, layer-aware strength, loop behavior, and inspection after qualified physical checks. |
| Excess heat or near-ear audio level | Qualified limits and measured worst-case charge/play temperature and sound level. |
| Pinched leads, USB strain, unreliable touch, or corrupt saves | Verify actual routing and plugs, touch coverage, safe save recovery, repeated service, missing/corrupt SD, and power-loss behavior. |
| Unclear art rights or unsafe distribution | Per-asset license/attribution review and applicable audience/safety review before sharing. |

## Battery gate

Recorded evidence includes a seller-claimed 4.2 V pack limit and an AXP2101 calculation of 4.221 V. The exact battery and authoritative datasheet remain unknown. A source review found that the pinned XPowersLib 0.3.3 AXP2101 initializer disables TS-pin battery-temperature monitoring by default. Waveshare's board schematic also labels an RP4 10 kOhm thermistor and shows the PMU TS pin, but the precise sensor-to-pack thermal coupling and exact board revision have not been verified. The firmware does not set charge target voltage or current. Until a qualified reviewer resolves the battery, thermistor, charger setting, and pack protection questions, keep the battery disconnected; do not connect or charge it based on this record.

## Enclosure and child-use gate

R6 has digital checks only. No print, physical fit, pullout, drop, small-part, sharp-edge, snag, temperature, acoustic, or child-access result is recorded. Use inert surrogate parts before any battery work. A qualified reviewer must define relevant acceptance criteria and review the evidence. Neither the age/use concept nor the screw closure is a safety signoff.
