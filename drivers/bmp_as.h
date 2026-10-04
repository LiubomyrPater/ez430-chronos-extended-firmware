/**
    drivers/bmp_as.h: Bosch BMA250 acceleration sensor (white PCB)

    Copyright (C) 2026 LiubomyrPater <57452025+LiubomyrPater@users.noreply.github.com>

    This file is part of openchronos-ng.

    openchronos-ng is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    openchronos-ng is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
**/

#ifndef BMP_AS_H_
#define BMP_AS_H_

#include <stdint.h>

/* The sensor is only powered between bmp_as_start() and bmp_as_stop()
   (normal mode draws about 0.14 mA). Same wiring as the CMA3000 of the
   black PCB: SPI on UCA0 (P1.5 SDO of the sensor, P1.6 SDI, P1.7 SCK),
   CSB = PJ.1, VDD = PJ.0, INT1 = P2.5 (not used yet). */

/* range of the measurement */
#define BMP_AS_RANGE_2G     0x03    /* 3.91 mg per count */
#define BMP_AS_RANGE_4G     0x05    /* 7.81 mg */
#define BMP_AS_RANGE_8G     0x08    /* 15.6 mg */
#define BMP_AS_RANGE_16G    0x0C    /* 31.3 mg */

/* filter bandwidth, the data rate is twice the bandwidth */
#define BMP_AS_BW_8HZ       0x08    /* 7.81 Hz: least noise */
#define BMP_AS_BW_16HZ      0x09
#define BMP_AS_BW_31HZ      0x0A
#define BMP_AS_BW_63HZ      0x0B
#define BMP_AS_BW_125HZ     0x0C
#define BMP_AS_BW_250HZ     0x0D

/* power up and configure; returns 1 if the sensor answers (chip ID), else
   0 and the sensor is powered off again */
uint8_t bmp_as_start(uint8_t range, uint8_t bandwidth);

/* power off, pins low */
void bmp_as_stop(void);

/* latest acceleration in counts of the range (10 bit, -512..511);
   returns 0 on an SPI error */
uint8_t bmp_as_read(int16_t *x, int16_t *y, int16_t *z);

#endif /* BMP_AS_H_ */
