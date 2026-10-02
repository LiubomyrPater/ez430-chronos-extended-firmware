# Setting the time when flashing over radio

`make radio-install` sets the watch to the computer's local date and time.
Added and verified on the watch on 2026-10-01 (commit 6a8f513).

## Usage

Nothing to do: flash as usual
([build-and-radio-flashing.md](build-and-radio-flashing.md)). The script
prints `Setting watch time to YYYY-MM-DD HH:MM:SS` shortly before `Done!`,
and the clock is already running with that time on the BOOT screen.

- Accuracy: about ±1–2 s (a default offset of +1 s covers the reboot).
- Local time of the computer, including daylight saving time; the watch
  derives its DST state from the date.
- The time is applied **only once**, on the first boot after flashing. A
  later reset or battery change starts with the default time
  (2021-01-01 00:00) instead of going back to the stale flashing time.
- Flashing with the USB FET (`make usb-install`) does not set the time.

## Options

- `make config` → RTC → "Set time when flashing over radio"
  (`CONFIG_RTC_SET_ON_FLASH`, default on). When off, the firmware contains
  no time block and the script says so.
- `python3 contrib/ChronosTool.py --no-time rfbsl openchronos.txt` (`-T`):
  flash without setting the time.
- `--time-offset SECONDS`: seconds added to the computer's time (default 1),
  for a constant lag.

## How it works

- `boot.c` contains an 18 byte block `flash_time` (magic `OCRFTIME`, year,
  month, day, day of week, hour, minute, second, `applied` flag) in its own
  section at `0xFF6E`, right below the interrupt vectors (`CMakeLists.txt`,
  `--section-start=.flash_time=0xff6e`).
- `ChronosTool.py` finds the block by its magic, sends it as its own chunk
  and fills in the time right before sending it. Because of its address it
  is sent after all code and just before the interrupt vectors (the RF
  updater ignores data sent after the vectors).
- On boot, before the BOOT screen, `apply_flash_time()` starts the RTC with
  this time if the block was filled in and not applied yet, then clears the
  `applied` word in flash (bits can be cleared without erasing).
- `rtca_init()` keeps the RTC running if the boot code started it, instead
  of resetting it to the default time.
- Cost: ~220 bytes of flash.
