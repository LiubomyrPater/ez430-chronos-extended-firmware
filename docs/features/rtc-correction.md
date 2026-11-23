# Clock correction (RTC calibration)

Since 2026-10-05 (d5219cc), checked on the watch 2026-11-23.

The 32 kHz crystal of each watch runs a little fast or slow. `make config`
→ "Clock correction (ppm, + if the watch runs fast)",
`CONFIG_RTC_CORRECTION_PPM`, corrects it in hardware (RTCCTL2 of the RTC):
steps of ~2 ppm when the watch is fast, ~4 ppm when slow, range −250 … +125.

## Measuring

1. Flash (the time is set on flashing), then leave the watch 1–2 weeks
   without flashing or setting the time.
2. Compare with an exact clock: seconds gained (+) or lost (−).
3. ppm = seconds / days × 11.6 (1 s per day ≈ 11.6 ppm).

## The user's watch

| Period | Drift | Result |
|---|---|---|
| 2026-10-27 → 2026-11-13, no correction (17.2 days) | +31 s, 1.8 s/day | 20.8 ppm → set **21** |
| 2026-11-13 → 2026-11-23, 21 ppm (10 days) | 0 s ("second for second") | under ~0.1 s/day, kept |

The value lives in the user's `config.h` (copy: `docs/config.user.h`).
Room temperature changes the crystal's rate a little (it is tuned for
25 °C, slower when colder): on the wrist it stays close to that.
