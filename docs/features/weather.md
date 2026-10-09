# Weather: air pressure and temperature (METEO)

Since 2026-10-09 (`modules/weather.c`, menu entry METEO, called PRESS until
2026-10-09; off by default in `make config`, WEATHER),
checked on the watch: same pressure as ALTI, temperature plausible and
follows the body. A smaller alternative to the altimeter (ALTI,
[altimeter.md](altimeter.md)), which stays as it is; both can be on
together.

Goal: free flash for the radio functions (SimpliciTI needs ~7.8 KB, see
[radio-time-sync.md](radio-time-sync.md)).

## METEO

- Line 1: temperature in °C with one decimal, from the pressure sensor
  (BMP085 measures it before every pressure value, needed for the
  pressure compensation). On the wrist it shows the inside of the watch,
  warmed by the body, not the air; off the wrist after a while the room.
- Line 2: pressure in whole hPa, UP/DOWN switch to mmHg (as in ALTI,
  arrows on). A new value every 2 s (temperature, then pressure, as in
  ALTI); `----` until the first one, `ERR` without a sensor.
- Driver fix on the way: the BMP085 temperature was never stored
  (`bmp_ps_get_temp()` always 0) and negative values had the wrong sign
  in the Kelvin conversion; the pressure itself was not affected.
- The sensor runs only while the screen is open: no zero point, no
  altitude, nothing in the background, no arrows on the clock.

## Pressure sensor driver only when needed

The BMP085 driver is set up at boot and polled only when a module uses
it (ALTI or WEATHER: `USE_PRESSURE_SENSOR` in
`drivers/ps.h`). Without them the driver is left out; its I2C lines are
driven high as the driver leaves them (the sensor itself stays in its
standby after power-on).

## Flash (user's config otherwise, 2026-10-09)

| Variant | Flash used | Free | vs. now |
|---|---|---|---|
| ALTI (now) | 25 734 B (78.8 %) | 6.9 KB | — |
| ALTI + METEO | ~26.3 KB | ~6.3 KB | ~+0.6 KB (+434 B before the temperature) |
| METEO only (with temperature) | 24 652 B (75.5 %) | 7.8 KB | −1 082 B |
| neither, no sensor driver | 22 106 B (67.7 %) | 10.3 KB | −3 628 B |

The driver itself is about 0.7 KB (ALTI off but driver kept: 22 810 B).
SYNC (SimpliciTI) next to EVENT was 902 B short, so METEO only would make
it fit with ~0.2 KB left.
