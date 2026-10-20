# Radio menu and range test (RADIO > RANGE)

Since 2026-10-09, checked on the watch; off by default and not in the
user's firmware (`make config`, RADIO). The menu entry **RADIO** holds a
list of radio functions with the kit's USB dongle and its stock firmware;
the first one is the range test **RANGE**.

Since 2026-10-20 RANGE runs over the protocol of radio flashing (WBSL,
`drivers/wbsl.c`), without SimpliciTI: RADIO takes ~2 KB instead of
~8 KB. The first range test over SimpliciTI is kept as **SRNGE**, built
only with `make config` RADIO_SMPL ("RANGE over SimpliciTI too").

## Usage

1. On the computer: `python3 contrib/ChronosTool.py wrange` for RANGE
   (`range` for SRNGE), Ctrl+C stops.
2. On the watch: RADIO, the function in line 2 (UP/DOWN choose once there
   are several, DOWN = next), **#** starts it.
3. ✱ stops, switches the radio off and goes back to the clock. After 10
   minutes the radio goes off by itself (` OFF` in line 1).

RANGE: the watch looks for the dongle (` FIND` in line 2), then the
dongle sends a small packet about 9 times a second and the watch
acknowledges each:

- line 1: RSSI of the dongle's packets in dBm, `----` without a packet;
- line 2: seconds with a new packet of the last 10 in percent;
- arcs `(((`: 3 from −60 dBm, 2 from −75 dBm, 1 below, none when lost;
- a double beep after 3 seconds without a packet (link lost); after one
  second without a packet the watch looks for the dongle again, so the
  link comes back on its own;
- **#** while running: count the percentage anew.

The script prints every second how many packets the watch acknowledged
and how long it took (31 ms without repeats, +~313 ms for each repeat),
and starts a new session when the dongle gave up.

SRNGE: `LINK` while the watch links to the dongle (up to 30 s), `FAIL` if
it could not (# tries again). Every second the watch pings the dongle
(its stack answers by itself), same display, RSSI of the answer; after
each ping it sends a report `[0x03, sequence, RSSI, percent]` in the
dongle's data mode, so the script shows what the watch sees.

## Checked on the watch (2026-10-20)

Near the dongle 9–10 packets a second, none lost, −80 dBm at 2–3 m. In
another room far away many packets needed repeats and sessions ended
after 2–70 packets; new sessions were found within 0–9 s, and back near
the dongle the link was steady again without doing anything.

## How it works

- `modules/radio.c`: the list (`fns[]`, one entry per function: name,
  radio on / off, start, every second, #) and the timeout handling; new
  radio functions are added to that list.
- `drivers/wbsl.c`: the radio with the settings of the radio boot loader
  (RFBSL) and the packets of radio flashing. The watch sends a
  broadcast discovery (the dongle answers once per session), the dongle
  sends a header and numbered packets, the watch acknowledges each from
  the radio interrupt (`wbsl_listen()`, forwarded by `drivers/radio.c`).
- `ChronosTool.py wrange`: `BM_WBSL_Start`, the header once the watch
  answered, then a 2 byte burst whenever the dongle waits for data, every
  0.1 s. The dongle **ends the session when the next burst does not come
  soon enough** (0.5 s pauses ended every session after 1–2 packets) and
  after ~2 s without acknowledgements (it repeats a packet every
  ~313 ms); the script then starts a new session.
- SRNGE: `drivers/rflink.c` (shared with SYNC,
  [radio-time-sync.md](radio-time-sync.md); `USE_SIMPLICITI` builds the
  stack when SYNC or RADIO_SMPL is on), the ping is `nwk_ping()` with the
  RSSI kept by `nwk_frame.c` (`nwk_last_rssi`); `ChronosTool.py range`
  uses the data mode (`BM_SPL_Start`, `BM_GetData`).
- Debug modules for the protocol: WBSL (PING, RECV:
  `ChronosTool.py wbsltest [ping|bytes]`) and BSL (copies the radio boot
  loader to main flash for reading it out).

## Not possible with the stock dongle

The dongle never starts a link on its own (only as a simulated BlueRobin
heart rate strap, a closed protocol), so a beacon the watch just listens
to needs own dongle firmware (MSP430F5509 + CC1101, flashed with the
kit's USB programmer through the 4-pin adapter, after reading out the
stock firmware).
An RTL-SDR stick on the computer could also listen to the watch.
