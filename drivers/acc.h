/**
    drivers/acc.h: acceleration sensor of both PCBs: Bosch BMA250 (white)
    and VTI CMA3000-D01 (black)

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

#ifndef ACC_H_
#define ACC_H_

#include <stdint.h>

/* The sensor is only powered between acc_start() and acc_stop() (BMA250
   about 0.14 mA, the CMA3000 less). Both are wired the
   same: SPI on UCA0 (P1.5 data from the sensor, P1.6 to it, P1.7 clock),
   CSB = PJ.1, VDD = PJ.0, INT = P2.5 (not used). The chip is found at
   every start: BMA250 by its chip ID, else a CMA3000.

   Both give the same values: +-2 g range, counts of 1/256 g (3.91 mg),
   axes as on the white PCB. The CMA3000 has 8 bit values, 18 mg per count:
   its values come in steps of ~4.6 counts. Its axes follow TI's firmware
   (CMA3000 X = BMA250 Y and Y = X), not checked on a black PCB watch. */

/* the chip found by acc_start() */
#define ACC_NONE        0
#define ACC_BMA250      1       /* white PCB */
#define ACC_CMA3000     2       /* black PCB */

/* filter bandwidth of the BMA250, its data rate is twice the bandwidth;
   the CMA3000 always runs at 100 Hz (bandwidth ~25 Hz) */
#define ACC_BW_8HZ      0x08    /* 7.81 Hz: least noise */
#define ACC_BW_16HZ     0x09
#define ACC_BW_31HZ     0x0A
#define ACC_BW_63HZ     0x0B

/* power up, find the chip and configure it (+-2 g); returns the chip
   (ACC_BMA250, ACC_CMA3000) or ACC_NONE, then the sensor is off again */
uint8_t acc_start(uint8_t bandwidth);

/* power off, pins low */
void acc_stop(void);

/* latest acceleration in 1/256 g (-512..511); returns 0 on an SPI error */
uint8_t acc_read(int16_t *x, int16_t *y, int16_t *z);

#endif /* ACC_H_ */
