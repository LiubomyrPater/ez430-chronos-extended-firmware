/**
    modules/segtest.c: find the LCD symbols on the glass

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
#ifdef CONFIG_MOD_SEGTEST

/* UP/DOWN step through the symbols 0-25 of display.h, only that symbol is
   on, line 1 shows its number (used 2026-10-06 to find kcal/km/mi for the
   Sunday of alarm 3). Leaving the screen turns all symbols off; the clock
   draws its own again. */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"

#define LAST_SYMB   LCD_ICON_BEEPER3

static uint8_t seg;

static void seg_show(uint8_t on)
{
    display_symbol(0, seg, on ? SEG_ON : SEG_OFF);
    if (on)
        _printf(0, LCD_SEG_L1_1_0, "%02u", seg);
}

/* DOWN: next, UP: previous */
static void seg_next(void)
{
    seg_show(0);
    seg = seg < LAST_SYMB ? seg + 1 : 0;
    seg_show(1);
}

static void seg_prev(void)
{
    seg_show(0);
    seg = seg ? seg - 1 : LAST_SYMB;
    seg_show(1);
}

static void seg_activate(void)
{
    uint8_t i;

    for (i = 0; i <= LAST_SYMB; i++)
        display_symbol(0, i, SEG_OFF | BLINK_OFF);
    display_chars(0, LCD_SEG_L2_4_0, " SEG ", SEG_SET);
    seg_show(1);
}

static void seg_deactivate(void)
{
    seg_show(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_segtest_init(void)
{
    menu_add_debug_entry("SEG", &seg_prev, &seg_next, NULL, NULL, NULL, NULL,
                   &seg_activate, &seg_deactivate);
}

#endif /* CONFIG_MOD_SEGTEST */
