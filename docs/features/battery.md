# Battery

Battery driver `drivers/battery.c` and battery screen `modules/battery.c`.
Reworked and checked on the watch on 2026-10-03 (2.99 V at rest / 2.95 V
under load on a nearly new CR2032). The warning symbol on the clock screen
could not be seen yet: it needs a battery below 2.60 V under load.

## Battery screen (BATT)

On opening, dashes are shown while the watch measures (about 1.2 s): once
under load (the backlight flashes for about 0.25 s), then 4 times at rest
(averaged, about 1 s).

| Line / button | Shows |
|---|---|
| Line 1 | estimated remaining capacity, e.g. ` 90 %` |
| **UP / DOWN** (▲▼ blink alternately, see [arrows](ui-arrows.md)) | line 1: percent ↔ estimated days until replacement, e.g. `328d` |
| Line 2 | voltage under load, e.g. `L 2.95` |
| **#** | line 2: under load (`L`) ↔ at rest |

- **Percent** come from the voltage **under load** and a table approximating
  the CR2032 discharge curve: the voltage stays at 2.9–2.8 V for most of the
  life and drops quickly at the end (3.00 V = 100 %, 2.90 V = 80 %,
  2.85 V = 50 %, 2.80 V = 30 %, 2.75 V = 20 %, 2.60 V = 10 %, 2.40 V = 5 %,
  2.00 V = 0 %). Only an estimate: temperature, load and brand change the
  curve.
- **Days** = percent × expected battery life (`make config` → Battery Display
  → "Expected battery life in days", default 365). The watch does not know
  its real consumption; adjust the value after a battery change.
- Under load means with the backlight LED on (a few mA). An old cell with a
  high internal resistance drops much more under load than at rest; a fresh
  one drops only a few hundredths of a volt.

## Measurements

| When | What |
|---|---|
| start (after flashing or reset) | under load (short backlight flash) |
| every day at 12:00 (`CONFIG_BATTERY_LOAD_TEST_HOUR`) | under load |
| opening BATT | under load, then at rest |

There is no measurement every minute any more (the old per-minute
measurement and its filter were removed).

## Warning on the clock screen

Based on the voltage under load, shown only on the clock screen:

| Voltage under load | Battery symbol | Meaning |
|---|---|---|
| ≥ 2.60 V | off | fine |
| < 2.60 V (about 10 % left) | **on** | replace the battery soon |
| < 2.30 V | **blinking** | readings no longer reliable (the voltage measurement uses a 2.0 V reference, sensors, radio and display contrast suffer) |

The symbol goes back with 0.05 V hysteresis (off from 2.65 V, steady from
2.35 V), so it does not flicker around a threshold and clears if the voltage
recovers, e.g. after cold.

## Options (`make config`)

Battery driver:

| Option | Default |
|---|---|
| Background Battery Monitor (`CONFIG_BATTERY_MONITOR`) | on: measurements at start / daily and the warning |
| Battery warning: symbol on below (`CONFIG_BATTERY_WARN_VOLTAGE`, 10 mV) | 260 |
| Battery warning: symbol blinks below (`CONFIG_BATTERY_CRITICAL_VOLTAGE`, 10 mV) | 230 |
| Daily battery test under load (`CONFIG_BATTERY_LOAD_TEST`) | on |
| Hour of the daily battery test (`CONFIG_BATTERY_LOAD_TEST_HOUR`) | 12 |

Battery Display: the module, "Show voltage" (line 2) and "Expected battery
life in days" (365).

## Notes

- The LCD font has upper case letters only; `D` is drawn as "d" (a lower
  case `d` in a string shows nothing).
- Without the clock module the warning symbol is not shown.
