/**
    modules/crashtest.c: unexpected resets, to test the boot code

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
#ifdef CONFIG_MOD_CRASHTEST

/* Resets the watch the way an accident would, without asking for the BOOT
   screen (unlike the RESET entry):
   #       software BOR: the RTC stops like after a brownout, the time
           must come back from RAM (rtca_restore_saved)
   long #  watchdog password violation (PUC): the RTC keeps running
   Expected: the clock comes back at once with the right time, no BOOT
   screen. The fourth reset within a minute stops on BOOT (crash loop). */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/utils.h"

static void crash_bor(void)
{
    REBOOT();
}

static void crash_puc(void)
{
    WDTCTL = 0;                     /* wrong password: PUC */
}

static void crash_activate(void)
{
    display_chars(0, LCD_SEG_L1_3_0, " BOR", SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, "CRASH", SEG_SET);
}

static void crash_deactivate(void)
{
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_crashtest_init(void)
{
    menu_add_debug_entry("CRASH", NULL, NULL, &crash_bor, NULL, &crash_puc, NULL,
                   &crash_activate, &crash_deactivate);
}

#endif /* CONFIG_MOD_CRASHTEST */
