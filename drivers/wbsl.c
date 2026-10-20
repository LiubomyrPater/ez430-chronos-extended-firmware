/**
    drivers/wbsl.c: the radio flashing protocol (WBSL) of the kit's dongle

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

/* The protocol of radio flashing (WBSL), spoken by the kit's dongle with
   its stock firmware, without SimpliciTI: radio settings and packets as
   in RFBSL and the RAM updater. The watch
   finds the dongle with a broadcast discovery (answered once per WBSL
   session), then the dongle sends a header (number of packets) and the
   numbered packets on its own, the watch acknowledges each. */

#include "wbsl.h"

#ifdef USE_WBSL

#include <msp430.h>

#include "display.h"
#include "radio.h"
#include "rf1a.h"

#define WATCH_ADDR      0xAD
#define PA_POWER        0x8C        /* +1 dBm, as SimpliciTI's level 2 */
#define EOP             BIT9        /* RFIFG9 falling edge: end of packet */

/* radio settings of RFBSL: 869.525 MHz, 250 kBaud GFSK, address 0xAD,
   variable length, CRC, status (RSSI, LQI|CRC_OK) appended */
static const uint8_t regs[][2] = {
    {IOCFG2, 0x29}, {IOCFG1, 0x1E}, {IOCFG0, 0x1B}, {FIFOTHR, 0x07},
    {SYNC1, 0xD3}, {SYNC0, 0x91}, {PKTLEN, 0xFE}, {PKTCTRL1, 0x05},
    {PKTCTRL0, 0x45}, {ADDR, WATCH_ADDR}, {CHANNR, 0x00},
    {FSCTRL1, 0x0C}, {FSCTRL0, 0x00},
    {FREQ2, 0x21}, {FREQ1, 0x71}, {FREQ0, 0x7A},
    {MDMCFG4, 0x2D}, {MDMCFG3, 0x3B}, {MDMCFG2, 0x13}, {MDMCFG1, 0x22},
    {MDMCFG0, 0xF8}, {DEVIATN, 0x62},
    {MCSM2, 0x07}, {MCSM1, 0x3C}, {MCSM0, 0x18},
    {FOCCFG, 0x1D}, {BSCFG, 0x1C},
    {AGCCTRL2, 0xC7}, {AGCCTRL1, 0x00}, {AGCCTRL0, 0xB0},
    {WOREVT1, 0x87}, {WOREVT0, 0x6B}, {WORCTRL, 0xF8},
    {FREND1, 0xB6}, {FREND0, 0x10},
    {FSCAL3, 0xEA}, {FSCAL2, 0x2A}, {FSCAL1, 0x00}, {FSCAL0, 0x1F},
    {AGCTEST, 0x88}, {PTEST, 0x7F}, {FSTEST, 0x59},
    {TEST2, 0x88}, {TEST1, 0x31}, {TEST0, 0x09},
};

/* [length] [destination] [source] ...: broadcast discovery */
static const uint8_t disc[8] = {7, 0x00, WATCH_ADDR, 0x00,
                                0xBA, 0x5E, 0xBA, 0x11};

uint8_t wbsl_buf[WBSL_BUF_MAX];
uint8_t wbsl_dongle;

static uint8_t on;
static void (*listener)(uint8_t result);

/* stage in line 1 while the radio starts: shows where it hangs */
static void stage(uint8_t n)
{
    _printf(0, LCD_SEG_L1_3_0, " r%u ", n);
}

uint8_t wbsl_open(void)
{
    uint16_t t;
    uint8_t i;

    RF1AIE = 0;
    /* SRES as SimpliciTI does it (Strobe() skips it): no status byte is
       waited for, the radio is resetting */
    stage(1);
    RF1AIFCTL1 &= ~RFSTATIFG;
    while (!(RF1AIFCTL1 & RFINSTRIFG));
    RF1AINSTRB = RF_SRES;
    (void)RF1ASTAT0B;
    __delay_cycles(12000);          /* 1 ms */
    stage(2);
    Strobe(RF_SIDLE);
    stage(3);
    for (t = 10000; t && (ReadSingleReg(MARCSTATE) & 0x1F) != 1; t--)
        __delay_cycles(120);
    if (!t) {
        display_chars(0, LCD_SEG_L1_3_0, "rERR", SEG_SET);
        radio_powerdown();
        return 0;
    }
    stage(4);
    for (i = 0; i < sizeof(regs) / sizeof(regs[0]); i++)
        WriteSingleReg(regs[i][0], regs[i][1]);
    /* first PATABLE entry, as SimpliciTI sets the power */
    WriteSingleReg(PATABLE, PA_POWER);
    RF1AIES |= EOP;
    RF1AIFG = 0;
    on = 1;
    return 1;
}

void wbsl_close(void)
{
    if (!on)
        return;
    on = 0;
    listener = 0;
    RF1AIE = 0;
    RF1AIFG = 0;
    radio_powerdown();
}

static void rx_flush(void)
{
    Strobe(RF_SIDLE);
    Strobe(RF_SFRX);
    RF1AIFG &= ~EOP;
    Strobe(RF_SRX);
}

void wbsl_send(const uint8_t *p, uint8_t n)
{
    uint16_t t;

    Strobe(RF_SIDLE);
    Strobe(RF_SFRX);
    Strobe(RF_SFTX);
    WriteBurstReg(RF_TXFIFOWR, (uint8_t *)p, n);
    Strobe(RF_STX);
    for (t = 2000; t && (ReadSingleReg(MARCSTATE) & 0x1F) != 1; t--)
        __delay_cycles(120);
    /* MCSM1: IDLE after TX, so listen again */
    RF1AIFG &= ~EOP;
    Strobe(RF_SRX);
}

void wbsl_discover(void)
{
    wbsl_send(disc, sizeof(disc));
}

/* [5] [dongle] [watch] [ok] [number hi] [number lo] */
void wbsl_ack(uint8_t ok, uint16_t num)
{
    uint8_t p[6] = {5, 0, WATCH_ADDR, 0, 0, 0};

    p[1] = wbsl_dongle;
    p[3] = ok;
    p[4] = (num >> 8) & 0x7F;
    p[5] = num;
    __delay_cycles(3300);           /* as the updater, ~0.27 ms */
    wbsl_send(p, sizeof(p));
}

static uint8_t rx_bytes(void)
{
    uint8_t a, b = ReadSingleReg(RXBYTES);

    do {
        a = b;
        b = ReadSingleReg(RXBYTES);
    } while (a != b);
    return a;
}

uint8_t wbsl_read(void)
{
    uint8_t n = rx_bytes();

    if (!n)
        return 0;                   /* not for the watch, dropped */
    if (n > WBSL_BUF_MAX) {         /* also the overflow bit */
        rx_flush();
        return 0;
    }
    ReadBurstReg(RF_RXFIFORD, wbsl_buf, n);
    if (wbsl_buf[0] + 3 > n || wbsl_buf[0] < 3) {
        rx_flush();
        return 0;
    }
    return (wbsl_buf[wbsl_buf[0] + 2] & 0x80) ? 1 : 2;
}

uint8_t wbsl_receive(uint16_t ms)
{
    uint32_t t = (uint32_t)ms * 10;
    uint8_t r;

    for (; t; t--) {
        if (!(RF1AIFG & EOP)) {
            __delay_cycles(1200);   /* 0.1 ms at 12 MHz */
            continue;
        }
        RF1AIFG &= ~EOP;
        r = wbsl_read();
        if (r)
            return r;
    }
    return 0;
}

uint8_t wbsl_is_answer(void)
{
    if (wbsl_buf[3] != 1)
        return 0;
    wbsl_dongle = wbsl_buf[2];
    return 1;
}

int8_t wbsl_rssi(void)
{
    return (int8_t)wbsl_buf[wbsl_buf[0] + 1] / 2 - 74;
}

void wbsl_listen(void (*fn)(uint8_t result))
{
    listener = fn;
    RF1AIFG &= ~EOP;
    if (fn)
        RF1AIE |= EOP;
    else
        RF1AIE &= ~EOP;
}

uint8_t wbsl_isr(void)
{
    uint8_t r;

    if (!listener)
        return 0;
    if (RF1AIV == RF1AIV_RFIFG9) {
        r = wbsl_read();
        if (r && listener)
            listener(r);
    }
    return 1;
}

#endif /* USE_WBSL */
