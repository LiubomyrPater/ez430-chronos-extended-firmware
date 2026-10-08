# Alarms

Three independent alarms in the ALARM menu entry: alarms 1 and 2 ring
every day, alarm 3 on chosen week days. Checked on the watch on
2026-10-06.

## Usage

- Entering ALARM always shows **alarm 1**. **DOWN** goes to the next alarm
  (1 → 2 → 3 → 1), **UP** back; ▲▼ are on.
- Line 1: the alarm time. Line 2: `AL 1` / `AL 2`; for alarm 3 the week
  days it rings on (below).
- The **bell** shows whether the alarm shown is on; **#** switches it
  on/off.
- **Long #** edits the alarm shown: **#** next field, **UP/DOWN** change
  (hold for fast steps), **long #** saves (short beep). **✱** or no button
  for 10 s: the old values are kept (✱ goes to the clock). Short # acts on
  release, so it can be told apart from the long one.
- An alarm rings for up to 30 s with the backlight blinking along and the
  bell blinking on any screen; any button stops it and does nothing else
  (no screen change, no menu, no long press action; the press is ignored
  until the button is released, `ports_buttons_swallow()`). Alarms with
  the same time ring once. In [silent mode](silent-mode.md) only the backlight
  blinks.
- **Clock screens**: the bell is on while at least one alarm is on
  (blinking in silent mode). All three clock screens show the same status
  icons (bell, heart, battery, arrows): `display_symbol()` writes them to
  every virtual screen. The bell is not shown in the menu, other modules
  or SEt:dt.

## Alarm 3: week days

- Monday to Saturday are the digits **1–6** of line 2 (`1` on the half
  digit, which can only show "1"), Sunday is **kcal km mi** right of
  line 2. A day that is on is shown, a day that is off is blank.
- No day on: alarm 3 never rings, even with the bell on.
- Editing: hours → minutes → day 1 → … → day 7 (# moves on). The day under
  the cursor blinks, shown whether it is on or off; **UP switches it on,
  DOWN off, and the cursor moves to the next day right away**; # moves on
  without a change.

## How it works

- `modules/alarm.c` checks the alarms in software on every
  `SYS_MSG_RTC_MINUTE` (registered only while an alarm is on). The RTC
  hardware alarm holds only one time and is not used any more; the CPU
  wakes every second anyway, so the check costs no measurable battery. The
  hardware alarm would only help if the per-second wake-up were switched
  off ([storage mode idea](../ideas/storage-mode.md)).
- Week day from `rtca_time.dow` (0 = Sunday, set when flashing).
- Alarms kept in info flash segment C (0x1880), written on every change,
  so they survive RESET, a battery change and radio flashing. Layout `A3`:
  three times, on bits and the week days. A record of the earlier single
  alarm (`AL`) is taken over as alarm 1. Segment D holds the spirit level
  calibration.
- The bell on the clock screens is drawn by the clock module
  (`clock_alarm_changed()`, `alarm_is_set()`), like the battery symbol.
- Edit mode additions in `menu.c`: `menu_editmode_next()` (an item can move
  the cursor on after a change) and `menu_editmode_pos()`.
- Flash: about 0.9 KB more than the single alarm.
