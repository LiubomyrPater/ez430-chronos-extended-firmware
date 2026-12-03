[![Build with MSP430 GCC](https://github.com/ra1fh/openchronos-ng-elf/actions/workflows/build.yml/badge.svg)](https://github.com/ra1fh/openchronos-ng-elf/actions/workflows/build.yml)

GENERAL INFORMATION 
===================

Forked from: [github.com/BenjaminSoelberg/openchronos-ng-elf](https://github.com/BenjaminSoelberg/openchronos-ng-elf)

Changes:
* Added githash module to show githash of current build
* Added backlight module
* Added altitude module (black and white PCB pressure sensors supported): relative altimeter and air pressure, see [docs/features/altimeter.md](docs/features/altimeter.md)
* Switched to Python 3
* Compilable with newer MSP430 GCC (9.3.1)
* Removed Makefile in favor of CMake

Further changes of this fork (radio flashing with Python 3 and distribution
toolchains, time set when flashing, backlight in menus, relative altimeter,
daylight saving time for Ukraine, one firmware for the white and the
black PCB)
are documented in [docs/features/](docs/features/README.md) (user manual:
[English](docs/manual/chronos-manual.en.pdf),
[Ukrainian](docs/manual/chronos-manual.uk.pdf)); ideas for
future work are in [docs/ideas/](docs/ideas/).

INTRODUCTION
============

Modular opensource firmware for the TI eZ430 Chronos.

openchronos-ng is a major rework of openchronos. Compared to openchronos it has the following features:

* system message bus for system<->module communication.
* hardware RTC timekeeping (no more clock inaccuracy).
* rework of timer and ports drivers.
* implementation of a module system (drop in applications).
* rework of the display routines.
* rework of the menu system.

The firmware code is also conceptually simpler and smaller which leaves room for more modules (applications).

INSTALLATION
============

Prerequisites
-------------

* [TI MSP430 GCC](https://www.ti.com/tool/MSP430-GCC-OPENSOURCE)
* git
* mspdebug
* python 3
* python-urwid
* python-pyserial (for wireless flashing)
* srecord (optional, a python fallback is used if srec_cat is not found)

Compilation
-----------

* ```MSP430_TI=/opt/msp430-ti/ cmake .``` (or ```MSP430_TI=/usr cmake .``` for a distribution packaged msp430-elf-gcc)
* ```make config```
* ```make```

Flashing the watch using USB FET
--------------------------------

1) Connect the internal watch module to the USB FET module

2) Reset the watch: menu → RESET → # (NUM), or reinsert the battery

3) Program it using mspdebug
```
make usb-install
```
4) Disconnect the watch module and the watch should display BOOT<br>

5) Press any button except DOWN and you should be up and running the new firmware

*Please note that this method is slow but very useful if flashing over wireless fails.*

Flashing the firmware using wireless (RFBSL)
------------------------------------

1) Connect the USB CC11x1 module

2) Reset the watch: menu → RESET → # (NUM), or reinsert the battery

3) Program it using ChronosTool.py (repeat this step if it fails; access to
the dongle needs the `uucp`/`dialout` group, not sudo)<br>
```
make radio-install
```

4) Press Enter

5) Enter RFBSL by pressing the DOWN button on the watch

6) Press any button except DOWN and you should be up and running the new firmware.

The watch is set to the
computer's local date and time on the first boot after flashing, see
[docs/features/time-on-flash.md](docs/features/time-on-flash.md).

Side effect (not a separate feature): holding DOWN while pressing # on the
RESET menu entry reboots straight into RFBSL, because the boot code sees
DOWN still held.

Boot Menu
---------

In openchronos-ng, the watch no longer boots directly into the clock
firmware.

To enter the BOOT menu you can either:
* Use the Reset menu
* Reinsert the battery

If the display shows BOOT you have successfully reset the watch and
are now in the boot menu. Press the DOWN button to enter the wireless
flash updater (RFBSL). Any other button will run the watch firmware.

After an unexpected reset (e.g. a brownout) the watch does not wait on
BOOT but shows the clock right away with the time kept, see
[docs/features/boot-after-reset.md](docs/features/boot-after-reset.md).

Useful links
-------------

* [CC430F6138 Technical Documents](https://www.ti.com/product/CC430F6137)
* [eZ430 Chronos wiki (Wayback Machine)](https://web.archive.org/web/20201112020336/https://processors.wiki.ti.com/index.php/EZ430-Chronos)
* [MSP430™ Programming With the Bootloader (Wayback Machine)](https://web.archive.org/web/20160527090555/http://www.ti.com/lit/ug/slau319l/slau319l.pdf)
* [MSP430™ Programming With the JTAG Interface (Wayback Machine)](https://web.archive.org/web/20161130144328/http://www.ti.com/lit/ug/slau320x/slau320x.pdf)
