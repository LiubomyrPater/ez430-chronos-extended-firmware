/**
    modules/jam.c: RADIO > JAM, a detector of radio jammers

    Copyright (C) 2026 LiubomyrPater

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

/* JAM (user's request 2026-11-26): is someone jamming the phone or radio
   devices nearby? A jammer fills a whole band with noise, a phone or a
   base station only one or two channels. The radio steps through four
   bands in 1 MHz steps (812 kHz filter) and counts the channels above
   -85 dBm (noise is about -105 dBm): with 60 % of a band or more in two
   sweeps in a row it reports a jammer.

     J 800  822-862 MHz: the LTE 800 gap 822-831 (nothing sends there)
            and the phones' band 832-862
     J 900  870-924 MHz: GSM 900 phones 880-915 and the gap 916-924
     J 868  863.5-869.5 MHz: alarms, meters, remotes (SRD)
     J 433  430.5-436.5 MHz: car keys, gates (weak, antenna for 868)
   The base stations' own bands (791-821, 925-960 MHz) are left out: near
   a mast they are full anyway. Jammers only on 1800, 2100, 2600 MHz,
   Wi-Fi or GPS are out of the radio's reach.

   RADIO > JAM > #: checks continuously (0.15 s a sweep). Line 1 how full
   the fullest band is in percent, line 2 "   OK" or the jammed band
   ("J 900"), the arcs the fill (3 from 60 %, 2 from 30 %, 1 from 10 %);
   a beep when a jammer appears. Long # in the list: background check
   every 10 minutes ON / OFF (two sweeps, ~0.3 s of radio, ~8 uA on
   average; off after a reset); a jammer found opens JAM and beeps.

   About 20 mA while scanning (receiver, a calibration per channel, the
   CPU busy): on a weaker CR2032 the supply supervisor resets the watch
   (RLOG "SUS", seen 2026-11-26). Kept as it is (user). */

#include "config.h"
#include "modules/radio.h"
#ifdef RADIO_JAM

#include "messagebus.h"
#include "drivers/display.h"
#include "drivers/timer.h"
#include "drivers/buzzer.h"
#include "drivers/rf1a.h"
#include "drivers/wbsl.h"

/* FREQ register units: 26 MHz / 2^16 */
#define FREQ_OF(khz)    ((uint32_t)(((unsigned long long)(khz) * 65536ULL \
                                     + 13000ULL) / 26000ULL))
#define STEP            FREQ_OF(1000)
#define FILTER_812K     0x0D        /* MDMCFG4 */
#define LEVEL_RAW       ((-85 + 74) * 2)    /* -85 dBm as raw RSSI */
#define JAM_PERCENT     60
#define PER_TICK        16          /* channels per 20 Hz tick */
#define BG_EVERY        10          /* minutes */

struct region {
    uint32_t f0;
    uint8_t n;
    char label[6];
};

static const struct region regions[] = {
    {FREQ_OF(822000), 41, "J 800"},
    {FREQ_OF(870000), 55, "J 900"},
    {FREQ_OF(863500), 7, "J 868"},
    {FREQ_OF(430500), 7, "J 433"},
};
#define NREG (sizeof(regions) / sizeof(regions[0]))

static uint8_t cnt[NREG];           /* channels above the level */
static uint8_t fill[NREG];          /* percent, last sweep */
static uint8_t reg, ch, sweeps;
static uint8_t full_now, full_before;
static uint8_t jammed;              /* region + 1, 0: none */
static uint8_t bg_on, bg_min;
static note found_beep[6] = {0x1931, 0x1900, 0x1931, 0x1900, 0x1931,
                             0x000F};

/* one channel: tune, receive, read the RSSI */
static int8_t sample(uint32_t f)
{
    uint16_t t;

    Strobe(RF_SIDLE);
    for (t = 1000; t && (ReadSingleReg(MARCSTATE) & 0x1F) != 0x01; t--)
        ;
    WriteSingleReg(FREQ2, f >> 16);
    WriteSingleReg(FREQ1, f >> 8);
    WriteSingleReg(FREQ0, f);
    Strobe(RF_SRX);                 /* calibrates first (MCSM0) */
    for (t = 3000; t && (ReadSingleReg(MARCSTATE) & 0x1F) != 0x0D; t--)
        ;
    __delay_cycles(4800);           /* 0.4 ms: the RSSI settles */
    return (int8_t)ReadSingleReg(RSSI);
}

/* the next channel; 1 = a sweep is done */
static uint8_t step(void)
{
    const struct region *r = &regions[reg];
    uint8_t i, full = 0, worst = 0;

    if (sample(r->f0 + (uint32_t)ch * STEP) > LEVEL_RAW)
        cnt[reg]++;
    if (++ch < r->n)
        return 0;
    ch = 0;
    if (++reg < NREG)
        return 0;
    reg = 0;

    /* a sweep: a jammer when a band is full twice in a row */
    for (i = 0; i < NREG; i++) {
        fill[i] = (uint16_t)cnt[i] * 100 / regions[i].n;
        cnt[i] = 0;
        if (fill[i] >= JAM_PERCENT && fill[i] >= fill[worst]) {
            full = 1;
            worst = i;
        }
    }
    full_before = full_now;
    full_now = full ? worst + 1 : 0;
    jammed = full_before && full_now ? full_now : 0;
    if (sweeps < 255)
        sweeps++;
    Strobe(RF_SIDLE);
    Strobe(RF_SFRX);                /* in case a packet filled the FIFO */
    return 1;
}

static void restart(void)
{
    uint8_t i;

    reg = 0;
    ch = 0;
    sweeps = 0;
    full_now = 0;
    for (i = 0; i < NREG; i++)
        cnt[i] = fill[i] = 0;
    WriteSingleReg(MDMCFG4, FILTER_812K);
}

static void show(void)
{
    uint8_t i, top = 0;

    for (i = 0; i < NREG; i++)
        if (fill[i] > top)
            top = fill[i];
    if (!sweeps) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        return;
    }
    _printf(0, LCD_SEG_L1_3_0, "%4u", top);
    display_symbol(0, LCD_SYMB_PERCENT, SEG_ON);
    display_chars(0, LCD_SEG_L2_4_0,
                  jammed ? regions[jammed - 1].label : "   OK", SEG_SET);
    radio_arcs(top >= 60 ? 3 : top >= 30 ? 2 : top >= 10 ? 1 : 0);
}

static void jam_tick(enum sys_message msg)
{
    uint8_t k, was = jammed;

    for (k = 0; k < PER_TICK; k++)
        if (step()) {
            if (jammed && !was)
                buzzer_play_light(found_beep);
            break;
        }
    /* receiver off until the next tick: about half the current */
    Strobe(RF_SIDLE);
}

static void jam_start(void)
{
    if (!wbsl_open()) {
        radio_fn_end(" ERR", NULL);
        return;
    }
    restart();
    jammed = 0;
    show();
    sys_messagebus_register(&jam_tick, SYS_MSG_TIMER_20HZ);
    start_timer0_20hz();
}

static void jam_stop(void)
{
    sys_messagebus_unregister_all(&jam_tick);
    stop_timer0_20hz();
    wbsl_close();
    display_symbol(0, LCD_SYMB_PERCENT, SEG_OFF);
}

static void jam_second(void)
{
    show();
}

/* chosen in the list: line 1 the background check, line 2 the last
   result of a background check if it found a jammer */
static void jam_show(void)
{
    display_chars(0, LCD_SEG_L1_3_0, bg_on ? " ON " : " OFF", SEG_SET);
    if (jammed)
        display_chars(0, LCD_SEG_L2_4_0, regions[jammed - 1].label,
                      SEG_SET);
}

/* long #: background check on / off */
static void jam_lnum(void)
{
    bg_on = !bg_on;
    bg_min = 0;
    jam_show();
}

/* every BG_EVERY minutes: two sweeps, ~0.3 s */
static void bg_minute(enum sys_message msg)
{
    uint8_t s;

    if (!bg_on || ++bg_min < BG_EVERY)
        return;
    bg_min = 0;
    if (radio_busy() || !wbsl_open())
        return;
    restart();
    for (s = 0; s < 2; )
        s += step();
    wbsl_close();
    if (jammed)
        radio_alert(&radio_fn_jam);
}

void radio_jam_init(void)
{
    sys_messagebus_register(&bg_minute, SYS_MSG_RTC_MINUTE);
}

const struct radio_fn radio_fn_jam = {
    "JAM", &jam_start, &jam_second, NULL, NULL, NULL, &jam_stop,
    &jam_show, NULL, NULL, &jam_lnum, NULL, NULL, NULL, 1
};

#endif /* RADIO_JAM */
