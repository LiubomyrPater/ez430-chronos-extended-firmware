/**
    drivers/bmp_as.c: Bosch BMA250 acceleration sensor (white PCB)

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
#include "bmp_as.h"
#include "timer.h"

/* pins, see bmp_as.h */
#define SPI_PINS    (BIT5 | BIT6 | BIT7)    /* P1: SDO, SDI, SCK */
#define SPI_IN_PIN  BIT5                    /* data from the sensor */
#define CSB_PIN     BIT1                    /* PJ */
#define PWR_PIN     BIT0                    /* PJ */
#define INT_PIN     BIT5                    /* P2 */

/* SPI clock 12 MHz / 30 = 400 kHz (the sensor allows 10 MHz) */
#define SPI_DIVIDER 30
#define SPI_TIMEOUT 1000u

/* registers */
#define REG_CHIP_ID 0x00    /* reads 0x03 on the BMA250 */
#define REG_ACC_X   0x02    /* X LSB, X MSB, Y LSB, Y MSB, Z LSB, Z MSB */
#define REG_RANGE   0x0F
#define REG_BW      0x10
#define CHIP_ID     0x03
#define SPI_READ    0x80    /* bit 7 of the address byte */

static uint8_t spi_ok;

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

static void write_register(uint8_t addr, uint8_t data)
{
    PJOUT &= ~CSB_PIN;
    spi_xfer(addr);
    spi_xfer(data);
    PJOUT |= CSB_PIN;
}

/* read n registers starting at addr (burst read) */
static void read_registers(uint8_t addr, uint8_t *buf, uint8_t n)
{
    PJOUT &= ~CSB_PIN;
    spi_xfer(addr | SPI_READ);
    while (n--)
        *buf++ = spi_xfer(0);
    PJOUT |= CSB_PIN;
}

uint8_t bmp_as_start(uint8_t range, uint8_t bandwidth)
{
    uint8_t id;

    /* SPI master, mode 0 (clock idle low, data captured on the rising
       edge), MSB first, SMCLK */
    UCA0CTL1 |= UCSWRST;
    UCA0CTL0 = UCSYNC | UCMST | UCMSB | UCCKPH;
    UCA0CTL1 = UCSSEL1 | UCSWRST;
    UCA0BR0 = SPI_DIVIDER;
    UCA0BR1 = 0;

    P1REN &= ~SPI_PINS;
    P1DIR = (P1DIR & ~SPI_IN_PIN) | (SPI_PINS & ~SPI_IN_PIN);
    P1SEL |= SPI_PINS;
    UCA0CTL1 &= ~UCSWRST;

    /* interrupt pin as input, no interrupt yet */
    P2DIR &= ~INT_PIN;
    P2IE &= ~INT_PIN;

    /* deselect, power up; start-up time of the sensor is 2 ms */
    PJOUT |= CSB_PIN;
    PJDIR |= CSB_PIN | PWR_PIN;
    PJOUT |= PWR_PIN;
    timer0_delay(5, LPM3_bits);

    spi_ok = 1;
    read_registers(REG_CHIP_ID, &id, 1);
    if (!spi_ok || id != CHIP_ID) {
        bmp_as_stop();
        return 0;
    }

    write_register(REG_RANGE, range);
    write_register(REG_BW, bandwidth);

    /* first values after the filter settled (one period at 7.81 Hz) */
    timer0_delay(70, LPM3_bits);
    return spi_ok;
}

void bmp_as_stop(void)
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
}

/* 10 bit value: bits 9:2 in the MSB register, bits 1:0 in bits 7:6 of the
   LSB register */
static int16_t value(const uint8_t *r)
{
    return (int16_t)(((uint16_t)r[1] << 8) | (r[0] & 0xC0)) >> 6;
}

uint8_t bmp_as_read(int16_t *x, int16_t *y, int16_t *z)
{
    uint8_t r[6];

    spi_ok = 1;
    read_registers(REG_ACC_X, r, 6);
    *x = value(&r[0]);
    *y = value(&r[2]);
    *z = value(&r[4]);
    return spi_ok;
}
