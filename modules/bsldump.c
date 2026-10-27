/**
    modules/bsldump.c: copy the radio boot loader (RFBSL) to main flash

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
#ifdef CONFIG_MOD_BSLDUMP

/* The USB FET reads the BSL flash (0x1000, RFBSL) only as 0x3FFF, even
   with the protection bit SYSBSLPE cleared. The CPU can read it once the
   bit is cleared: # copies the 2 KB to a reserved area of main flash,
   which the FET reads normally. Line 1: the
   first word of the copy (3FFF: still protected), line 2: dONE. The BSL
   flash itself is only read, never written. */

#include <string.h>

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"

#define BSL_START   ((const volatile uint16_t *)0x1000)
#define BSL_WORDS   1024

/* four main flash segments, address in the link map (bsl_copy) */
const uint16_t bsl_copy[BSL_WORDS] __attribute__((aligned(512))) = {0xFFFF};

static void bsldump_num(void)
{
    volatile uint16_t *dst = (volatile uint16_t *)bsl_copy;
    uint16_t i, prot = SYSBSLC;

    __asm__("" : "+r"(dst));
    __disable_interrupt();
    SYSBSLC = prot & ~SYSBSLPE;     /* back after the next reset anyway */
    FCTL3 = FWKEY;
    for (i = 0; i < BSL_WORDS; i += 256) {
        FCTL1 = FWKEY | ERASE;
        dst[i] = 0;                 /* dummy write erases the segment */
    }
    FCTL1 = FWKEY | WRT;
    for (i = 0; i < BSL_WORDS; i++)
        dst[i] = BSL_START[i];
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    SYSBSLC = prot;
    __enable_interrupt();

    _printf(0, LCD_SEG_L1_3_0, "%04x", dst[0]);
    display_chars(0, LCD_SEG_L2_4_0, " DONE", SEG_SET);
}

static void bsldump_activate(void)
{
    display_chars(0, LCD_SEG_L1_3_0, " BSL", SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, " COPY", SEG_SET);
}

static void bsldump_deactivate(void)
{
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_bsldump_init(void)
{
    menu_add_debug_entry("BSL", NULL, NULL, &bsldump_num, NULL, NULL, NULL,
                   &bsldump_activate, &bsldump_deactivate);
}

#endif /* CONFIG_MOD_BSLDUMP */
