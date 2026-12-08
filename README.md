openchronos-ng-elf for the TI eZ430-Chronos
===========================================

Open source firmware for the **TI eZ430-Chronos** sports watch (CC430F6137,
868/915 MHz), built from modules you choose before building. This fork
continues [ra1fh/openchronos-ng-elf](https://github.com/ra1fh/openchronos-ng-elf)
with new modules, radio functions that work with the kit's own USB dongle,
support for both hardware versions of the watch and a user manual.

**User manual (PDF):** [English](docs/manual/chronos-manual.en.pdf) — every module and mode, the
buttons, a map of the display and pictures of the screens.

Lineage: openchronos → openchronos-ng →
[BenjaminSoelberg/openchronos-ng-elf](https://github.com/BenjaminSoelberg/openchronos-ng-elf)
(MSP430 GCC / ELF) → [ra1fh/openchronos-ng-elf](https://github.com/ra1fh/openchronos-ng-elf)
(Python 3, CMake, altimeter) → this fork.


What this fork adds
-------------------

**Hardware**

* One firmware for the **white PCB** (Bosch BMP085, BMA250) and the
  **black PCB** (VTI SCP1000, CMA3000): the sensors are found at start.
  Developed on a white PCB watch; the black PCB support is written from
  the datasheets and TI's firmware and has not been tested on a watch yet.

**Time**

* Time set from the computer on every radio flashing.
* The clock keeps running through unexpected resets (brownout, watchdog):
  the BOOT screen only waits after a battery change, flashing or RESET.
* Clock correction in ppm for the crystal of each watch.
* Daylight saving time with selectable rule zones and switch hours.
* Date and time set in their own menu entry, 12/24 h, a third clock
  screen with the days until the new year.

**Modules**

* **ALARM** — one alarm on chosen days of the week, kept in flash across
  resets, battery changes and flashing.
* **EVENT** — reminders of birthdays and other events from a text file,
  a melody per event (RTTTL), snooze, a heart on the clock.
* **LEVEL** — spirit level in mm/m on both axes with calibration.
* **BATT** — charge, days left and voltage under load; warning on the clock.
* **ALTI** — relative altimeter and air pressure, running in the
  background with arrows on the clock; **METEO** — pressure and temperature.
* **Silent mode** (long ✱ on the clock): alarms blink the backlight instead.

**Radio (RADIO menu)** — with the kit's USB dongle and its stock firmware,
over the radio flashing protocol (~1 KB, default) or TI's SimpliciTI (not
included because of its licence, add it yourself: [docs/simpliciti.md](docs/simpliciti.md)):

* **SYNC** — time and the event list from the computer in under a second.
* **INFO** — the last three messages from the computer or from devices
  with their own 868 MHz radio, with an optional check every 5 minutes.
* **RANGE** — range test with RSSI and the share of answered packets.
* **CTRL** — a remote for devices with three transmit power levels and
  quick access from the clock screen.
* **CLICK** — the watch as a key remote for the computer (SimpliciTI).
* **JAM** — detector of radio jammers on the LTE 800, GSM 900, 868 and
  433 MHz bands, no dongle needed.

**Interface**

* ✱ returns to the clock from any module; the menu opens at the module
  used last; the selected menu entry blinks its icon.
* ▲▼ show when UP/DOWN do something; DOWN is "next" in every list.
* Backlight stays on while you are away from the clock screen.

**Building and tools**

* Builds with TI's MSP430 GCC or a distribution's `msp430-elf-gcc`.
* `contrib/ChronosTool.py` in Python 3: radio flashing, SYNC, INFO,
  RANGE, CLICK.
* The git commit of the firmware on the watch (GIT), updated on every build.
* Diagnostic debug modules (reset log, CPU awake time, LCD symbols,
  radio protocol tests) in their own DEBUG menu, off by default.
* 3D printed cases for the kit's USB programmer (MSP-eZ430U) and its RF
  access point (the USB dongle), modelled as code: [3d/](3d/README.md).

Feature notes for developers are in [docs/features/](docs/features/README.md).


Building
--------

Prerequisites:

* [TI MSP430 GCC](https://www.ti.com/tool/MSP430-GCC-OPENSOURCE) or a
  distribution package (`msp430-elf-gcc`, `msp430-elf-mcu`)
* git, cmake, make
* python 3 with `urwid` (`make config`) and `pyserial` (radio flashing)
* mspdebug (only for flashing with the USB FET)
* srecord (optional, a Python fallback is used if `srec_cat` is missing)

```
MSP430_TI=/opt/msp430-ti cmake .      # TI's toolchain
MSP430_TI=/usr cmake .                # a distribution's toolchain
make config                           # choose modules and settings
make
```

`make config` writes `config.h`. The flash holds 32 KB: the link prints
the ROM use and stops if too many modules are on. Events for EVENT go into
`events.txt` (format: [events.example.txt](events.example.txt)).


Flashing
--------

**Over radio** with the kit's USB dongle (access to `/dev/ttyACM0` needs
the `uucp` or `dialout` group, not sudo):

1. `make radio-install`, press Enter.
2. On the watch: menu → RESET → #, then DOWN on the BOOT screen
   (or reinsert the battery and press DOWN on BOOT).
3. Wait for `Done!` (~30 s), then press any button except DOWN.

The watch gets the computer's date and time. If the transfer breaks off,
the display stays dark: run `make radio-install` again without touching
the watch.

**With the USB FET** (slower, works when radio flashing does not):
connect the watch module, reset it, `make usb-install`, disconnect, then
any button except DOWN on the BOOT screen.

**The BOOT screen** appears after RESET, a battery change or flashing:
DOWN enters the radio flash updater (RFBSL), any other button starts the
firmware.


On the computer
---------------

```
python3 contrib/ChronosTool.py sync [events.txt]   # time and events (RADIO › SYNC)
python3 contrib/ChronosTool.py info                # messages from info.txt (RADIO › INFO)
python3 contrib/ChronosTool.py range               # range test (RADIO › RANGE)
python3 contrib/ChronosTool.py click               # key remote (RADIO › CLICK, SimpliciTI)
python3 tools/manual.py                            # rebuild the user manual PDFs
```


Licences and credits
--------------------

* The firmware, the tools, the 3D models and the user manual: **GPL
  version 3 or later** ([LICENSE](LICENSE)). New files carry a GPL header
  or an `SPDX-License-Identifier: GPL-3.0-or-later` line.
* Drivers and code from Texas Instruments keep their BSD-style notice
  ([LICENSE-TI](LICENSE-TI)), which allows redistribution with the
  notice kept.
* **SimpliciTI**, TI's radio network stack, is under TI's own licence,
  not compatible with the GPL, and is therefore **not included**; it is
  only needed for the optional SimpliciTI radio protocol, see
  [docs/simpliciti.md](docs/simpliciti.md). The default firmware contains
  no SimpliciTI code.
* The melodies (`melodies/`) are public domain tunes.
* The copyright notices of the original authors of openchronos,
  openchronos-ng and openchronos-ng-elf are kept in the source files.


Useful links
------------

* [CC430F6137 technical documents](https://www.ti.com/product/CC430F6137)
* [eZ430-Chronos user's guide (SLAU292)](https://www.ti.com/lit/slau292)
* [eZ430-Chronos wiki (Wayback Machine)](https://web.archive.org/web/20201112020336/https://processors.wiki.ti.com/index.php/EZ430-Chronos)
* [MSP430 programming with the bootloader (Wayback Machine)](https://web.archive.org/web/20160527090555/http://www.ti.com/lit/ug/slau319l/slau319l.pdf)
* [MSP430 programming with the JTAG interface (Wayback Machine)](https://web.archive.org/web/20161130144328/http://www.ti.com/lit/ug/slau320x/slau320x.pdf)
