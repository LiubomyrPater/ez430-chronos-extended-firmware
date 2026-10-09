/**
    modules/radio.c: radio functions with the kit's USB dongle (RADIO)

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

/* RADIO: one menu entry with its own list of radio functions, all over
   SimpliciTI to the dongle (drivers/rflink.c). Line 2 shows the function,
   UP/DOWN choose it (DOWN = next), # starts it: the watch links to the
   dongle (LINK, up to 30 s), then the function runs until ✱ (back to the
   clock) or 10 minutes have passed (radio off, " OFF"). The radio is on
   only while a function runs.

   RANGE, range test: run "python3 contrib/ChronosTool.py range" on the
   computer first. Every second the watch pings the dongle (its stack
   answers by itself) and shows
     line 1: RSSI of the answer in dBm ("----" when it got none),
     line 2: answered pings of the last 10 in percent,
     arcs (((: 3 from -60 dBm, 2 from -75 dBm, 1 below, none when lost.
   Three missed pings in a row beep once (the link is lost). Then it
   sends [0x03, sequence, RSSI, percent] in the dongle's data mode, so the
   computer shows what the watch sees and how many reports it missed.
   # while running: count the percentage anew. */

#include "config.h"
#ifdef CONFIG_MOD_RADIO

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/buzzer.h"
#include "drivers/rflink.h"

#include "bsp.h"
#include "mrfi.h"
#include "nwk_types.h"
#include "nwk_api.h"
/* the ping itself: SMPL_Ping() would need the stack's EXTENDED_API */
#include "nwk_ping.h"

#define LINK_TRIES      30          /* seconds */
#define RUN_MAX_SEC     600         /* radio off after 10 minutes */

struct radio_fn {
    const char *name;
    void (*start)(void);
    void (*second)(void);
    void (*num)(void);
};

static uint8_t sel;                 /* function in the list */
static uint8_t running;
static uint16_t run_sec;

/* ------------------------------ RANGE ------------------------------ */

#define RANGE_WINDOW    10          /* pings for the percentage */
#define RANGE_LOST      3           /* missed in a row: link lost */
#define RANGE_REPORT    0x03        /* report type in the data mode */

static uint16_t range_hist;         /* bit set = answered, newest bit 0 */
static uint8_t range_count;         /* pings in range_hist, max WINDOW */
static uint8_t range_missed;        /* missed in a row */
static uint8_t range_seq;
static note range_lost_beep[4] = {0x1931, 0x1900, 0x1931, 0x000F};

static void arcs(uint8_t n)
{
    display_symbol(0, LCD_ICON_BEEPER1, (n >= 1 ? SEG_ON : SEG_OFF) | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER2, (n >= 2 ? SEG_ON : SEG_OFF) | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER3, (n >= 3 ? SEG_ON : SEG_OFF) | BLINK_OFF);
}

/* RSSI in line 1: " -75", "-102" */
static void show_rssi(int8_t rssi)
{
    uint8_t a = -rssi;

    if (rssi >= 0) {
        _printf(0, LCD_SEG_L1_3_0, "%4u", rssi);
    } else if (a >= 100) {
        display_char(0, LCD_SEG_L1_3, '-', SEG_SET);
        _printf(0, LCD_SEG_L1_2_0, "%3u", a);
    } else {
        display_char(0, LCD_SEG_L1_3, ' ', SEG_SET);
        display_char(0, LCD_SEG_L1_2, '-', SEG_SET);
        _printf(0, LCD_SEG_L1_1_0, "%2u", a);
    }
}

static uint8_t range_percent(void)
{
    uint8_t i, n = 0;

    for (i = 0; i < range_count; i++)
        n += (range_hist >> i) & 1;
    return range_count ? (uint16_t)n * 100 / range_count : 0;
}

static void range_num(void)
{
    range_hist = 0;
    range_count = 0;
    range_missed = 0;
    display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    display_clear(0, 2);
}

static void range_start(void)
{
    range_num();
    arcs(0);
}

static void range_second(void)
{
    uint8_t ok, pct, report[4];
    int8_t rssi = nwk_last_rssi;

    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    ok = nwk_ping(rflink_id) == SMPL_SUCCESS;
    if (ok)
        rssi = nwk_last_rssi;

    range_hist = (range_hist << 1) | ok;
    if (range_count < RANGE_WINDOW)
        range_count++;
    pct = range_percent();

    /* the report for the computer, also when the ping got no answer */
    report[0] = RANGE_REPORT;
    report[1] = ++range_seq;
    report[2] = ok ? (uint8_t)rssi : 0x80;
    report[3] = pct;
    SMPL_SendOpt(rflink_id, report, sizeof(report), SMPL_TXOPTION_NONE);
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);

    if (ok) {
        range_missed = 0;
        show_rssi(rssi);
        arcs(rssi >= -60 ? 3 : rssi >= -75 ? 2 : 1);
    } else {
        if (++range_missed == RANGE_LOST)
            buzzer_play(range_lost_beep);
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        arcs(0);
    }
    display_clear(0, 2);
    _printf(0, LCD_SEG_L2_2_0, "%3u", pct);
}

/* ------------------------------ list ------------------------------- */

static const struct radio_fn fns[] = {
    {"RANGE", &range_start, &range_second, &range_num},
};
#define FN_COUNT (sizeof(fns) / sizeof(fns[0]))

static void show_list(const char *l1)
{
    display_chars(0, LCD_SEG_L1_3_0, l1, SEG_SET);
    display_clear(0, 2);
    display_chars(0, LCD_SEG_L2_4_0, fns[sel].name, SEG_SET);
}

static void radio_second(enum sys_message msg)
{
    if (++run_sec >= RUN_MAX_SEC) {
        sys_messagebus_unregister_all(&radio_second);
        running = 0;
        rflink_close();
        arcs(0);
        show_list(" OFF");
        return;
    }
    fns[sel].second();
}

static void stop(void)
{
    if (running) {
        sys_messagebus_unregister_all(&radio_second);
        running = 0;
    }
    rflink_close();
}

static void num_pressed(void)
{
    if (running) {
        fns[sel].num();
        return;
    }
    show_list("LINK");
    display_symbol(0, LCD_ICON_BEEPER1, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER2, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER3, SEG_ON | BLINK_ON);
    if (!rflink_open(LINK_TRIES)) {
        arcs(0);
        show_list("FAIL");
        return;
    }
    arcs(0);
    running = 1;
    run_sec = 0;
    fns[sel].start();
    sys_messagebus_register(&radio_second, SYS_MSG_RTC_SECOND);
}

/* DOWN: next function, UP: previous; not while one runs */
static void down_pressed(void)
{
    if (running || FN_COUNT < 2)
        return;
    sel = (sel + 1) % FN_COUNT;
    show_list("    ");
}

static void up_pressed(void)
{
    if (running || FN_COUNT < 2)
        return;
    sel = (sel + FN_COUNT - 1) % FN_COUNT;
    show_list("    ");
}

static void radio_activate(void)
{
    menu_arrows(FN_COUNT > 1);
    show_list("    ");
}

static void radio_deactivate(void)
{
    stop();
    arcs(0);
    menu_arrows(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_radio_init(void)
{
    menu_set_icon(menu_add_entry("RADIO", &up_pressed, &down_pressed,
                                 &num_pressed, NULL, NULL, NULL,
                                 &radio_activate, &radio_deactivate),
                  LCD_ICON_BEEPER1, 3);
}

#endif /* CONFIG_MOD_RADIO */
