/**
    modules/awake.c: how long the CPU is awake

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
#ifdef CONFIG_MOD_AWAKE

/* openchronos.c adds up the time between a wake-up and the next sleep
   (Timer0, 61 us steps). Every minute the sum is taken; the screen shows
   the quietest minute since it was left last: line 1 microseconds awake
   per second, line 2 wake-ups in that minute. Leave AWAKE, stay on the
   clock screen for 3+ minutes, then come back. Measured 2026-10-06: 48 us/s
   without, 459 us/s with the altimeter in the background. */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"

extern uint32_t awake_ticks;
extern uint16_t awake_wakeups;
extern uint16_t awake_rtc_irq;

static uint32_t best_ticks = 0xFFFFFFFF;
static uint16_t best_wakeups;
static uint16_t sec_msgs;           /* SYS_MSG_RTC_SECOND in this minute */
static uint16_t last_wakeups, last_irq, last_msgs;  /* last full minute */
static uint8_t page;
static uint8_t partial = 1;         /* the first minute after start is short */

static void awake_show(void)
{
    uint32_t us;

    display_clear(0, 1);
    display_clear(0, 2);
    if (page == 1) {
        /* last full minute: RTC second interrupts / second messages */
        _printf(0, LCD_SEG_L1_3_0, "%4u", last_irq);
        _printf(0, LCD_SEG_L2_4_0, "%5u", last_msgs);
        return;
    }
    if (page == 2) {
        /* last full minute: wake-ups */
        display_chars(0, LCD_SEG_L1_3_0, "  LA", SEG_SET);
        _printf(0, LCD_SEG_L2_4_0, "%5u", last_wakeups);
        return;
    }
    if (best_ticks == 0xFFFFFFFF) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        display_chars(0, LCD_SEG_L2_4_0, " ----", SEG_SET);
        return;
    }
    /* ticks of 1/16384 s in 60 s -> us per second */
    us = best_ticks * 15625 / 256 / 60;
    _printf(0, LCD_SEG_L1_3_0, "%4u", us > 9999 ? 9999 : us);
    _printf(0, LCD_SEG_L2_4_0, "%5u", best_wakeups);
}

static void awake_second(enum sys_message msg)
{
    sec_msgs++;
}

static void awake_minute(enum sys_message msg)
{
    /* the first "minute" after start is shorter and would always look the
       quietest (this gave 49 wake-ups instead of ~61 on 2026-10-06) */
    if (partial)
        partial = 0;
    else if (awake_ticks < best_ticks) {
        best_ticks = awake_ticks;
        best_wakeups = awake_wakeups;
    }
    last_wakeups = awake_wakeups;
    last_irq = awake_rtc_irq;
    last_msgs = sec_msgs;
    awake_ticks = 0;
    awake_wakeups = 0;
    awake_rtc_irq = 0;
    sec_msgs = 0;
}

/* DOWN/UP: page 0 awake time and wake-ups (quietest minute), page 1 RTC
   second interrupts and second messages, page 2 wake-ups (last minute) */
static void awake_next(void)
{
    page = page < 2 ? page + 1 : 0;
    awake_show();
}

static void awake_prev(void)
{
    page = page ? page - 1 : 2;
    awake_show();
}

static void awake_activate(void)
{
    page = 0;
    awake_show();
}

static void awake_deactivate(void)
{
    /* start a new measurement */
    best_ticks = 0xFFFFFFFF;
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_awake_init(void)
{
    sys_messagebus_register(&awake_minute, SYS_MSG_RTC_MINUTE);
    sys_messagebus_register(&awake_second, SYS_MSG_RTC_SECOND);
    menu_add_debug_entry("AWAKE", &awake_prev, &awake_next, NULL, NULL, NULL,
                   NULL, &awake_activate, &awake_deactivate);
}

#endif /* CONFIG_MOD_AWAKE */
