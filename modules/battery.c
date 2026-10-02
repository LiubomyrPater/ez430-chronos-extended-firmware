/**
    battery.c: battery voltage display module

    Copyright (C) 2012 Matthew Excell <matt@excellclan.com>
    Copyright (C) 2016 Benjamin Sølberg <benjamin.soelberg@gmail.com>

    http://github.com/BenjaminSoelberg/openchronos-ng-elf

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

#include "messagebus.h"
#include "menu.h"

/* drivers */
#include "drivers/display.h"
#include "drivers/battery.h"

/* line two: 0 = voltage at rest, 1 = voltage under load ("L") */
static uint8_t battery_show_load;
/* line one: 0 = percent, 1 = estimated days until replacement ("d") */
static uint8_t battery_show_days;

#ifndef CONFIG_MOD_BATTERY_LIFE_DAYS
#define CONFIG_MOD_BATTERY_LIFE_DAYS 365
#endif

static void display_battery(void)
{
    /* estimated remaining capacity (CR2032 curve, from the voltage under
       load), as percent or as days until replacement */
    uint8_t percent = battery_percent(battery_capacity_voltage());

    if (battery_show_days) {
        display_symbol(0, LCD_SYMB_PERCENT, SEG_OFF);
        _printf(0, LCD_SEG_L1_3_1, "%3u",
                (uint32_t)percent * CONFIG_MOD_BATTERY_LIFE_DAYS / 100);
        display_char(0, LCD_SEG_L1_0, 'D', SEG_SET);   /* drawn as "d" */
    } else {
        display_symbol(0, LCD_SYMB_PERCENT, SEG_ON);
        display_char(0, LCD_SEG_L1_3, ' ', SEG_SET);
        _printf(0, LCD_SEG_L1_2_0, "%3u", percent);
    }

#ifdef CONFIG_MOD_BATTERY_SHOW_VOLTAGE
    /* display battery voltage in line two (x.xx V) */
    if (battery_show_load) {
        display_char(0, LCD_SEG_L2_4, 'L', SEG_SET);
        _printf(0, LCD_SEG_L2_3_0, "%4u", battery_info.load_voltage);
    } else {
        display_char(0, LCD_SEG_L2_4, ' ', SEG_SET);
        _printf(0, LCD_SEG_L2_3_0, "%4u", battery_info.voltage);
    }
#endif
}

/* NUM: switch line two between voltage under load and at rest */
static void num_pressed(void)
{
    battery_show_load = !battery_show_load;
    display_battery();
}

/* UP/DOWN: switch line one between percent and days */
static void up_down_pressed(void)
{
    battery_show_days = !battery_show_days;
    display_battery();
}

static void battery_event(enum sys_message event)
{
    display_battery();
}

static void battery_activate(void)
{
    battery_show_load = 1;
    battery_show_days = 0;

    /* display static symbols and dashes while measuring (about 1.2 s) */
#ifdef CONFIG_MOD_BATTERY_SHOW_VOLTAGE
    display_symbol(0, LCD_SEG_L2_DP,    SEG_ON);
    display_chars(0, LCD_SEG_L2_3_0, "----", SEG_SET);
#endif
    display_symbol(0, LCD_SYMB_BATTERY, SEG_ON);
    display_chars(0, LCD_SEG_L1_2_0, "---", SEG_SET);

    /* measure under load (the backlight flashes briefly), then at rest
       (average of 4, about 1 s) */
    battery_load_measurement();
    battery_measurement();

    sys_messagebus_register(&battery_event, SYS_MSG_BATT);

    /* arrows: UP/DOWN switch between percent and days */
    display_symbol(0, LCD_SYMB_ARROW_UP, SEG_ON);
    display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_ON);

    /* refresh display */
    display_battery();
}

static void battery_deactivate(void)
{
    sys_messagebus_unregister_all(&battery_event);

    /* cleanup screen */
    display_clear(0, 1);
#ifdef CONFIG_MOD_BATTERY_SHOW_VOLTAGE
    display_clear(0, 2);
#endif

    /* clear static symbols */
#ifdef CONFIG_MOD_BATTERY_SHOW_VOLTAGE
    display_symbol(0, LCD_SEG_L2_DP, SEG_OFF);
#endif
    display_symbol(0, LCD_SYMB_PERCENT, SEG_OFF);
    display_symbol(0, LCD_SYMB_BATTERY, SEG_OFF);
    display_symbol(0, LCD_SYMB_ARROW_UP, SEG_OFF);
    display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_OFF);
}

void mod_battery_init(void)
{
    menu_add_entry("BATT",
                   &up_down_pressed,
                   &up_down_pressed,
                   &num_pressed,
                   NULL,
                   NULL,
                   NULL,
                   &battery_activate,
                   &battery_deactivate);
}
