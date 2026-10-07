# Setting the time and date: SET:DT

The time is set automatically when flashing over radio (see
[time-on-flash.md](time-on-flash.md)), so setting it by hand is rare. To
avoid changing it by accident, it moved from long ✱ on the clock screen to
its own menu entry. Added and checked on the watch on 2026-10-04.

## Usage

- ✱ on the clock → UP/DOWN to **SEt:dt** (the last menu entry) → ✱: the
  edit mode starts right away.
- **#** next field (hours → minutes → year → month → day → 12/24h),
  **UP/DOWN** change it, **long #** saves (short beep), **✱** leaves without
  saving (since 2026-10-07, the same in every edit mode). Holding UP/DOWN longer than 1 s
  steps on by itself, 10 steps per second (in every edit mode, e.g. the
  alarm time too; added 2026-10-06).
- After saving or the idle timeout the watch returns to the clock screen.
- Saving without any change keeps the running time (before, every save
  reset the seconds to 00).
- Long ✱ on the clock screen no longer edits the time; since 2026-10-06 it
  switches the sound off/on ([silent-mode.md](silent-mode.md)).

No option: the entry is always there with the clock module.

## How it works

- `mod_clock_set_init()` in `modules/clock.c` adds the entry; it is called
  from `openchronos.c` after all modules, so it is the last menu entry.
- Activating it shows the clock screens and calls `edit_activate()`; at
  the end of the edit mode `menu_go_home()` (now public in `menu.c`)
  returns to the clock.
- `edit_changed` is set by every value change; `edit_save()` without
  changes behaves like cancel.
- A `:` in a menu entry name lights the colon of line 2 at that place
  (`menumode_show_name()` in `menu.c`).
