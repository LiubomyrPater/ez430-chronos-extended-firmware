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

static uint32_t best_ticks = 0xFFFFFFFF;
static uint16_t best_wakeups;

static void awake_show(void)
{
    uint32_t us;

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

static void awake_minute(enum sys_message msg)
{
    if (awake_ticks < best_ticks) {
        best_ticks = awake_ticks;
        best_wakeups = awake_wakeups;
    }
    awake_ticks = 0;
    awake_wakeups = 0;
}

static void awake_activate(void)
{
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
    menu_add_entry("AWAKE", NULL, NULL, NULL, NULL, NULL, NULL,
                   &awake_activate, &awake_deactivate);
}

#endif /* CONFIG_MOD_AWAKE */
