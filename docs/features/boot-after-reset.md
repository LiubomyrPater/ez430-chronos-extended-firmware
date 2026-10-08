# Clock back right away after an unexpected reset

The BOOT screen waits for a button only when that is useful. After an
unexpected reset the watch starts the firmware at once with the time kept,
so alarms and reminders still ring. Checked on the watch on 2026-10-08.

## When the BOOT screen waits

| Reset | BOOT waits | Time |
|---|---|---|
| battery change (or first start) | yes | default 2021-01-01 00:00 |
| first boot after radio flashing | yes, as before | time of the computer |
| RESET menu entry | yes, to flash | **kept** (before: lost) |
| 4th reset within a minute (crash loop) | yes | kept |
| any other: brownout when the buzzer or backlight pull the battery down, watchdog, key violation, ESD | **no**, the clock comes right back | kept, about 1 s lost |

- **DOWN** held during a reset still enters the radio updater (RFBSL),
  also when BOOT does not wait.
- A firmware that crashes over and over stops on BOOT after the third
  quick reset, so radio flashing is always possible (the count is cleared
  after a minute of running).

## How it works

- A reset that is a BOR (brownout, RESET entry, power-on) stops and resets
  the RTC; a PUC (watchdog, key violations) keeps it running. The RAM is
  kept in both cases unless the power was gone (battery change).
- `drivers/rtca.c` copies the time every second into a `.noinit` RAM block
  (not cleared at start, magic `RT` and a check word). On boot
  `rtca_restore_saved()` starts the RTC again from it if it is not running;
  then `rtca_init()` keeps the running RTC as for the flashing time.
- `boot.c` `boot_must_wait()` decides, with a `.noinit` block (magic `BT`):
  RAM new (battery change), flashing time just applied, no valid time,
  the RESET entry asked for BOOT (`boot_request_wait()` in
  `modules/reset.c`), or 3 resets without BOOT in a row → wait; otherwise
  start right away. `boot_running()` (every RTC minute, `openchronos.c`)
  clears the count.
- The BOOT loop moved from the naked `crt_0042` into a normal function
  `boot_menu()` (no locals or return in naked code).
- Test: debug module **CRASH** ([debug-modules.md](debug-modules.md)):
  # resets like a brownout (software BOR), long # like a watchdog (PUC).
- Cost: about 0.6 KB of flash, 20 bytes of RAM.
- The watchdog is still off in the user's config (`USE_WATCHDOG`); with
  this change it could be switched on, a hang would then recover by itself
  within 16 s.
