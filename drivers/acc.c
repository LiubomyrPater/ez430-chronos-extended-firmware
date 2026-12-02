/**
    drivers/acc.c: acceleration sensor of both PCBs: Bosch BMA250 (white)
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

#include "openchronos.h"
#include "acc.h"
#include "timer.h"

/* pins, see acc.h */
#define SPI_PINS    (BIT5 | BIT6 | BIT7)    /* P1: SDO, SDI, SCK */
#define SPI_IN_PIN  BIT5                    /* data from the sensor */
#define CSB_PIN     BIT1                    /* PJ */
#define PWR_PIN     BIT0                    /* PJ */
#define INT_PIN     BIT5                    /* P2 */

/* SPI clock 12 MHz / 30 = 400 kHz (BMA250 up to 10 MHz, CMA3000 500 kHz) */
#define SPI_DIVIDER 30
#define SPI_TIMEOUT 1000u

/* BMA250 registers; address byte: bit 7 = read */
#define BMA_CHIP_ID     0x00    /* reads 0x03 */
#define BMA_ACC_X       0x02    /* X LSB, X MSB, Y LSB, Y MSB, Z LSB, Z MSB */
#define BMA_RANGE       0x0F
#define BMA_BW          0x10
#define BMA_ID          0x03
#define BMA_RANGE_2G    0x03
#define BMA_READ        0x80

/* CMA3000 registers; address byte: address << 2, bit 1 = write
   (VTI CMA3000-D0x specification, TI's firmware, Linux cma3000_d0x.c) */
#define CMA_CTRL        0x02
#define CMA_STATUS      0x03    /* bit 0: parity error of its EEPROM */
#define CMA_RSTR        0x04    /* reset: write 0x02, 0x0A, 0x04 */
#define CMA_DOUTX       0x06    /* X, Y, Z: 8 bit, 18 mg per count at 2 g */
#define CMA_WRITE       0x02
#define CMA_CTRL_2G_100HZ 0x82  /* bit 7: +-2 g, MODE (bits 3:1) 1: 100 Hz */
#define CMA_CTRL_CHECK  0x8E    /* range and mode bits, read back */

static uint8_t spi_ok;
static uint8_t chip;

/* send one byte, return the byte received at the same time */
static uint8_t spi_xfer(uint8_t b)
{
    uint16_t timeout = SPI_TIMEOUT;

    UCA0TXBUF = b;
    while (!(UCA0IFG & UCRXIFG)) {
        if (--timeout == 0) {
            spi_ok = 0;
            return 0;
        }
    }
    return UCA0RXBUF;
}

/* one access: address byte, then the data byte(s) */
static void spi_access(uint8_t addr, uint8_t *buf, uint8_t n)
{
    PJOUT &= ~CSB_PIN;
    spi_xfer(addr);
    while (n--) {
        *buf = spi_xfer(*buf);
        buf++;
    }
    PJOUT |= CSB_PIN;
}

static void bma_write(uint8_t reg, uint8_t data)
{
    spi_access(reg, &data, 1);
}

/* read n registers starting at reg (burst read) */
static void bma_read(uint8_t reg, uint8_t *buf, uint8_t n)
{
    uint8_t i;

    for (i = 0; i < n; i++)
        buf[i] = 0;
    spi_access(reg | BMA_READ, buf, n);
}

static void cma_write(uint8_t reg, uint8_t data)
{
    spi_access((reg << 2) | CMA_WRITE, &data, 1);
}

static uint8_t cma_read(uint8_t reg)
{
    uint8_t data = 0;

    spi_access(reg << 2, &data, 1);
    return data;
}

/* the CMA3000 of the black PCB, powered for at least 5 ms: reset and
   start it; 1 if it answers */
static uint8_t cma_start(void)
{
    uint8_t ctrl;

    cma_write(CMA_RSTR, 0x02);
    cma_write(CMA_RSTR, 0x0A);
    cma_write(CMA_RSTR, 0x04);
    timer0_delay(10, LPM3_bits);
    if (cma_read(CMA_STATUS) & BIT0)
        return 0;

    cma_write(CMA_CTRL, CMA_CTRL_2G_100HZ);
    /* nothing there: the input reads the same byte (0 or 0xFF) every time */
    ctrl = cma_read(CMA_CTRL);
    if ((ctrl & CMA_CTRL_CHECK) != CMA_CTRL_2G_100HZ)
        return 0;

    /* first values (100 Hz) */
    timer0_delay(30, LPM3_bits);
    return spi_ok;
}

uint8_t acc_start(uint8_t bandwidth)
{
    uint8_t id;

    /* SPI master, mode 0 (clock idle low, data captured on the rising
       edge), MSB first, SMCLK: the same for both chips */
    UCA0CTL1 |= UCSWRST;
    UCA0CTL0 = UCSYNC | UCMST | UCMSB | UCCKPH;
    UCA0CTL1 = UCSSEL1 | UCSWRST;
    UCA0BR0 = SPI_DIVIDER;
    UCA0BR1 = 0;

    P1REN &= ~SPI_PINS;
    P1DIR = (P1DIR & ~SPI_IN_PIN) | (SPI_PINS & ~SPI_IN_PIN);
    P1SEL |= SPI_PINS;
    UCA0CTL1 &= ~UCSWRST;

    /* interrupt pin as input, no interrupt */
    P2DIR &= ~INT_PIN;
    P2IE &= ~INT_PIN;

    /* deselect, power up; start-up time: BMA250 2 ms, CMA3000 5 ms */
    PJOUT |= CSB_PIN;
    PJDIR |= CSB_PIN | PWR_PIN;
    PJOUT |= PWR_PIN;
    timer0_delay(5, LPM3_bits);

    /* BMA250 chip ID; a CMA3000 takes this byte as a read of an unused
       register */
    spi_ok = 1;
    bma_read(BMA_CHIP_ID, &id, 1);
    if (spi_ok && id == BMA_ID) {
        bma_write(BMA_RANGE, BMA_RANGE_2G);
        bma_write(BMA_BW, bandwidth);
        /* first values after the filter settled (one period at 7.81 Hz) */
        timer0_delay(70, LPM3_bits);
        chip = ACC_BMA250;
    } else {
        /* the CMA3000 wants more than 5 ms after power-up */
        timer0_delay(5, LPM3_bits);
        spi_ok = 1;
        chip = cma_start() ? ACC_CMA3000 : ACC_NONE;
    }
    if (!spi_ok)
        chip = ACC_NONE;
    if (chip == ACC_NONE)
        acc_stop();
    return chip;
}

void acc_stop(void)
{
    UCA0CTL1 |= UCSWRST;
    P1SEL &= ~SPI_PINS;

    /* everything low and as output: no floating pins, no current into the
       unpowered sensor */
    P1OUT &= ~SPI_PINS;
    P1DIR |= SPI_PINS;
    PJOUT &= ~(PWR_PIN | CSB_PIN);
    PJDIR |= PWR_PIN | CSB_PIN;
    P2OUT &= ~INT_PIN;
    P2DIR |= INT_PIN;
    chip = ACC_NONE;
}

/* BMA250, 10 bit value: bits 9:2 in the MSB register, bits 1:0 in bits
   7:6 of the LSB register */
static int16_t bma_value(const uint8_t *r)
{
    return (int16_t)(((uint16_t)r[1] << 8) | (r[0] & 0xC0)) >> 6;
}

/* CMA3000, 8 bit value, 18 mg per count -> 1/256 g: x 4.5625 (256 / 56
   counts per g = 4.571) */
static int16_t cma_value(uint8_t r)
{
    return (int16_t)(int8_t)r * 73 / 16;
}

uint8_t acc_read(int16_t *x, int16_t *y, int16_t *z)
{
    uint8_t r[6];

    spi_ok = 1;
    if (chip == ACC_BMA250) {
        bma_read(BMA_ACC_X, r, 6);
        *x = bma_value(&r[0]);
        *y = bma_value(&r[2]);
        *z = bma_value(&r[4]);
    } else if (chip == ACC_CMA3000) {
        /* axes as on the white PCB (TI's firmware): X = CMA Y, Y = CMA X */
        *y = cma_value(cma_read(CMA_DOUTX));
        *x = cma_value(cma_read(CMA_DOUTX + 1));
        *z = cma_value(cma_read(CMA_DOUTX + 2));
    } else {
        return 0;
    }
    return spi_ok;
}
