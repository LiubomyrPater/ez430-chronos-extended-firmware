# eZ430-Chronos RF access point (USB dongle) — dimensions

Reference data for [../models/dongle_case.py](../models/dongle_case.py); the
values used by the model are in `DONGLE` in [../common.py](../common.py).
Collected 2026-10-03 from the official documents below. **Check the marked
values with calipers before printing**, the drawings have no dimensions.

## Which dongle

The eZ430-Chronos kit came in two versions:

| Kit | Access point | Notes |
|---|---|---|
| Chronos BLACK (black PCBs) | CC1111 (8051 + USB + radio) | "TI CC1111 Low-Power RF to USB CDC Serial Port" |
| Chronos WHITE (white PCBs) | MSP430F5509 + CC1101 | "eZ430-ChronosAP", 4-pin debug connector in the kit |

This project uses the **white 868 MHz** kit, so the case is made for the
MSP430F5509 + CC1101 access point (SLAU292G, section 4.6.4, figures
4-51/4-52/4-54, table 4-11).

## Sources

- TI, *eZ430-Chronos Development Tool User's Guide*, SLAU292G (rev. July
  2015): https://www.ti.com/lit/pdf/slau292 — section 4.3.2 (photos),
  4.6.4 (component placement, layout, BOM).
- Lumberg 2410 07, USB 2.0 type A plug for PCBs (the BOM lists "USB Type A,
  e.g. Lumberg 241007"):
  https://downloads.lumberg.com/datenblaetter/en/2410_07.pdf
- Johanson 0868AT43A0020 chip antenna:
  https://www.johansontechnology.com/datasheets/antennas/0868AT43A0020.pdf

## PCB and plug

The component placement drawing (figure 4-51) is a raster image without
dimensions. It was scaled with the USB plug shell, which is 12.00 mm wide
(USB standard, Lumberg drawing): plug 663 px → 0.0181 mm/px.

| Item | Value | Source |
|---|---|---|
| PCB length | 30.0 mm | measured 2026-10-03 (drawing, scaled: 29.9) |
| PCB width | 15.0 mm | measured 2026-10-03 (drawing, scaled: 15.0) |
| PCB thickness | 0.8 mm, 4 layers | BOM: "PCB, 4 layers, 0.8 mm thick" |
| Plug shell | 12.00 × 4.50 mm | Lumberg 2410 07 |
| Plug position | top side, centred across the PCB | drawing, photos |
| Plug beyond the PCB edge | 13.5 mm | drawing, scaled ⚠ measure |
| Plug over the PCB | 3.4 mm | drawing, scaled |
| Plug pegs below the PCB | ≈ 0.75 mm (6.05 − 4.50 − 0.8) | Lumberg, front corners |
| 4-pin debug pads (SBW) | top side, long edge near the plug | drawing; not soldered on this dongle, a soldered connector does **not** fit the case |

## Components (tallest)

Top side (with the plug): CC1101 (U2, QLP20 4 × 4 mm), regulator TPS78225
(U5, SOT-23-5, max 1.1 mm), 26 MHz crystal (Y1, 3.2 × 2.5 mm), balun (U3),
chip antenna (E1, 7.0 × 2.0 × 0.8 mm), green LED (D1, 0603), 0402 passives.

Bottom side: MSP430F5509 (U1, QFN48 7 × 7 mm, max 1.0 mm), 32 kHz crystal
(Y2, MicroCrystal MS3V-T1R, 1.5 × 1.5 × 6.7 mm per BOM), passives.

| Item | Value | Source |
|---|---|---|
| Tallest top part (besides the plug) | 1.1 mm | TPS78225 DDC package |
| Tallest bottom part | 1.5 mm | Y2 in the BOM |
| Green LED D1 | 17.7 mm from the plug edge, 0.9 mm from the long edge (left with the plug up, top view) | drawing ⚠ check |
| Antenna E1 | centred, 21.4–25.7 mm from the plug edge | drawing |
| Free strip at the antenna end | ≈ 4 mm, no parts on either side; bottom side has no copper from ≈ 20 mm on (antenna keep-out) | drawing, bottom layout |

## Case design notes

- The PCB is held at the antenna end (tray ledge below, lid pads above, on
  the free strip) and at the front by the plug: it rests on the tray front
  wall and is boxed in by the lid opening.
- Only plastic around the antenna; the keep-out of the PCB is respected
  (no metal parts or screws).
- Outside size about 33.4 × 19.4 × 9.7 mm, the plug sticks out 12.3 mm.

## First print (2026-10)

- Fits and clicks shut; the plug end closes flush.
- The ledge and the lid pads at the antenna end touched the PCB with no
  play: the PCB sat tilted (back end up) and the lid stood about 0.3 mm
  open at the back, growing from the plug end (estimated from a photo).
- Changed afterwards (not printed yet): `PCB_PLAY` 0.15 mm below and above
  the back strip of the PCB.
