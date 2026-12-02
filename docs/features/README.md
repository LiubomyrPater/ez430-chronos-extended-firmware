# Features of this fork

Documentation of implemented features. Each feature was checked on the watch before it was described here.

| Feature | Description |
|---|---|
| [Building and flashing over radio](build-and-radio-flashing.md) | build with distribution toolchains, Python 3 flashing tool, BOOT/RESET usage |
| [Time on flashing](time-on-flash.md) | `make radio-install` sets the computer's date and time |
| [Backlight](backlight.md) | stays on until back on the clock screen; BL/STAR button fix |
| [Altimeter](altimeter.md) | relative altimeter and air pressure (hPa / mmHg) |
| [Weather: pressure and temperature](weather.md) | METEO: temperature and pressure (hPa/mmHg) only while open, ~1 KB smaller than ALTI; pressure driver built only when a module uses it |
| [Daylight saving time](daylight-saving-time.md) | configurable switch hours, e.g. Ukraine 03:00 / 04:00 |
| [Battery](battery.md) | percent and days from the voltage under load, two-level warning on the clock screen |
| [Firmware version](firmware-version.md) | GIT shows the commit of the firmware, updated on every build |
| [STAR returns to the clock](star-to-clock.md) | ✱ in a module goes back to the clock, the menu opens at the last module |
| [Arrows for UP/DOWN](ui-arrows.md) | ▲▼ on while UP/DOWN change or scroll something (edit modes, stopwatch, battery) |
| [Setting the time and date](time-setting.md) | own menu entry SEt:dt at the end of the menu, not long ✱ on the clock, saving without changes keeps the seconds |
| [Debug modules](debug-modules.md) | test screens of the experiments (AXYZ, RLOG, AWAKE, …) under Debug in `make config`, off by default |
| [Accelerometer](accelerometer.md) | one driver for both PCBs: BMA250 (white), CMA3000 (black, not checked) |
| [Spirit level](level.md) | LEVEL: tilt in mm/m on both axes, beep when level along 12–6, calibration by turning 180° |
| [Days until the new year](new-year-countdown.md) | third clock screen (#): next year and days until it |
| [Clock back after a reset](boot-after-reset.md) | BOOT waits only after a battery change, flashing, RESET or a crash loop; otherwise the clock comes right back with the time kept |
| [Event reminders](event-reminders.md) | EVENT: birthdays and other events from a private text file, melody per event, snooze 1 h, heart on the clock |
| [Silent mode](silent-mode.md) | long ✱ on the clock: sound off, blinking bell, alarms blink the backlight |
| [Alarm](alarm.md) | one alarm on chosen week days; bell only on the clock screens; kept after a reset and radio flashing |
| [Time sync over radio](radio-time-sync.md) | SYNC sets the time from the computer through the kit dongle (SimpliciTI); works, off by default (does not fit with EVENT) |
| [Radio menu and range test](radio-range-test.md) | RADIO: list of radio functions with the kit dongle; RANGE pings it every second, RSSI, % answered, signal arcs, beep when lost |
| [Blinking icon in the menu](menu-icons.md) | the selected menu entry blinks its icon: stopwatch, bell, battery, heart, m, radio arcs |
