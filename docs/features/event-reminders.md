# Event reminders (EVENT)

Birthdays and other yearly or one-time events, written in a text file and
built into the firmware. At the time of an event the watch shows it and
plays its melody. Checked on the watch on 2026-10-07.

## The events file

`events.txt` in the project folder, **not in git** (private); the format is
in [events.example.txt](../../events.example.txt):

```
# DD.MM[.YYYY]  HH:MM  TEXT  [MELODY]
15.03       09:00  BDAY   birthday
24.12.2026  18:00  GIFT
```

- No year: every year (29.02 only in leap years); with a year: once.
- TEXT: up to 5 characters for line 2: Latin letters (as the 7-segment
  font allows: V looks like u, G like 9, Z like 2), digits, space, `- _ = ?`.
- MELODY: a file of [melodies/](../../melodies) without `.rtttl`
  (`birthday`, `newyear`); none or unknown: the alarm beep.
- Up to 64 events. The build checks dates, times and characters and stops
  with the line number on a mistake.
- Changing the file needs a build and flash (`make radio-install`).

`make config` → *Event reminders*: the module, the file name, and **Remind
days before** (default 1, 0 = off).

## At the time of an event

- The watch switches to the EVENT entry: line 1 the date `DD.MM`, line 2
  the blinking text; the melody (or the beep every second) plays with the
  backlight for up to 30 s. In silent mode only the backlight blinks.
- **#** done: no more reminders today.
- **DOWN** or **UP**: remind again in 1 hour (every hour until midnight).
- No button for 30 s: the same as DOWN.
- Afterwards the module shown before comes back; **✱** snoozes too and
  goes to the clock.
- While the menu or an edit mode is open the reminder waits until it is
  closed.
- **Days before** (setting): at the event's time a short beep, the date
  blinks; any button or 30 s ends it, no snooze.

## Heart on the clock screens

- On from midnight while an event of today is not done.
- Blinking on the days before an event (Remind days before), slowly: 1 s
  on, 1 s off (since 2026-10-27, user; the LCD's own blinking was faster).

## The EVENT entry

- Opens at the nearest event (events of today first, also those already
  passed), **DOWN** next, **UP** previous, around in a circle.
- Heart for an event of today: on = still to come, blinking = its time has
  passed but it is not done (snoozed or missed), off = done. No heart for
  events of other days.
- **#** on an open event of today: done.
- **Long #**: `CLEAR` blinks, **#** confirms (clear_event: all events of
  today are open again), DOWN/UP or 10 s cancel.

## Melodies

RTTTL text files in `melodies/` (standard octaves, a4 = 440 Hz):

- `birthday`: Happy Birthday,
- `newyear`: Jingle Bells (chorus).

A new file is a new melody name. The build moves each melody up by whole
octaves into the loud range of the piezo (up to G#7) and adds a 25 ms pause
after each note so repeated notes stay apart.

## How it works

- `tools/make_events.py` (CMake target `events`, every build) turns the
  file and the melodies into `events_table.h` (not in git), sorted by date,
  with a checksum of the table (`EVENT_TABLE_ID`).
- `modules/event.c` checks the events every minute
  (`SYS_MSG_RTC_MINUTE`, the same as the alarms). Snoozes are kept in RAM
  (lost after a reset, the heart still shows the open event).
- "Done" marks of today are kept in **info flash segment B** (0x1900,
  magic `EV`, table checksum, day, bits), written on each #; they count
  only for that day and that events table, so changed events never get
  old marks. Segment C: alarms, D: level calibration.
- `menu_switch_to()` / `menu_current()` in `menu.c` show the EVENT entry
  for the reminder and bring the module from before back; `buzzer_off()`
  stops a melody early.
- The clock module draws the heart like the bell (`clock_icons()`,
  `event_heart()`).
- The debug option "Show runloop indicator" uses the heart as well; do
  not switch both on.
- Flash: about 3.4 KB with three melodies and 10 events.
- With SYNC the list can also be replaced over radio without flashing
  (`ChronosTool.py sync events.txt`, up to 36 events), see
  [radio-time-sync.md](radio-time-sync.md#event-list-over-radio-since-2026-10-18).
  It costs one 512 byte flash segment and ~0.7 KB of code.
