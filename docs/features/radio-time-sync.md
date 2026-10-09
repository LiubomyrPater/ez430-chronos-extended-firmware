# Time sync over radio (SYNC)

Set the watch time from the computer at any moment, without flashing:
open SYNC on the watch, run a command on the computer. Works since
2026-10-10 with the kit's USB dongle and its stock TI firmware.

Status: works, but **not in the user's firmware**: kept as an interesting
feature, off by default (`make config`, SYNC). With SYNC the firmware does
not fit together with EVENT (SimpliciTI takes about 7.7 KB). The time is
set on every radio flashing anyway ([time-on-flash.md](time-on-flash.md)),
and since [boot-after-reset.md](boot-after-reset.md) it survives resets.

## Usage

1. On the computer: `python3 contrib/ChronosTool.py sync` (the dongle's
   serial port needs access rights, as for `make radio-install`).
2. On the watch: open SYNC. Line 2 shows `LInK` while it links to the
   dongle (up to 30 s), then `WAIt`, then `donE` with the new time set.
   The script prints `Watch time set: …`, the time the watch confirmed.
3. ✱ goes back to the clock (any time).

Messages: `LInK FAIL` no link to the dongle within 30 s (script not
running, dongle not plugged in); `CMd FAIL` linked, but no command within
60 s. The broadcast arcs blink while the radio is on.

The radio is on only from opening SYNC until `donE` (or until SYNC is
left); afterwards it is powered down as at boot.

## How it works

- TI's SimpliciTI stack (`simpliciti/`, restored from the old
  openchronos, end device, one connection) is built only with SYNC
  (`CMakeLists.txt`). The radio interrupt is forwarded to it while SYNC
  runs (`drivers/radio.c`, before `RF1AIV` is read: reading it clears the
  pending flag and no frame was ever received).
- `modules/sync.c`: link to the access point, then every 0.5 s a
  ready-to-receive packet `[0x01, 0xCB]` and 10 ms listening. The dongle
  answers with the queued command; `SET_WATCH` (0x03) sets the time and
  date (`[1]` hour | 0x80, `[2]` min, `[3]` sec, `[4..5]` year, `[6]`
  month, `[7]` day; alarm, temperature and altitude in it are ignored),
  then the watch sends a status packet (type 3) with the time as set.
- `contrib/ChronosTool.py sync`: `BM_SPL_Start`, then `BM_SYNC_Start`
  (sync mode alone left the access point idle), then the command
  (`BM_SYNC_SendCommand`, 0x31) again every second with the current time
  until the watch's status packet shows up in the buffer
  (`BM_SYNC_GetBufferStatus` / `ReadBuffer`). The dongle's own status
  byte says "linked" right away, so it cannot be used.

## Pitfalls found on the way

- Shutting the radio down: the driver's `close_radio()` hangs after the
  stack's sleep (SXOFF) in `radio_reset()` → watchdog reset after DONE.
  Now the stack wakes the radio its own way, then `radio_powerdown()`.
- Removing listeners from the message bus inside a listener made the bus
  walk on into freed nodes. Fixed in `messagebus.c` (nodes are only
  disabled during a pass and freed after it); SYNC removes its listeners
  only when it is left anyway.
- The stack's delay uses Timer1, the buzzer's timer: it is reset for the
  buzzer when the radio goes off.

