# Accelerometer (BMA250) driver

The white PCB has a Bosch **BMA250** accelerometer; the driver of the fork
(`drivers/vti_as.c`, module "Accelerometer") only supports the VTI CMA3000
of the black PCB. New driver `drivers/bmp_as.c`, checked on the watch on
2026-10-04 with a test screen (AXYZ, now a [debug module](debug-modules.md)): the sensor answers,
gravity shows up on the expected axes.

## Driver

| Function | |
|---|---|
| `bmp_as_start(range, bandwidth)` | power up, SPI, check the chip ID (0x03), set range and filter; 0 if the sensor does not answer |
| `bmp_as_read(&x, &y, &z)` | latest values, 10 bit counts of the range (±2 g: 3.91 mg per count) |
| `bmp_as_stop()` | power off, all pins low |

- Wiring as on the black PCB: SPI on UCA0 (P1.5 data from the sensor,
  P1.6 data to it, P1.7 clock), CSB = PJ.1, VDD = PJ.0, INT1 = P2.5 (not
  used yet). SPI mode 0, 400 kHz.
- The sensor is only powered while it is used (normal mode about
  0.14 mA); otherwise it stays off as before (`as_disconnect()` at start).
- Ranges ±2/4/8/16 g, filter bandwidth 7.81–250 Hz (data rate twice the
  bandwidth). No FIFO, every sample is read over SPI.
- Size: driver ~480 bytes of flash.
- Used by the spirit level, see [level.md](level.md); more ideas in
  [../ideas/accelerometer.md](../ideas/accelerometer.md).
