# Building and flashing over radio

How to build the firmware and flash it wirelessly with the Chronos USB
dongle (868 MHz access point). Fixed and verified on the watch on
2026-10-01 (commit 992f070).

## Prerequisites

- MSP430 GCC: TI's package (e.g. in `/opt/msp430-ti`) or a distribution
  package such as Arch's `msp430-elf-gcc` (in `/usr`)
- python 3 with `python-urwid` (for `make config`) and `python-pyserial`
  (for radio flashing)
- `mspdebug` (only for flashing with the USB FET)
- `srecord` is optional: if `srec_cat` is missing, `tools/ihex2titxt.py`
  converts the firmware to TI-TXT
- Access to the dongle (`/dev/ttyACM0`): be in the `uucp` group (Arch) or
  `dialout` (Debian/Ubuntu); `sudo` is not needed

## Building

```bash
MSP430_TI=/usr cmake .     # distribution package; /opt/msp430-ti for TI's
make config                # choose modules and options
make
```

Never run `make` with `sudo` (it leaves root owned files in the build
directories).

Every link prints the memory use, e.g.

```
Memory region         Used Size  Region Size  %age Used
             RAM:         790 B       4094 B     19.30%
             ROM:       25806 B      32640 B     79.06%
```

ROM is the flash for the firmware. If too many modules are switched on in
`make config`, the link stops with "region `ROM' overflowed by N bytes":
switch modules off until it fits (all debug modules together need about
7 KB). `make config` keeps the previous settings in `config.h.bak`.

`MSP430_TI` sets where the toolchain is. The toolchain file only adds
`${MSP430_TI}/include` to the include path if it contains `msp430.h` (TI's
package layout). With a distribution package at `/usr` this directory holds
the host's libc headers: they used to be picked up and made `int32_t` 16 bit,
which broke the timers (every button press counted as a long press, STAR
opened the time edit instead of the menu).

If the build seems broken after changing `MSP430_TI`, delete
`CMakeCache.txt` and run `cmake` again: cached tool paths (e.g.
`/usr/local/bin/msp430-elf-objcopy`) are not updated otherwise.

## Flashing over radio

```bash
make radio-install
```

1. The script asks to press **Enter**.
2. Put the watch into the **BOOT** screen: menu → **RESET** → **#**, or take
   the battery out and in again.
3. On the BOOT screen press **DOWN**: the watch enters the radio flash
   updater (RFBSL).
4. Wait for `Done!` (about 30 s), then press any button except DOWN on the
   BOOT screen to start the new firmware.

Side effect, not a separate feature: holding **DOWN** while pressing **#**
on the RESET entry goes straight into the updater. # reboots, and the boot
code sees DOWN still held as if it was pressed on the BOOT screen. Nothing
was implemented for this; it just follows from the two steps above.

The watch also gets the
computer's time, see [time-on-flash.md](time-on-flash.md).

If it fails, run it again. A transfer that broke off leaves the display
**dark**: the main flash is already erased and the updater keeps waiting
for the firmware, even for hours (seen 2026-10-09). Just run
`make radio-install` again without touching the watch; the battery or the
USB FET are not needed. To see the communication with the dongle:

```bash
python3 contrib/ChronosTool.py -v rfbsl openchronos.txt
```

`-d DEVICE` selects another serial device (default: first of
`/dev/ttyACM0`, `/dev/ttyUSB0`). If the dongle does not answer, the script
now says so instead of crashing.

## Flashing with the USB FET

```bash
make usb-install
```

Slower, but works when radio flashing does not (e.g. broken firmware).
Used by the user on 2026-09-30, before radio flashing worked. `prog`
erases only the main flash (mspdebug: not information or boot memory), so
the radio updater (RFBSL in the BSL area 0x1000), the alarms (info C) and
the level calibration (info D) stay. Do not run `erase all` (mass erase).
Connect the watch module to the FET, reset it, flash, disconnect: BOOT is
shown, press any button except DOWN.

## What was fixed (2026-10-01)

- `contrib/ChronosTool.py` was Python 2 only (and would have sent text
  instead of bytes under Python 3); ported to Python 3.
- The `radio-install` target only existed if `srec_cat` was installed; it is
  now always available thanks to the Python fallback `tools/ihex2titxt.py`
  (output verified byte by byte against the HEX file).
- Toolchain include path fix described above.

## Notes for developers

- The RF updater (RAM code sent by `ChronosTool.py` before the firmware)
  acknowledges, but does **not write**, data sent after the reset vector
  chunk at `0xFFFE`. Anything patched into the image at flash time has to be
  sent before the interrupt vectors.
- The 868 MHz radio of the watch cannot be reached by a laptop's Wi-Fi or
  Bluetooth (2.4/5 GHz); the USB dongle (or another 868 MHz transceiver) is
  required.
