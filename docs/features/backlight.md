# Backlight

Backlight module `modules/backlight.c` (`make config` → Backlight,
`CONFIG_MOD_BACKLIGHT`). Menu behaviour added and verified on the watch on
2026-10-01 (commits 4dffd88, 992f070); extended to all modules on 2026-10-02
(commit 237ecd7, works as planned on the watch, 2026-10-03).

## Usage

- **BL** on the clock screen: backlight on **only while BL is held**
  (since 2026-10-20, user's wish; before: 5 seconds), nothing carried into
  the menu.
- **Away from the clock screen** (MENU screen, edit modes, any other module
  such as ALTI or the stopwatch): once switched on there, the backlight
  stays on until you are **back on the clock
  screen**, then for 1 more second (1–2 s).
- Safety limit: after 10 seconds without any button press the backlight
  turns off anyway (e.g. the alarm edit mode never closes by itself, or the
  watch is left on another module). Press BL to switch it on again.

| Situation | Backlight |
|---|---|
| BL on the clock screen | while held |
| BL, then ✱ (menu) | off in the menu |
| ✱ (menu), then BL → choose a module | on in the menu and in the module; off 1–2 s after returning to the clock |
| no button pressed for 10 s (menu, edit mode or module) | off |

## Settings

Built in (no options since 2026-10-04), constants in `modules/backlight.c`:
`BACKLIGHT_LINGER` 1 s after returning to the clock (1–2 s, the RTC counts
whole seconds), `BACKLIGHT_IDLE` 10 s without a button press. `make config`
only switches the Backlight module on or off.

## Button fix

The backlight (an electroluminescent foil, its driver switched by a
transistor) shares pin P2.3 with the BL button. While the light is on,
the pin is driven high as an output, and the button driver used to read it
as "BL held": the long press timer kept running, so STAR pressed while the
light was on counted as a long press and opened the time edit instead of the
menu. `drivers/ports.c` now ignores button pins that are configured as
outputs (`P2IN & ~P2DIR`).

## How it works

- The BL button itself switches the backlight on while it is held
  (hardware, P2.3); the firmware keeps it on afterwards by driving the pin
  high as an output. On the clock screen the firmware leaves it to the
  button alone. Seen first while a radio session was linking: the
  firmware was busy and did not latch the light.
- `menu_is_active()` (new in `menu.c`) tells whether the menu or an edit
  mode is open, `clock_is_active()` (`modules/clock.c`) whether the clock
  screen is shown. Without the clock module only the menu and edit modes
  keep the light on.
- The per-second backlight timer is refilled to "linger + 1" while away
  from the clock screen, and counts the seconds without a button press for the idle
  limit.
- Cost: ~50 bytes of flash with the option on, 0 when off.
