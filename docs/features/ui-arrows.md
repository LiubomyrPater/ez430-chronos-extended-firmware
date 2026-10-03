# Arrows show that UP/DOWN do something

While UP/DOWN change or scroll something on a screen, the **▲ and ▼
arrows blink alternately** (one second each). No arrows: UP/DOWN do
nothing there. Added and checked on the watch on 2026-10-03.

## Where

| Screen | Arrows blink | UP/DOWN |
|---|---|---|
| Edit mode (long ✱: time, date, alarm, …) | the whole time, off when leaving it | change the blinking value (wraps around) |
| STOP, running | yes | record a lap |
| STOP, stopped with laps | yes | scroll the laps (wraps around) |
| STOP, stopped without laps | no | nothing |
| BATT | yes | percent ↔ days |

Other screens keep their own meaning of the arrows:

- **MENU**: both arrows on (steady), as before.
- **ALTI**: a steady arrow is the sign of the relative altitude.
- **Clock screen**: the arrows blink alternately only as the background
  indicator of the altimeter (not in the menu or edit mode).

Lists keep wrapping around (the last entry is followed by the first), so
both directions always work; a "one arrow at the end of a list" variant was
discussed and dropped in favour of the alternating blink.

## Option

`make config` → Ports driver → "Arrows show UP/DOWN functions"
(`CONFIG_UI_ARROWS`, default on). Off: no arrows in these screens.

## How it works

- `menu_arrows(on)` in `menu.c`: on registers a handler for
  `SYS_MSG_RTC_SECOND` that shows the other arrow every second; off
  unregisters it and clears both arrows. The RTC wakes the CPU every
  second anyway, so the blinking costs no extra wake-ups.
- Edit mode: on in `menu_editmode_start()`, off before the module's
  complete/cancel function (which may redraw its own symbols).
- Modules turn the arrows on while UP/DOWN act and off in their
  deactivate function; the menu turns a forgotten blink off when it opens
  or goes back to the clock.
- Cost: ~190 bytes of flash, 2 bytes of RAM.
