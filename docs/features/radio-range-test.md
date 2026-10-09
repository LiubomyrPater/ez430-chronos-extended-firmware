# Radio menu and range test (RADIO > RANGE)

Since 2026-10-09, checked on the watch; off by default and not in the
user's firmware (`make config`, RADIO). The menu entry **RADIO** holds a
list of radio functions over SimpliciTI to the kit's USB dongle with its
stock firmware; the first one is the range test **RANGE**.

## Usage

1. On the computer: `python3 contrib/ChronosTool.py range` (Ctrl+C stops).
2. On the watch: RADIO, the function in line 2 (UP/DOWN choose once there
   are several, DOWN = next), **#** starts it. `LINK` while the watch
   links to the dongle (up to 30 s), `FAIL` if it could not (# tries
   again).
3. ✱ stops, switches the radio off and goes back to the clock. After 10
   minutes the radio goes off by itself (` OFF` in line 1).

RANGE, every second the watch pings the dongle (the dongle's stack
answers by itself, the computer is not involved):

- line 1: RSSI of the answer in dBm, `----` without an answer;
- line 2: answered pings of the last 10 in percent;
- arcs `(((`: 3 from −60 dBm, 2 from −75 dBm, 1 below, none when lost;
- a double beep when 3 pings in a row got no answer (link lost);
- **#** while running: count the percentage anew.

After each ping the watch sends a report `[0x03, sequence, RSSI,
percent]` in the dongle's data mode; the script prints what the watch
sees and how many reports the dongle missed (the other direction).

## How it works

- `modules/radio.c`: the list (`fns[]`, one entry per function: name,
  start, every second, #) and the link / timeout handling; new radio
  functions are added to that list.
- `drivers/rflink.c`: link to the access point and radio off, shared with
  SYNC ([radio-time-sync.md](radio-time-sync.md)); `USE_SIMPLICITI` in
  `drivers/rflink.h` builds the stack when SYNC or RADIO is on.
- The ping is `nwk_ping()` (SMPL_Ping() would need the stack's
  EXTENDED_API). The stack kept the RSSI only for application frames, so
  `nwk_frame.c` now also stores it for every frame (`nwk_last_rssi`).
- `ChronosTool.py range`: `BM_SPL_Start` (data mode, the dongle links and
  answers pings), then `BM_GetData` four times a second.
- Flash: the daily firmware with RADIO is 30 308 B (92.9 %); SYNC on top
  would add about 0.9 KB.

## Not possible with the stock dongle

It never sends on its own, so a beacon the watch just listens to needs own
dongle firmware (MSP430F5509 + CC1101, flashed with the kit's USB
programmer through the 4-pin adapter, after reading out the stock
firmware).
An RTL-SDR stick on the computer could also listen to the watch.
