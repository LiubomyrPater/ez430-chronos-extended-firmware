/**
    modules/acctest.c: test screen for the BMA250 accelerometer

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
#ifdef CONFIG_MOD_ACCTEST

/* Shows one axis of the accelerometer in mg, once per second. Only for
   checking the driver on the watch. */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/acc.h"

static uint8_t acctest_axis;    /* 0 = X, 1 = Y, 2 = Z */
static uint8_t acctest_ok;     /* the chip, ACC_NONE: error */

static void acctest_show(enum sys_message msg)
{
    int16_t v[3];

    if (!acctest_ok || !acc_read(&v[0], &v[1], &v[2])) {
        acctest_ok = 0;
        display_chars(0, LCD_SEG_L1_3_0, " ERR", SEG_SET);
        display_clear(0, 2);
        return;
    }

    /* the chip: b = BMA250 (white PCB), c = CMA3000 (black PCB) */
    display_char(0, LCD_SEG_L1_3, " BC"[acctest_ok], SEG_SET);
    display_char(0, LCD_SEG_L1_0, "XYZ"[acctest_axis], SEG_SET);
    /* +-2 g range: 3.91 mg per count */
    _printf(0, LCD_SEG_L2_4_0, "%4s", (int32_t)v[acctest_axis] * 391 / 100);
}

static void acctest_updown(void)
{
    if (++acctest_axis > 2)
        acctest_axis = 0;
    acctest_show(SYS_MSG_NONE);
}

static void acctest_activate(void)
{
    display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    acctest_ok = acc_start(ACC_BW_8HZ);
    display_clear(0, 1);
    menu_arrows(acctest_ok);
    acctest_show(SYS_MSG_NONE);
    sys_messagebus_register(&acctest_show, SYS_MSG_RTC_SECOND);
}

static void acctest_deactivate(void)
{
    sys_messagebus_unregister_all(&acctest_show);
    acc_stop();
    menu_arrows(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_acctest_init(void)
{
    menu_add_debug_entry("AXYZ",
                   &acctest_updown,
                   &acctest_updown,
                   NULL,
                   NULL,
                   NULL,
                   NULL,
                   &acctest_activate,
                   &acctest_deactivate);
}

#endif /* CONFIG_MOD_ACCTEST */
