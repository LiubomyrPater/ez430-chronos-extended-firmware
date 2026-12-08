# Accelerometer driver (both PCBs)

`drivers/acc.c`: one driver for the accelerometers of both PCB versions,
the chip is found at every start.

| PCB | Chip | Checked |
|---|---|---|
| white (this project) | Bosch **BMA250** | on the watch since 2026-10-04 (AXYZ, LEVEL); with `acc.c` on 2026-12-08: LEVEL fine after a new calibration (the zero had moved a little towards +; the BMA250 read path of `acc.c` is the same as `bmp_as.c`, so most likely sensor drift since the last calibration) |
| black (first kit) | VTI **CMA3000-D01** | **not checked**: written on 2026-12-02 from the datasheet, TI's firmware and the Linux driver, no black PCB watch at hand |

History: the BMA250 driver (`drivers/bmp_as.c`) was written for the white
PCB on 2026-10-04; the fork's CMA3000 driver (`drivers/vti_as.c`) and its
experimental ACC module (CMA3000 only, could not be used together with
LEVEL) were removed on 2026-12-02 when the BMA250 driver became the
common one with a small CMA3000 part.

## Driver

| Function | |
|---|---|
| `acc_start(bandwidth)` | power up, SPI, find the chip and set ±2 g; returns `ACC_BMA250`, `ACC_CMA3000` or `ACC_NONE` (sensor off again) |
| `acc_read(&x, &y, &z)` | latest values in 1/256 g (3.91 mg), axes as on the white PCB; 0 on an SPI error |
| `acc_stop()` | power off, all pins low (also at boot) |

- Both chips are wired the same: SPI on UCA0 (P1.5 data from the sensor,
  P1.6 data to it, P1.7 clock), CSB = PJ.1, VDD = PJ.0, INT = P2.5 (not
  used). SPI mode 0, 400 kHz. Only the address byte differs (BMA250:
  bit 7 = read; CMA3000: address << 2, bit 1 = write).
- **Which chip**: the BMA250 chip ID (0x03 at register 0x00) is read first;
  a CMA3000 takes that byte as a read of an unused register. No BMA250:
  CMA3000 reset (RSTR 0x02, 0x0A, 0x04), its EEPROM parity bit must be
  clear and CTRL must read back as written (±2 g, 100 Hz); otherwise no
  sensor.
- **BMA250**: 10 bit values, filter bandwidth 7.81–63 Hz (`ACC_BW_*`,
  data rate twice the bandwidth), normal mode about 0.14 mA.
- **CMA3000**: 8 bit values, 18 mg per count, always 100 Hz (bandwidth
  ~25 Hz, `ACC_BW_*` ignored). Converted × 4.5625 to the BMA250 counts:
  values come in steps of ~4.6. Axes as TI's firmware maps them (CMA3000
  X = BMA250 Y, Y = X, Z the same, signs unchanged); whether TI got the
  signs right is not known.
- The sensor is only powered while it is used.
- Size: driver ~800 bytes of flash (the CMA3000 part ~280).

## On a black PCB watch (to check)

1. Debug module AXYZ: line 1 starts with `c` (CMA3000; `b` = BMA250).
2. Watch flat on its back: Z ≈ 1000 mg (the same sign as on a white PCB
   watch), X and Y ≈ 0.
3. LEVEL ([level.md](level.md)): line 1 grows (+) when 12 o'clock is
   raised, line 2 when 3 o'clock is raised, as on the white PCB. If an
   axis or a sign is wrong, correct the mapping in `acc_read()`.

Used by the spirit level ([level.md](level.md)) and the debug module AXYZ ([debug-modules.md](debug-modules.md)).

## Removed: event modes of the sensor (can be brought back)

The old CMA3000 driver had three modes of the sensor; only MEAS is in
`acc.c`. FALL and ACTI were removed on purpose (2026-12-02, with the ACC
module that only switched them on and showed the event code; no feature
used them). They are worth bringing back when a feature needs them, e.g.
"woken by a movement" or "dropped": the sensor watches by itself and wakes
the CPU through INT (P2.5), nothing is read meanwhile, so it costs
almost no battery.

| Mode | What the sensor does |
|---|---|
| MEAS | measures X/Y/Z continuously (CMA3000 40/100/400 Hz), the CPU reads them — **kept** |
| FALL | free fall: all axes near 0 g longer than a set time (threshold FFTHR, time FFTMR, 100 or 400 Hz) → INT |
| ACTI | motion detection at 10 Hz, very low current: a change above a threshold (MDTHR) for a set time (MDTMR) → INT; with MDET_EXIT it switches to 400 Hz measuring by itself |

To bring them back:

- The old code is in git: `git show ac5149f:drivers/vti_as.c` (`change_mode()`,
  `write_MDTHR()`, `write_FFTHR()`, `write_MDTMR()`, `write_FFTMR()`,
  CTRL values) and `git show ac5149f:modules/accelerometer.c` (use of the
  interrupt); the interrupt went through `ports.c` (`as_last_interrupt`)
  and the bus message `SYS_MSG_AS_INT` (bit A, now free in `messagebus.h`).
- Add them to `acc.c` for **both** chips: the BMA250 has the same events
  in hardware (slope = motion, low-g = free fall, also tap and
  orientation) on INT1, the same pin.
