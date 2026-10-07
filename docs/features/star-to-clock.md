# STAR returns to the clock

Quick way back to the clock screen from any module, `menu.c`. Added and
checked on the watch on 2026-10-03.

## Usage

| Where | Short ✱ |
|---|---|
| in a module (GIT, BATT, ALTI, …) | straight back to the **clock screen** |
| on the clock screen | opens the menu, **starting at the module used last** |
| in the menu | selects the module (on release); **long ✱ leaves the menu** to the clock |
| in an edit mode (SEt:dt, long # in ALARM) | leaves **without saving** to the clock (since 2026-10-07; long # saves) |

- Example: GIT → ✱ → clock → ✱ → menu shows GIT, UP/DOWN scroll as usual.
- If the menu is left open without choosing, it **always returns to the
  clock** after 10 s.
- **CLOCK is not in the menu** (since 2026-10-07): it is the home screen,
  reached with ✱ from a module, long ✱ in the menu or the timeout, so the
  menu holds only the modules. On the first opening the menu starts at
  the first module.
- Modules running in the background (altimeter, stopwatch) keep running.
- To go from one module to another: ✱ (clock), ✱ (menu at the last
  module), UP/DOWN, ✱.

Built in (no option since 2026-10-04, `make config` only holds user
preferences).

## How it works

- The clock is the first menu entry (`menu_head`): modules are added
  sorted by `menu_order`, and the clock has the lowest (10).
- In `menuitem_handler()` a short STAR in any entry other than the clock
  calls `menu_go_home()` (deactivate the module, remember it in
  `menu_last_item`, activate the clock) instead of opening the menu.
- `menumode_start()` opens the menu at `menu_last_item` when started on the
  clock; `menumode_cancel()` (menu timeout, long ✱) goes to `menu_head`.
- `menumode_next()` / `menumode_prev()` skip `menu_head`, so the clock is
  never shown as a menu entry. STAR in the menu is taken on release
  (`ports_button_pressed(..., 1)`) so that a long press can leave it.
- Cost: ~90 bytes of flash.
