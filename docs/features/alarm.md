# Alarm

One daily alarm in the ALARM menu entry. Checked on the watch on
2026-10-06. Three alarms (one with week days) are planned:
[../ideas/three-alarms.md](../ideas/three-alarms.md).

## Usage

- **#** switches the alarm on/off; the bell is on while it is set (also on
  the clock screen).
- **Long ✱** edits the alarm time: **#** hours ↔ minutes, **UP/DOWN**
  change (hold for fast steps), **✱** saves. No button for 10 s: the edit
  is left and the old time is kept.
- The alarm rings for up to 30 s; any button stops it.

## Kept after a reset and flashing

The alarm time and the on/off state are written to info flash segment C
(0x1880, magic `AL`) on every change and read back at start, so they
survive RESET, an empty battery change and radio flashing (the fork lost
both on every reset). Segment D holds the spirit level calibration.
