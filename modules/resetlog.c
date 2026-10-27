/**
    modules/resetlog.c: log of the resets and their causes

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
#ifdef CONFIG_MOD_RESETLOG

/* The boot code records every reset with its cause (SYSRSTIV) and the time
   in RAM that survives resets (boot.c, reset_log); a battery change clears
   it. Mainly to see whether the watchdog fires during normal use.

   Line 1: time HH:MM of the reset, line 2: cause and day of the month,
   e.g. "Wdt08". The newest entry first, DOWN older, UP newer. Empty log:
   "----" / "nonE". Long #: clear the log.

   Causes: Wdt watchdog timeout, SFt software reset (RESET entry, CRASH #),
   bOr power-on or brownout, SuS supply supervisor (battery dip), WdK
   watchdog password (CRASH long #), rSt reset pin, FLK flash key, PKY PMM
   key, POr software POR, PEr peripheral fetch, other: the code in hex. */

#include "messagebus.h"
#include "menu.h"
#include "boot.h"

#include "drivers/display.h"

static uint8_t pos;             /* 0: newest */

/* upper case: the LCD font has only these (B shows as b, D as d, ...);
   lower case letters would stay blank */
static const char *cause_name(uint8_t c)
{
    switch (c) {
    case SYSRSTIV_WDTTO:    return "WDT";
    case SYSRSTIV_DOBOR:    return "SFT";
    case SYSRSTIV_BOR:      return "BOR";
    case SYSRSTIV_SVSL:
    case SYSRSTIV_SVSH:     return "SUS";
    case SYSRSTIV_WDTKEY:   return "WDK";
    case SYSRSTIV_RSTNMI:   return "RST";
    case SYSRSTIV_KEYV:     return "FLK";
    case SYSRSTIV_PMMKEY:   return "PKY";
    case SYSRSTIV_DOPOR:    return "POR";
    case SYSRSTIV_PERF:     return "PER";
    default:                return 0;
    }
}

static uint8_t entries(void)
{
    return reset_log.count < RESET_LOG_LEN ? reset_log.count : RESET_LOG_LEN;
}

static void rlog_show(void)
{
    volatile struct reset_entry *e;
    const char *name;
    uint8_t n = entries();

    display_clear(0, 1);
    display_clear(0, 2);
    if (!n) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        display_chars(0, LCD_SEG_L2_4_0, " NONE", SEG_SET);
        menu_arrows(0);
        return;
    }
    if (pos >= n)
        pos = 0;
    e = &reset_log.entries[(reset_log.next + RESET_LOG_LEN - 1 - pos)
                           % RESET_LOG_LEN];

    if (e->hour == 0xff) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    } else {
        _printf(0, LCD_SEG_L1_3_2, "%02u", e->hour);
        _printf(0, LCD_SEG_L1_1_0, "%02u", e->min);
        display_symbol(0, LCD_SEG_L1_COL, SEG_ON);
    }

    name = cause_name(e->cause);
    if (name)
        display_chars(0, LCD_SEG_L2_4_2, name, SEG_SET);
    else
        _printf(0, LCD_SEG_L2_4_2, "%03x", e->cause);
    if (e->day != 0xff)
        _printf(0, LCD_SEG_L2_1_0, "%02u", e->day);
    menu_arrows(n > 1);
}

/* DOWN: older, UP: newer */
static void rlog_down(void)
{
    if (++pos >= entries())
        pos = 0;
    rlog_show();
}

static void rlog_up(void)
{
    pos = pos ? pos - 1 : (entries() ? entries() - 1 : 0);
    rlog_show();
}

static void rlog_clear(void)
{
    reset_log_clear();
    pos = 0;
    rlog_show();
}

static void rlog_activate(void)
{
    pos = 0;
    rlog_show();
}

static void rlog_deactivate(void)
{
    menu_arrows(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_resetlog_init(void)
{
    menu_set_icon(menu_add_debug_entry("RLOG", &rlog_up, &rlog_down, NULL, NULL,
                                 &rlog_clear, NULL, &rlog_activate,
                                 &rlog_deactivate), LCD_ICON_RECORD, 1);
}

#endif /* CONFIG_MOD_RESETLOG */
