# Arrows show that UP/DOWN do something

While UP/DOWN change or scroll something on a screen, **▲ and ▼ are on**
(steady, like in the menu). No arrows: UP/DOWN do nothing there. Added
2026-10-03, steady instead of blinking since 2026-10-04.

## Where

| Screen | Arrows on | UP/DOWN |
|---|---|---|
| Edit mode (SEt:dt, long # in ALARM, …) | the whole time, off when leaving it | change the blinking value (wraps around) |
| STOP, running | yes | record a lap |
| STOP, stopped with laps | yes | scroll the laps, DOWN next (wraps around) |
| STOP, stopped without laps | no | nothing |
| BATT | yes | percent ↔ days |
| ALARM | yes | DOWN next alarm, UP back |

Other screens keep their own meaning of the arrows:

- **MENU**: both arrows on (steady), as before.
- **ALTI**: a steady arrow is the sign of the relative altitude.
- **Clock screen**: blinking arrows only come from the altimeter running in
  the background (side of the zero point, a fast arrow when moving back,
  see [altimeter](altimeter.md); not in the menu or edit mode), so blinking
  means "altimeter", steady means "UP/DOWN scroll". The arrows set by the
  menu and the modules always clear the LCD blink bit.

In the menu and in lists **DOWN goes to the next entry**, UP back, like
down a list (since 2026-10-06; before, UP was next). In the edit mode UP
still increases the value.

Lists keep wrapping around (the last entry is followed by the first), so
both directions always work. Tried and dropped: one arrow at the end of a
list, and arrows blinking alternately in the modules (too busy, and
different from the menu).

Built in (no option since 2026-10-04).

## How it works

- `menu_arrows(on)` in `menu.c` turns both arrows on or off.
- Edit mode: on in `menu_editmode_start()`, off before the module's
  complete/cancel function (which may redraw its own symbols).
- Modules turn the arrows on while UP/DOWN act and off in their
  deactivate function.
- Cost: under 100 bytes of flash.
