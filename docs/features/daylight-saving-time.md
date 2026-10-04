# Daylight saving time (DST)

Automatic switching between standard and daylight saving time,
`drivers/rtc_dst.c`. The switch hours were made configurable and checked on
the watch on 2026-10-02.

## Configuration (`make config` → RTC)

| Option | Meaning | Ukraine |
|---|---|---|
| DST (`CONFIG_RTC_DST`) | enable automatic switching | on |
| DST zone (`CONFIG_RTC_DST_ZONE`) | rules for the switch dates: 1 US, 2 Mexico, 3 Brazil, 4 EU, 5 Australia, 6 New Zealand | **4** (last Sunday of March / October) |
| local hour of the switch in spring (`CONFIG_RTC_DST_HOUR_SPRING`) | hour in standard time at which the clock jumps forward | **3** (03:00 → 04:00) |
| local hour of the switch in autumn (`CONFIG_RTC_DST_HOUR_FALL`) | hour in daylight saving time at which the clock goes back | **4** (04:00 → 03:00) |

Both hours default to 2 (the original behaviour, correct for the US). Other
examples: UK 1 / 2, Central Europe 2 / 3. In the EU the switch happens at
01:00 UTC, so the local hours depend on the time zone.

## Behaviour

- On the switch day at the configured hour the clock moves one hour forward
  (spring) or back (autumn). In autumn the hour after the switch (03:00–03:59
  in Ukraine) occurs twice.
- The switch dates are computed for the current year at boot, when the date
  is set and at the turn of the year.
- Whether daylight saving time is active is derived from the date and time:
  after setting the clock by hand, after a reset, or after flashing with the
  computer's time ([time-on-flash.md](time-on-flash.md)). Setting the clock
  by hand during the repeated hour on the autumn switch day counts as
  daylight saving time (first occurrence).

## Testing without waiting for the switch

Set the clock (menu entry SEt:dt, see [time-setting.md](time-setting.md)) to:

- 25.10.2026 03:59 → about a minute later it shows 03:00 (autumn)
- 28.03.2027 02:59 → about a minute later it shows 04:00 (spring)

Then restore the correct time, e.g. with `make radio-install`.

The logic was also checked on the PC by running the real `rtc_dst.c` with
stub headers through both switch days (2026 / 2027) and against the default
US configuration.

## History (2026-10-02)

The driver used to switch at 02:00 local time in every zone. With the EU
rules that is one hour too early for Ukraine (EET), and the user's
configuration had zone 1 (US rules: switch a week later in autumn, about
two weeks earlier in spring).
