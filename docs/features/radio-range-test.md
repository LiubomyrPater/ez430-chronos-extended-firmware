# Radio menu (RADIO): SYNC, range test, key remote

Since 2026-10-09, checked on the watch; off by default (`make config`,
RADIO). The menu entry **RADIO** holds a list of radio functions with the
kit's USB dongle and its stock firmware.

## One protocol for all functions (since 2026-10-20)

`make config` chooses the protocol for the whole set, never mixed:

| | Radio flashing protocol (WBSL, default) | TI's SimpliciTI (RADIO_SMPL) |
|---|---|---|
| Code on the watch | `drivers/wbsl.c`, RADIO with SYNC and RANGE ~3 KB | `simpliciti/` + `drivers/rflink.c`, ~7 KB more |
| SYNC (time, event list) | yes, one fast session | yes, [radio-time-sync.md](radio-time-sync.md) |
| RANGE | yes | yes |
| INFO (messages from the computer and devices) | yes, with a background check every 5 minutes | yes, # only, the computer only |
| CLICK | not possible: the computer sees no data from the watch | yes |
| CTRL (remote for devices) | yes | no (the devices use the WBSL radio settings) |
| JAM (jammer detector) | yes | yes (no dongle; builds the WBSL driver in) |

Each function can be left out (`make config` RADIO_SYNC, RADIO_RANGE,
RADIO_KEYS, all on by default). Sizes with the user's other modules
(EVENT, LEVEL, RLOG, …), SimpliciTI: SYNC alone 99.6 %, SYNC + CLICK
without RLOG 97.9 %, all three do not fit with LEVEL and RLOG (92.8 %
without both, the test firmware of 2026-10-20). WBSL with SYNC and RANGE
and all of the user's modules: 82.6 %.

The computer side takes the protocol from `config.h`
(`CONFIG_MOD_RADIO_SMPL`), or `-P smpl|wbsl`:
`python3 contrib/ChronosTool.py sync|range|keys`.

## Usage

1. On the watch: RADIO shows the list, the function in line 2
   (UP/DOWN, DOWN = next). The radio is off while choosing.
2. **#** enters the function and starts it (INFO: shows its messages
   first). Inside a function UP/DOWN are its own and never switch to
   another one (since 2026-10-27, user); **✱** goes back to the clock,
   RADIO opens at the list again. SimpliciTI: `LINK` while the watch
   links to the dongle (up to 30 s, the buttons wait), `FAIL` if it
   could not.
3. It runs until it is done (SYNC), **✱** (radio off, back to the clock)
   or 10 minutes without a button press (` OFF`). # then starts it again.

### RANGE

`ChronosTool.py range` (Ctrl+C stops), then RADIO > RANGE > #.

- line 1: RSSI in dBm, `----` without an answer;
- line 2: seconds with an answer of the last 10 in percent;
- arcs `(((`: 3 from −60 dBm, 2 from −75 dBm, 1 below, none when lost;
- a double beep after 3 seconds without an answer (link lost);
- **#** while running: count the percentage anew.

SimpliciTI: every second the watch pings the dongle (its stack answers
by itself) and sends a report `[0x03, sequence, RSSI, percent]` in the
dongle's data mode; the script prints what the watch sees and how many
reports the dongle missed.

WBSL: the watch looks for the dongle (` FIND` in line 2), then the dongle
sends a small packet about 9 times a second and the watch acknowledges
each; after a second without one the watch looks for the dongle again, so
the link comes back on its own. The script prints every second how many
packets were acknowledged and how long it took (31 ms without repeats,
+~313 ms per repeat) and starts a new session when the dongle gave up.

The two percentages differ: SimpliciTI counts one ping a second that
must make it both ways at the first try, WBSL a second with at least one
of ~9 packets (repeats included). At the edge of the range WBSL shows
more; compare the dBm at the same place instead (the transmit power is
the same, +1 dBm).

### CLICK (SimpliciTI only; was KEYS)

The watch as a key remote: `ChronosTool.py click [UP DOWN NUM]`, then
RADIO > CLICK > #. UP, DOWN and # press keys on the computer (xdotool key
names, default `Prior Next F5`: previous / next page or slide, start the
slide show); line 1 shows the button sent last. The watch sends
`[0x02, key, sequence, 0]` (# 0x20, UP 0x30, DOWN 0x40, as TI's PPt
mode) in the dongle's data mode, the script polls `BM_GetData` 20 times a
second and presses a key for every new sequence number. There is no
acknowledgement: the script prints each press with its number. Radio
asleep between presses.

### INFO: messages from the computer and from devices (since 2026-10-22)

The pager PAGE (2026-10-22) became INFO on 2026-10-27 (user): the watch
asks "anything for me?", **whoever has news answers** — the computer
through the dongle or a device with its own 868 MHz radio (a small
firmware that answers the watch's discovery and sends its messages as a
WBSL session, see below). No list of devices on the watch: the device's
name is in its text (`BOIL E4`, `PUMP OK`).

- A device with news (a new error, an error gone) answers and sends all
  of it in one session, one message per error; then it keeps quiet
  until something changes. Within one check the watch asks again every
  quiet second until nobody answers, so several devices come one after
  the other (devices answer after a short random delay, the watch takes
  the first).
- The watch keeps the **last 3 messages** (the oldest goes). RADIO >
  INFO: line 1 their number (`----` none), line 2 the oldest, scrolling
  when longer than 5 characters; **#** deletes it (read) and shows the
  next; without messages # checks now (`FIND`, then the messages or
  `NONE`). The first # in INFO only opens the box (radio off), the
  next # checks. Checked on the watch 2026-12-08 (messages from the
  computer, background check); fixed then: after the last message was
  read, line 2 showed `INFO` plus the last character of that message.
- WBSL: a background check every 5 minutes (one discovery, ~0.1 s of
  radio; a session only when someone answers). **Long #** in INFO:
  ` ON` / ` OFF` (off after a reset or flashing). SimpliciTI: the computer only,
  # only.
- New messages: the watch opens INFO and beeps (silent mode: the
  backlight blinks), once the menu is closed.
- Computer: `ChronosTool.py info [file]` watches a file (default
  `info.txt` next to `config.h`, git-ignored); the lines written into it
  are held until the watch takes them, one message each, then the file
  is emptied and the messages added to `info.log`. Any program can write
  into the file. Up to 32 characters per message; the watch shows A–Z,
  0–9, `- = ?` (lower case raised, the rest blank).
- Protocol: TEXT commands of the sync engine (`modules/sync.c`, 0x13:
  offset, total length, up to 16 characters; offset 0 starts a message),
  WBSL sessions padded with NOP (0x14) when they would have one packet;
  over SimpliciTI END closes the check.

### CTRL: remote for devices (since 2026-10-27, not tried with a device yet)

For devices with their own 868 MHz radio (the settings of
`drivers/wbsl.c`), the user's design: no list of devices or commands.

- RADIO > CTRL > #: **UP** / **DOWN** send a key, **UP and DOWN
  together** a third one (all on release); every device that hears it
  acts and answers. Sent again every 50 ms until a device answers
  (`OK`, a short beep) or 2 s have passed (`FAIL`, a low beep).
- **Which devices hear it: the transmit power**, three levels shown by
  the arcs (1 arc −30 dBm, 2 arcs 0 dBm, 3 arcs +12 dBm). Long UP / DOWN
  change it; entering CTRL always starts at the lowest, so only the
  device next to the watch reacts.
- **Quick access at full power** (e.g. a gate), on the clock screen
  only: hold **✱** and press **UP**, or hold **#** and press **DOWN**, or
  hold **UP and DOWN** together for a second (the third key)
  (on the clock ✱ and # act on release, since 2026-10-27 also # for the
  screens, so they wait; press the second button within a second, a
  longer ✱ alone switches the silent mode). The key
  goes again and again while the button is held, until a device answers
  (beep) or 10 s.
- Packets: watch → all `[6, 0x00, 0xAD, 0x20, key, sequence, level]`
  (key 0x30 UP, 0x40 DOWN, 0x50 both, level 0–2); device → watch
  `[4, 0xAD, its address, 0x21, sequence]`. A device acts once per
  sequence number (repeats are the same press) and may also check the
  RSSI of the watch.
- First device planned: the EGR control module (its own CC1101 radio, three modes on UP / DOWN / both).
- CLICK (the computer, SimpliciTI) and CTRL (devices, WBSL) are the two
  remotes. CLICK was called KEYS until 2026-12-02 (the make config option
  is still RADIO_KEYS; `ChronosTool.py keys` still works).

### JAM: jammer detector (since 2026-11-26, kept as an optional function)

Is someone jamming phones or radio devices nearby (user's request)? A
jammer fills a whole band with noise, a phone or a base station only one
or two channels. The radio steps through four bands in 1 MHz steps
(812 kHz filter, ~1.3 ms a channel, 110 channels, ~0.15 s a sweep) and
counts the channels above −85 dBm (noise about −105 dBm); a band at least
60 % full in two sweeps in a row is a jammer. No dongle (`own_radio`),
nothing sent. Code: `modules/jam.c` (~1.2 KB).

| Band | Channels | Why there |
|---|---|---|
| `J 800` | 822–862 MHz | the LTE 800 duplex gap (822–831, nothing sends there) and the phones' band (832–862) |
| `J 900` | 870–924 MHz | GSM 900 phones (880–915) and the gap 916–924 |
| `J 868` | 863.5–869.5 MHz | alarms, meters, remotes (SRD) |
| `J 433` | 430.5–436.5 MHz | car keys, gates (weak: the antenna is made for 868 MHz) |

The base stations' bands (791–821, 925–960 MHz) are left out: near a mast
they are full without any jammer. **Out of reach**: jammers only on
1800 / 2100 / 2600 MHz, Wi-Fi or GPS.

- RADIO > JAM > # (the list shows the background check `ON` / `OFF`), #
  again: checks continuously. Line 1 how full the fullest band is
  (percent), line 2 `   OK` or the jammed band (`J 900`), the arcs the
  fill (3 from 60 %, 2 from 30 %, 1 from 10 %); a beep (silent mode: the
  backlight) when a jammer appears. ✱ leaves, radio off.
- **Long #** in the list: background check every 10 minutes `ON` /
  `OFF` (two sweeps, ~0.3 s of radio, ~8 µA on average; off after a
  reset). A jammer found opens RADIO > JAM with the band and beeps.
- A single phone in a call or the dongle fills a few percent of a band at
  most; only a jammer reaches 60 %. Not tested with a real jammer (owning
  or using one is illegal); checked for false alarms only.
- **High current, resets on a weaker battery (2026-11-26):** JAM is the
  hungriest radio function: the receiver on, a calibration on every one
  of the 110 channels and the CPU busy at 12 MHz, about 20 mA. On the
  user's watch it worked a few times, then the watch reset; RLOG showed
  `SUS` (the supply supervisor: the CR2032 dipped under the load). The
  receiver is now idle between the 20 Hz ticks (about half the average
  current), but the peak stays. Kept as a possible function as it is
  (user); lowering the peak is not worth the effort (user, 2026-12-07),
  it stays documented only. Ways if it were ever needed: wait for calibration and RSSI in low-power
  sleep instead of busy loops, refuse to scan (`BATT`) on a low battery
  voltage, or a fresh battery.

### The arcs `(((` (since 2026-10-27, user's design)

- All three **blinking** on the clock screen: INFO messages kept.
- **Growing** one per second, then all off: a radio function at work —
  INFO from the largest arc (on the clock: the background check is on),
  the others from the smallest (LINK, FIND, waiting in SYNC, CLICK).
- RANGE with a link: signal bars as above.
- In the menu the entry RADIO blinks its three arcs like every entry
  blinks its icon.

## Checked on the watch

- 2026-10-09: RANGE over SimpliciTI.
- 2026-10-20: RANGE over WBSL near the dongle 9–10 packets a second, none
  lost, −80 dBm at 2–3 m; in another room far away many repeats,
  sessions of 2–70 packets, new sessions found within 0–9 s, back near
  the dongle steady again by itself.
- 2026-10-20, SimpliciTI set: SYNC, RANGE and CLICK from the RADIO list
  (CLICK: # reloaded the browser page with F5; slides still to try).
- 2026-12-08: the two levels (list, then inside a function; ✱ back to
  the clock, RADIO opens at the list), INFO with the computer and the
  background check.

## How it works

- `modules/radio.c`: the list (`fns[]` of `struct radio_fn` in
  `modules/radio.h`: name, start, every second, buttons, stop), the link
  for the chosen protocol, the timeout, RANGE and CLICK;
  `radio_fn_end()` when a function is done by itself. SYNC is in
  `modules/sync.c`. New functions are added to `fns[]`.
- `modules/radio.h` turns the make config choice into `RADIO_SET_SMPL` /
  `RADIO_SET_WBSL` and `RADIO_SYNC` / `RADIO_RANGE` / `RADIO_KEYS`;
  `drivers/rflink.h` builds SimpliciTI only for the SimpliciTI set,
  `drivers/wbsl.h` the WBSL driver for the WBSL set (and the WBSL debug
  module).
- `drivers/wbsl.c`: the radio with the settings of the radio boot loader
  (RFBSL) and the packets of radio flashing. The watch sends a
  broadcast discovery (the dongle answers once per session), the dongle
  sends a header and numbered packets, the watch acknowledges each from
  the radio interrupt (`wbsl_listen()`, forwarded by `drivers/radio.c`).
  The dongle **ends a session when the next burst does not come soon
  enough** (0.5 s pauses ended every session after 1–2 packets) and after
  ~2 s without acknowledgements, so the script sends every 0.1 s.
- SimpliciTI: `drivers/rflink.c` links to the access point; the ping is
  `nwk_ping()` with the RSSI kept by `nwk_frame.c` (`nwk_last_rssi`); the
  script uses the data mode (`BM_SPL_Start`, `BM_GetData`).
- Debug modules for the protocol: WBSL (PING, RECV:
  `ChronosTool.py wbsltest [ping|bytes]`) and BSL (copies the radio boot
  loader to main flash for reading it out).

## Not possible with the stock dongle

The dongle never starts a link on its own (only as a simulated BlueRobin
heart rate strap, a closed protocol), and over WBSL it cannot pass data
from the watch to the computer. A beacon the watch just listens to, or
CLICK over WBSL, need own dongle firmware (MSP430F5509 + CC1101, flashed
with the kit's USB programmer through the 4-pin adapter, after reading
out the stock firmware).
An RTL-SDR stick on the computer could also listen to the watch.
