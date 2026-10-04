# Days until the new year

Third clock screen, `modules/clock.c`. Added and checked on the watch on
2026-10-04.

## Usage

**#** on the clock screen switches between three screens:

| Screen | Line 1 | Line 2 |
|---|---|---|
| 1 | time | date |
| 2 | year | day of week |
| 3 | next year, e.g. `2027` | days until it, e.g. ` 89d` |

- `1d` on 31 December, `365d` (`366d` before a leap year) on 1 January.
- Updated at midnight together with the date.
- The battery warning symbol is shown on this screen too.

## How it works

- The clock now creates four virtual screens: 0 time/date, 1 year/day of
  week, 2 new year countdown (`SCREEN_NEWYEAR`), 3 temporary screen for
  the 12/24h setting (`SCREEN_SETUP`, before it was screen 2).
- On `SYS_MSG_RTC_DAY`: days = sum of `rtca_get_max_days()` from the
  current month to December, minus the days of this month already past.
- No option: built into the clock module.
