# Spirit level (LEVEL)

`modules/level.c`, uses the accelerometer driver of both PCBs
([accelerometer.md](accelerometer.md); on the black PCB not checked, there
one count of the sensor is ~18 mm/m and the averaging gives ~5–10 mm/m). Added and checked on the watch on
2026-10-04 (calibration survives flashing, signs as described below). Since
2026-10-14 the calibration waits 4 s instead of 2 s and shows the count.

## Usage

The watch lies on its back.

| Line | Shows |
|---|---|
| 1 | tilt along the **12–6 o'clock** axis in mm/m, **+** when 12 o'clock is higher |
| 2 | tilt along the **9–3 o'clock** axis in mm/m, **+** when 3 o'clock is higher (checked by the user, 2026-10-21) |
| both `----` | not lying on its back (tilted more than ~45°) |

- 1 mm/m = 1 mm per metre = 0.057°. Shown range ±999 mm/m.
- Values are read 16 times per second (8 until 2026-10-15) and averaged adaptively (since
  2026-10-14): right after a movement over ~0.5 s, then, while the watch
  lies still, over longer and longer up to ~8 s. **AVG** blinks while the
  average still gets longer and stays on when it is done (~4 s after the
  last movement): read the value then. A shown number changes only when
  the new value is at least 2 mm/m away while it settles; when settled
  the exact value is shown.
- **Short beep** when line 1 (12–6) is within ±3 mm/m (≈ ±0.2°); again
  after leaving ±6 mm/m. Line 2 does not beep.
- **✱** back to the clock.

## Calibration

Corrects the mounting of the sensor in the case, e.g. after the back cover
was off. Any flat surface works, it does not have to be level, and it can
be repeated as often as needed:

1. **long #** → `CAL1`: the watch waits 4 s, time to put it down (line 2
   fills with one dash per second: `-`, `--`, `---`, `----`), then
   measures 8 s (the dashes blink) and beeps.
2. `CAL2` / ` 180`: turn the watch by 180° **on the same spot**, press
   **#** → `CAL2`: again 4 s with the dashes, 8 s measuring, beep; back
   to the tilt values.

Why the surface tilt does not matter: the first reading is offset + tilt,
the turned one offset − tilt; their mean is the offset of the sensor alone.
After calibration the watch shows the real tilt of the surface it lies on.

Tips: the turn should be exactly 180° (put the watch against a ruler or
an edge and turn it along it): on a surface tilted by 20 mm/m a turn of
175° leaves ~1.7 mm/m in the zero. A nearly level surface and a watch
that has cooled down off the wrist help too. To check the zero: measure
A, turn by 180° on the same spot, measure B; (A + B) / 2 is the error
left in the zero.

The offset is stored in info flash segment D (0x1800: magic `LV`, X and Y
offset) and survives reset and flashing over radio. ✱ during calibration
cancels it, the old offset stays.

## Accuracy

- Quantization: one sensor count is 3.9 mm/m. With the sensor at its
  quietest bandwidth (8 Hz) the readings hardly left one count, so no
  average could find the value between two counts: after turning the
  watch by 180° the two values differed by a stable ~3 mm/m (2026-10-15).
  Since then the sensor runs at 31 Hz: more noise spreads the readings
  over neighbouring counts and the 8 s average finds the value between
  them (dithering).
- Rounding: the integer maths rounded towards zero (division) and
  towards minus (shifts), which made positive values up to ~0.7 mm/m
  smaller than negative ones at the same tilt. Since 2026-10-15 every
  step rounds to the nearest the same way for both signs.

- 1 count of the sensor (±2 g, 10 bit) = 3.9 mm/m; averaging and the
  sensor noise bring the resolution to about 1 mm/m.
- Realistic after calibration ±1–2 mm/m (±0.06–0.11°), limited by the
  temperature drift of the sensor (~1 mg/°C): let the watch cool down off
  the wrist before precise measurements.
- Small angle formula: tilt = 1000 · a / g (no atan), exact enough below
  ~100 mm/m.

## Notes

- The accelerometer is powered only while LEVEL is open (~0.14 mA); the
  CPU wakes 16 times per second for a sample.
- Size about 1.8 KB of flash.
- `make config` → "Spirit level" switches the module on or off.
