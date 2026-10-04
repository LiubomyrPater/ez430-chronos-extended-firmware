# Spirit level (LEVEL)

`modules/level.c`, uses the BMA250 driver
([accelerometer.md](accelerometer.md)). Added and checked on the watch on
2026-10-04 (calibration survives flashing, signs as described below).

## Usage

The watch lies on its back.

| Line | Shows |
|---|---|
| 1 | tilt along the **12–6 o'clock** axis in mm/m, **+** when 12 o'clock is higher |
| 2 | tilt along the **9–3 o'clock** axis in mm/m |
| both `----` | not lying on its back (tilted more than ~45°) |

- 1 mm/m = 1 mm per metre = 0.057°. Shown range ±999 mm/m.
- Values are averaged over about 1 s, updated 8 times per second.
- **Short beep** when line 1 (12–6) is within ±3 mm/m (≈ ±0.2°); again
  after leaving ±6 mm/m. Line 2 does not beep.
- **✱** back to the clock.

## Calibration

Corrects the mounting of the sensor in the case, e.g. after the back cover
was off. Any flat surface works, it does not have to be level, and it can
be repeated as often as needed:

1. **long #** → `CAL1` / `----`: the watch waits 2 s (the button press
   moves it), measures 2 s, beeps.
2. `CAL2` / ` 180`: turn the watch by 180° **on the same spot**, press
   **#** → `CAL2` / `----`: waits 2 s, measures 2 s, beeps; back to the
   tilt values.

Why the surface tilt does not matter: the first reading is offset + tilt,
the turned one offset − tilt; their mean is the offset of the sensor alone.
After calibration the watch shows the real tilt of the surface it lies on.

The offset is stored in info flash segment D (0x1800: magic `LV`, X and Y
offset) and survives reset and flashing over radio. ✱ during calibration
cancels it, the old offset stays.

## Accuracy

- 1 count of the sensor (±2 g, 10 bit) = 3.9 mm/m; averaging and the
  sensor noise bring the resolution to about 1 mm/m.
- Realistic after calibration ±1–2 mm/m (±0.06–0.11°), limited by the
  temperature drift of the sensor (~1 mg/°C): let the watch cool down off
  the wrist before precise measurements.
- Small angle formula: tilt = 1000 · a / g (no atan), exact enough below
  ~100 mm/m.

## Notes

- The accelerometer is powered only while LEVEL is open (~0.14 mA); the
  CPU wakes 8 times per second for a sample.
- Size about 1.5 KB of flash.
- `make config` → "Spirit level" switches the module on or off.
