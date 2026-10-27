# Debug modules

Test screens and diagnostics from the experiments, kept in the source but
**off in the daily firmware**. They are listed in their own part
**Debug** at the end of `make config` (with the old options "Build debug
code", kept for wired debugging with the USB FET, and "Show runloop
indicator"); switch one on, build and flash. Added 2026-10-07.

## The DEBUG entry (since 2026-10-21)

The debug modules are not in the menu itself: with any of them on, the
menu has one entry **DEBUG** (at the end). In it line 1 shows `DBG`,
line 2 the debug module; UP/DOWN choose it (DOWN = next), **#** opens
it. In the module everything is as before (its own UP/DOWN/#), **✱**
goes back to the clock as everywhere; the menu then opens at DEBUG.
Modules register with `menu_add_debug_entry()` instead of
`menu_add_entry()` (`menu.c`, a second ring of entries).

| Screen | Module | What it shows | Result of the experiment |
|---|---|---|---|
| AXYZ | `acctest` | one accelerometer axis in mg, UP/DOWN switch X/Y/Z | BMA250 driver checked ([accelerometer.md](accelerometer.md)) |
| BUZZ | `buzztest` | UP/DOWN play every note, line 1 octave and note | from the fork: find the loudest notes |
| SEG | `segtest` | DOWN/UP step through the LCD symbols, number in line 1 | found kcal/km/mi for the alarm's Sunday |
| CRASH | `crashtest` | # software BOR (like a brownout), long # watchdog password violation (PUC) | clock back at once with the time, BOOT on the 4th reset in a minute |
| RLOG | `resetlog` | the last 8 resets: time, cause and day (e.g. `Wdt08`), DOWN older, long # clears | watchdog trial 2026-10-08 |
| WBSL | `wbsltest` | radio flashing protocol without SimpliciTI: PING (discovery, RSSI), RECV (a test burst, sum and count) | protocol works, the dongle answers discovery once per session |
| BSL | `bsldump` | # copies the radio boot loader (BSL flash) to main flash for the USB FET | radio settings of RFBSL read out |
| AWAKE | `awake` | page 1: CPU µs awake per second and wake-ups (quietest full minute); page 2: RTC second interrupts / second messages, page 3 "LA": wake-ups (last minute) | 48 µs/s, 459 µs/s with the altimeter; 2026-10-08: 141 µs/s, 60/60/61 — no second missed |

Details of the experiments: [../ideas/fun-experiments.md](../ideas/fun-experiments.md),
[../ideas/accelerometer.md](../ideas/accelerometer.md),
[../ideas/storage-mode.md](../ideas/storage-mode.md).

## Notes

- Each module is wrapped in `#ifdef CONFIG_MOD_…`, so when it is off it
  adds nothing to the firmware, not even an interrupt handler. All of
  them together add about 7 KB (27.4 KB in total, fits).
- AXYZ and LEVEL power the accelerometer only while their screen is
  open, so they do not get in each other's way.
- Hooks outside the modules, compiled only when the module is on:
  `ports_masked` in `drivers/ports.c` (WIRE), the awake time counter in
  the main loop of `openchronos.c` (AWAKE).
- How it works in `make config`: a module `.cfg` with `group = debug` is
  listed under Debug (`tools/modules.py`, `tools/config.py`).
