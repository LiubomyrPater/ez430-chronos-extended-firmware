# Backlight

Backlight module `modules/backlight.c` (`make config` → Backlight,
`CONFIG_MOD_BACKLIGHT`). Menu behaviour added and verified on the watch on
2026-10-01 (commits 4dffd88, 992f070).

## Usage

- **BL** button: backlight on for 5 seconds.
- **In the menu or an edit mode** (MENU screen with short ✱, editing time,
  alarm etc. with long ✱): the backlight stays on as long as the menu is
  open, whether it was switched on before or inside the menu, and stays on
  for at least 1 more second after leaving it.
- Some edit modes (e.g. the alarm) never close by themselves; the backlight
  still turns off after 10 seconds without any button press. The edit mode
  stays open.

## Options (`make config` → Backlight)

| Option | Default | Meaning |
|---|---|---|
| Keep backlight on in menu (`CONFIG_MOD_BACKLIGHT_MENU`) | on | the menu behaviour above |
| Seconds to keep backlight on after leaving menu (`..._MENU_LINGER`) | 1 | the light stays on 1–2 s (the RTC counts whole seconds) |
| Seconds without button press to turn backlight off in menu (`..._MENU_IDLE`) | 10 | safety limit for edit modes that never close |

## Button fix

The backlight LED shares pin P2.3 with the BL button. While the light is on,
the pin is driven high as an output, and the button driver used to read it
as "BL held": the long press timer kept running, so STAR pressed while the
light was on counted as a long press and opened the time edit instead of the
menu. `drivers/ports.c` now ignores button pins that are configured as
outputs (`P2IN & ~P2DIR`).

## How it works

- `menu_is_active()` (new in `menu.c`) tells whether the menu or an edit
  mode is open.
- The per-second backlight timer is refilled to "linger + 1" while the menu
  is active, and counts the seconds without a button press for the idle
  limit.
- Cost: ~50 bytes of flash with the option on, 0 when off.
