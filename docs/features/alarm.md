# Alarm

One alarm in the ALARM menu entry that rings on chosen week days. Since
2026-10-08; before there were three alarms (two daily ones besides this),
removed as more than such a watch needs (see "More alarms" below).

## Usage

- Line 1: the alarm time. Line 2: the week days it rings on.
- The **bell** shows whether the alarm is on; **#** switches it on/off.
- **Long #** edits it: hours → minutes → day 1 → … → day 7, **#** moves to
  the next field, **UP/DOWN** change the time (hold for fast steps),
  **long #** saves (short beep). **✱** or no button for 10 s: the old
  values are kept (✱ goes to the clock). Short # acts on release, so it
  can be told apart from the long one.
- The alarm rings for up to 30 s with the backlight blinking along and the
  bell blinking on any screen; any button stops it and does nothing else
  (no screen change, no menu, no long press action; the press is ignored
  until the button is released, `ports_buttons_swallow()`). In
  [silent mode](silent-mode.md) only the backlight blinks.
- **Clock screens**: the bell is on while the alarm is on (blinking in
  silent mode). All three clock screens show the same status icons (bell,
  heart, battery, arrows): `display_symbol()` writes them to every virtual
  screen. The bell is not shown in the menu, other modules or SEt:dt.

## Week days

- Monday to Saturday are the digits **1–6** of line 2 (`1` on the half
  digit, which can only show "1"), Sunday is **kcal km mi** right of
  line 2. A day that is on is shown, a day that is off is blank.
- Every day on = a daily alarm. No day on: it never rings, even with the
  bell on. Default after a battery change: 07:00, Monday to Friday, off.
- Editing the days: the day under the cursor blinks, shown whether it is
  on or off; **UP switches it on, DOWN off, and the cursor moves to the
  next day right away**; # moves on without a change.

## How it works

- `modules/alarm.c` checks the alarm in software on every
  `SYS_MSG_RTC_MINUTE` (registered only while it is on). The RTC hardware
  alarm is not used; the CPU wakes every second anyway, so the check costs
  no measurable battery. The hardware alarm would only help if the
  per-second wake-up were switched off
  ([storage mode idea](../ideas/storage-mode.md)).
- Week day from `rtca_time.dow` (0 = Sunday, set when flashing).
- Kept in info flash segment C (0x1880), written on every change, so it
  survives RESET, a battery change and radio flashing. Layout `A1`: time,
  on bit and the week days. Older records are taken over: `A3` (three
  alarms: the weekly third one) and `AL` (single daily alarm: all days).
  Segment D holds the spirit level calibration.
- The bell on the clock screens is drawn by the clock module
  (`clock_icons()`, `alarm_is_set()`, `alarm_is_ringing()`).
- Edit mode additions in `menu.c`: `menu_editmode_next()` (an item can move
  the cursor on after a change) and `menu_editmode_pos()`.

## More alarms

Three alarms (two daily, one weekly, DOWN/UP switching between them, `AL 1`
/ `AL 2` in line 2) existed from d6e0b9e to 2026-10-08, about 0.4 KB more
flash. If more alarms are wanted again: an array of the weekly alarm
(time, on bit, days each), DOWN/UP to switch between them with a number in
line 1 or 2, one flash record with all of them; a daily alarm is just a
weekly one with all days on.
