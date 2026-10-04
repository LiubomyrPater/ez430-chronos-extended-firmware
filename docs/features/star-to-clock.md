# STAR returns to the clock

Quick way back to the clock screen from any module, `menu.c`. Added and
checked on the watch on 2026-10-03.

## Usage

| Where | Short ✱ |
|---|---|
| in a module (GIT, BATT, ALTI, …) | straight back to the **clock screen** |
| on the clock screen | opens the menu, **starting at the module used last** |
| in the menu | selects the module (as before) |
| in an edit mode (SEt:dt, long ✱ in ALARM) | saves and leaves the edit mode (as before) |

- Example: GIT → ✱ → clock → ✱ → menu shows GIT, UP/DOWN scroll as usual.
- If the menu is left open without choosing, it **always returns to the
  clock** after 10 s.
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
  clock; `menumode_cancel()` (menu timeout) goes to `menu_head`.
- Cost: ~90 bytes of flash.
