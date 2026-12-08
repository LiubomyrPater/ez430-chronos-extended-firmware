# Blinking icon in the menu

Since 2026-10-09: in the menu, besides the name of the selected entry in
line 2, its icon blinks, so the modules are recognised at a glance.

| Entry | Icon |
|---|---|
| STOP | stopwatch |
| ALARM | bell |
| BATT | battery |
| EVENT | heart |
| ALTI | unit "m" right of line 1 |
| RADIO | all three broadcast arcs `(((` (kept, user 2026-12-07) |
| RLOG (debug) | record |
| others (LEVEL, RESET, SET:DT, …) | none |

## How it works

- `menu_set_icon(entry, icon, count)` (`menu.h`): a module gives its menu
  entry `count` LCD symbols from `icon` on (3 for the broadcast arcs),
  usually right on the result of `menu_add_entry()`.
- `menu.c` blinks the icon of the selected entry (`SEG_ON | BLINK_ON`)
  and switches it off when scrolling on, when an entry is opened (the
  module then draws its own symbols, e.g. BATT the steady battery) and
  when the menu is left without choosing (long ✱, 10 s timeout).
- In the menu the clock is not active, so its status icons (bell, heart,
  battery warning) are off there anyway; it redraws them when it comes
  back. A stopwatch running in the background keeps flashing its own icon.
- Cost: about 220 bytes of flash and 2 bytes of RAM per menu entry.
