# Hardware and enclosure record

## Target board and interfaces

- Board target: Waveshare **ESP32-S3-Touch-AMOLED-1.75**, standard no-case version. Waveshare lists SKU 31261 for the standard board, 31262 for `-B`, and 31264 for `-G`; the delivered unit's SKU/revision is not verified. Do not assume the `-B` case variant fits the enclosure; the separate `1.75C` board is a different design.
- Display: round 466 × 466 AMOLED, CO5300 over QSPI (recorded target clock 80 MHz).
- Touch: CST9217 capacitive controller over I²C, recorded address `0x5A`.
- Power/RTC/storage/audio: AXP2101 PMU, PCF85063 RTC, microSD, ES8311 codec and external speaker connection.
- Firmware build configuration recorded by the project: ESP32-S3 Dev Module, 16 MB flash, OPI PSRAM, FAT-capable partition, USB CDC on. The framebuffer needs PSRAM.
- Pin assignments must remain tied to the Waveshare source and the repository's `pin_config.h`.

These interface and variant details were checked against the [manufacturer's board documentation](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75). Waveshare's [resources page](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75/Resources-And-Documents) provides the schematic, separate standard and `-B` dimension drawings, and component datasheets. The firmware compile confirms compatibility with its configured ESP32-S3/16 MB/OPI PSRAM target; it does not confirm a delivered board revision, electrical operation, display/touch performance, SD behavior, speaker fit, or enclosure fit.

The delivered board SKU/revision, exact speaker part, and physical connector/lead details still need confirmation against the actual hardware.

## Battery and charging boundary

The exact pack identity, chemistry, protection circuit, connector, polarity, datasheet, and authoritative charge limits were not recovered. A seller claim recorded in project material says the candidate pouch pack has a 4.2 V maximum, 0.22 A recommended charge current, and 0.55 A maximum current. One recorded AXP2101 configuration calculates to 4.221 V.

Keep the battery disconnected. Do not connect or charge a pack until its exact specifications and the board's reset/run charge behavior are verified and an independent qualified electrical review approves the configuration. A proposed firmware limit change is not evidence of safe charging. The proposed first fit work is USB-C powered with no battery.

## Approved enclosure direction

Use a shallow Pokéball-inspired shell rather than a full sphere: red upper and white lower halves, a narrow black equator, a near-flush round display, a top loop, a raised upper-right power actuator, rear speaker openings, and USB-C access. The battery and electronics require tools to access.

- Shell closure: recessed/counterbored M3 machine screws into heat-set inserts.
- PCB attachment: separate M2 hardware after actual thread depth is confirmed.
- Explicit exclusions: magnets and a horizontal hinge.
- Material direction: PETG; no validated printer profile or orientation is recorded.

## R6 digital baseline and fit limits

R6 is the latest recovered digital model: nominal 74 mm diameter × 33 mm depth, with a front/rear split at Z=16 mm. It includes front/rear shells, removable display carrier, power cap, speaker/battery support envelopes, locating features, wire guides, service lift, and recessed M3 closure. R6 revises the M3 closure stack from R5; its reported 3.65 mm engagement, 1.05 mm screw-tip clearance, and 1.9 mm web are model results under assumptions.

Later owner observations report about 6 mm mated-plug rise and 9 mm relaxed lead-bend height from the PCB surface. R6 used a different header-top datum. Reconcile those datums against the actual board, plugs, wiring, and nearby parts before relying on any clearance result.

Recorded part observations include a 32.8 × 20.22 × 7.0 mm speaker and a 42.3 × 25.0 × 10.1 mm battery. These do not confirm the delivered parts or establish fit. The R6 model's nominal support envelopes, fastener engagement, and clearances are not physical measurements.

## Physical state

No R6 enclosure or fit coupon was printed, assembled, or fit-tested in this migration. The fit-coupon STL is missing from the recovered package. No insert pullout, screw torque, port access, lead retention, edge, drop, snag, thermal, acoustic, or small-parts testing is recorded. Keep CAD exports and the derived enclosure local until rights and intended distribution are reviewed.
