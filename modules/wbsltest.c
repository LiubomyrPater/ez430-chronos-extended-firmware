/**
    modules/wbsltest.c: receiving test for the radio flashing protocol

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

/* DEBUG module: listed under Debug in make config, off by default */

#include "config.h"
#ifdef CONFIG_MOD_WBSLTEST

/* The protocol of radio flashing (WBSL) of the kit's dongle, received
   without SimpliciTI (drivers/wbsl.c).
   Nothing is written, the module only shows what came.

   UP/DOWN choose the test, # starts it, ✱ leaves (radio off).
   PING: run "python3 contrib/ChronosTool.py wbsltest ping" first; every
     second the watch sends the discovery packet, line 1 RSSI of the
     dongle's answer in dBm ("----": none), line 2 answers so far.
     # again stops.
   RECV: run "python3 contrib/ChronosTool.py wbsltest" first; the watch
     finds the dongle (DISC), takes the header (HEAD) and the numbered
     packets (line 1: packet number), then shows line 1 the 16 bit sum of
     the data bytes (hex), line 2 their count; the script prints both to
     compare. Blocking, up to ~30 s per step. */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/wbsl.h"
#include "drivers/wdt.h"

#define DISC_TRIES      30
#define HEAD_WAIT_MS    20000
#define DATA_WAIT_MS    500
#define DATA_ERRORS     20          /* failures in a row: give up */

static uint8_t mode;                /* 0 PING, 1 RECV */
static uint8_t on;
static uint16_t answers;

static void show_rssi(int8_t rssi)
{
    display_char(0, LCD_SEG_L1_3, '-', SEG_SET);
    _printf(0, LCD_SEG_L1_2_0, "%3u", (uint8_t)-rssi);
}

static uint8_t discover(void)
{
    wbsl_discover();
    return wbsl_receive(DATA_WAIT_MS) == 1 && wbsl_is_answer();
}

/* ------------------------------ PING ------------------------------- */

static void ping_second(enum sys_message msg)
{
    if (discover()) {
        answers++;
        show_rssi(wbsl_rssi());
    } else {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    }
    _printf(0, LCD_SEG_L2_4_0, "%5u", answers);
}

/* ------------------------------ RECV ------------------------------- */

static void fail(const char *l2, uint16_t num)
{
    _printf(0, LCD_SEG_L1_3_0, "%4u", num);
    display_chars(0, LCD_SEG_L2_4_0, l2, SEG_SET);
}

static void recv(void)
{
    uint16_t total, expected = 0, num, sum = 0, bytes = 0;
    uint8_t i, p, r, errors = 0;

    display_chars(0, LCD_SEG_L2_4_0, " DISC", SEG_SET);
    for (i = 1; ; i++) {
        _printf(0, LCD_SEG_L1_3_0, "%4u", i);
        wdt_poll();
        if (discover())
            break;
        if (i == DISC_TRIES) {
            fail(" FAIL", i);
            return;
        }
        __delay_cycles(6000000);    /* 0.5 s, one try per second */
    }

    display_chars(0, LCD_SEG_L2_4_0, " HEAD", SEG_SET);
    _printf(0, LCD_SEG_L1_3_0, "%04x", wbsl_dongle);
    for (num = 0; ; num++) {
        wdt_poll();
        if (wbsl_receive(1000) == 1 && wbsl_buf[2] == wbsl_dongle)
            break;
        if (num == HEAD_WAIT_MS / 1000) {
            fail("HFAIL", 0);
            return;
        }
    }
    total = wbsl_buf[3] | (uint16_t)wbsl_buf[4] << 8;
    wbsl_ack(1, 0xFFFF);

    display_chars(0, LCD_SEG_L2_4_0, " RECV", SEG_SET);
    while (expected < total) {
        wdt_poll();
        r = wbsl_receive(DATA_WAIT_MS);
        if (r == 1 && wbsl_buf[2] == wbsl_dongle) {
            num = (uint16_t)wbsl_buf[3] << 8 | wbsl_buf[4];
            if (num != expected) {
                /* a repeat (the ack was lost), also of the header */
                wbsl_ack(1, expected - 1);
                continue;
            }
            /* [5] type: 1 first of a chunk ([6..7] address), 2 more */
            p = wbsl_buf[5] == 1 ? 8 : 6;
            for (i = p; i <= wbsl_buf[0]; i++)
                sum += wbsl_buf[i];
            bytes += wbsl_buf[0] + 1 - p;
            wbsl_ack(1, expected);
            expected++;
            errors = 0;
            _printf(0, LCD_SEG_L1_3_0, "%4u", expected);
            continue;
        }
        if (++errors == DATA_ERRORS) {
            fail("DFAIL", expected);
            return;
        }
        if (r == 2)
            wbsl_ack(0, expected);
        else
            wbsl_ack(1, expected - 1);
    }
    _printf(0, LCD_SEG_L1_3_0, "%04x", sum);
    _printf(0, LCD_SEG_L2_4_0, "%5u", bytes);
}

/* ------------------------------ menu ------------------------------- */

static void show_mode(void)
{
    display_chars(0, LCD_SEG_L1_3_0, mode ? "RECV" : "PING", SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, " WBSL", SEG_SET);
}

static void stop(void)
{
    sys_messagebus_unregister_all(&ping_second);
    wbsl_close();
    on = 0;
}

static void num_pressed(void)
{
    if (on) {
        stop();
        show_mode();
        return;
    }
    if (!wbsl_open())
        return;
    if (mode) {
        recv();
        wbsl_close();
        return;
    }
    on = 1;
    answers = 0;
    display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    _printf(0, LCD_SEG_L2_4_0, "%5u", 0);
    sys_messagebus_register(&ping_second, SYS_MSG_RTC_SECOND);
}

static void updown_pressed(void)
{
    if (on)
        return;
    mode ^= 1;
    show_mode();
}

static void wbsltest_activate(void)
{
    show_mode();
}

static void wbsltest_deactivate(void)
{
    stop();
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_wbsltest_init(void)
{
    menu_add_debug_entry("WBSL", &updown_pressed, &updown_pressed, &num_pressed,
                   NULL, NULL, NULL,
                   &wbsltest_activate, &wbsltest_deactivate);
}

#endif /* CONFIG_MOD_WBSLTEST */
