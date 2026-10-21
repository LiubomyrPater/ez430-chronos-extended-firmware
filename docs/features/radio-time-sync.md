# Time sync over radio (SYNC)

Set the watch time from the computer at any moment, without flashing:
RADIO > SYNC on the watch, a command on the computer. Works since
2026-10-10 with the kit's USB dongle and its stock TI firmware.

Status: works, off by default (`make config`: RADIO, RADIO_SYNC). Since
2026-10-20 it is a function of the RADIO list
([radio-range-test.md](radio-range-test.md)), over the protocol of the
whole set: since 2026-10-21 also over the radio flashing protocol
(default), with the event list: 11 events, the commit and the time in one
session in well under a second (over SimpliciTI the watch asks every
0.1–0.5 s). Flash with the user's other modules (EVENT, LEVEL, RLOG):
WBSL with SYNC and RANGE 82.6 %; SimpliciTI (about 7.7 KB) with SYNC
alone 99.6 %. The time is set on every radio flashing anyway
([time-on-flash.md](time-on-flash.md)), and since
[boot-after-reset.md](boot-after-reset.md) it survives resets.

## Usage

1. On the computer: `python3 contrib/ChronosTool.py sync [events.txt]`
   (the dongle's serial port needs access rights, as for
   `make radio-install`).
2. On the watch: RADIO, SYNC in line 2, **#**. SimpliciTI: line 1 shows
   `LINK` while it links to the dongle (up to 30 s), then `WAIT`. WBSL:
   `WAIT` / ` FIND` while the watch looks for the dongle (every second),
   `RECV` once the session starts. Then `EV  1` … for the events and
   `DONE` in line 2 with the new time set. The script prints
   `Watch time set: …`.
3. ✱ goes back to the clock (any time).

Messages: `FAIL` (line 1, SimpliciTI) no link to the dongle within 30 s
(script not running, dongle not plugged in); `CMD FAIL` no command within
60 s; ` FAIL` in line 2 (WBSL) the watch did not take a command, the
script names it. The broadcast arcs blink while the radio is on.

The radio is on only from # until `DONE` (or until ✱); afterwards it is
powered down as at boot, the arcs stop blinking and # starts a new
session.

## Event list over radio (since 2026-10-18)

`python3 contrib/ChronosTool.py sync events.txt` sends the events file
(the same one the build uses, parsed by `tools/make_events.py`, at most
36 events) before the time. The watch shows `EV  1` … in line 2 while
they come and `EV10` in line 1 when the list is stored, then `donE` after
the time. The list is kept in a main flash segment of its own (512 B,
`ev_store` in `modules/event.c`, magic `ER`) and used by EVENT instead of
the built-in list. The segment is part of the firmware image, so every
flashing (radio or USB) empties it and the built-in list counts again:
send the list again after flashing (the stored list also remembers the
built-in `EVENT_TABLE_ID` it replaced). The done marks of today start
anew with a new list. Without a file `sync` sets only the time, as before.

Own commands of the sync channel, each confirmed by a status packet
`[3, 0x7E, command, index, result]` (0x7E never appears as an hour, so it
cannot be mistaken for the time status); the script resends a command
every second until it sees the confirmation, the watch asks every 0.1 s
instead of 0.5 s once commands come:

| Command | Bytes |
|---|---|
| 0x10 EV_ITEM | [1] index, [2] day, [3] month, [4..5] year (0: yearly), [6] hour, [7] minute, [8..12] text, [13] melody |
| 0x11 EV_COMMIT | [1] count, [2..3] list id (CRC); every item 0..count-1 must have come; count 0: back to the built-in list |
| 0x12 END | the session is over without the time: the script sends it after an error, so the watch does not wait for its timeout |

After `DONE`, `END`, `FAIL` or `CMD FAIL` the radio is off, the arcs
stop blinking and **#** starts a new session. A resent EV_COMMIT (the
script missed the confirmation) is confirmed again without writing; at
first it was answered "items missing", the script stopped before the
time and the watch kept waiting (found on the first try, 2026-10-20).

## How it works

The commands (SET_WATCH, EV_ITEM, EV_COMMIT) are the same bytes on both
protocols and handled by the same code in `modules/sync.c`; only the way
they come differs.

Radio flashing protocol (`drivers/wbsl.c`): the watch sends a
discovery every quiet second; `ChronosTool.py sync` starts one WBSL
session, sends the header with the number of commands once the watch
answered, then each command as one burst (type 2) as soon as the last
one was acknowledged, the time last (filled in right before it goes).
The watch acknowledges each packet from the radio interrupt; a command
it cannot take is not acknowledged, the dongle gives up after ~2 s
(status 128) and the script reports which one. The header is 5 bytes
long (found with an on-screen diagnostic, 2026-10-21; the first try
expected 4 and ignored it). The count's low byte is kept from 1: the
watch tells the discovery answer by `[3]` = 1.

SimpliciTI:

- TI's SimpliciTI stack (`simpliciti/`, restored from the old
  openchronos, end device, one connection) is built only for the
  SimpliciTI set of RADIO (`drivers/rflink.h`). The radio interrupt is
  forwarded to it while a function
  runs (`drivers/radio.c`, before `RF1AIV` is read: reading it clears the
  pending flag and no frame was ever received).
- `modules/sync.c` (linked by `modules/radio.c`): every 0.5 s a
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

