/**
    modules/weather.c: air pressure and temperature (METEO)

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

/* METEO (module weather): air pressure and temperature, a smaller alternative to the
   altimeter (ALTI). The sensor (BMP085, it measures the temperature before
   every pressure value) runs only while the screen is open, a new value
   every 2 s (openchronos.c starts it, each step is handled on the next
   one-second wake-up); the pressure gets the same low pass filter as the
   altimeter.

   Line 1: temperature in degC with one decimal. On the wrist it reads the
   inside of the watch, warmed by the body, not the air.
   Line 2: pressure in whole hPa or mmHg, UP/DOWN switch the unit.
   "----" until the first value, "ERR" when there is no sensor. */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/ps.h"

/* low pass filter: p_filtered = filter / 2^FILTER_SHIFT */
#define FILTER_SHIFT 2

static uint8_t filter_valid;
static uint8_t mmhg;            /* pressure unit: 0 hPa, 1 mmHg */
static uint32_t filter;

/* temperature in 0.1 degC: "-5.3", "23.5", line 1 */
static void show_temp(int16_t t)
{
    uint16_t a = t < 0 ? -t : t;

    display_char(0, LCD_SEG_L1_3, t < 0 ? '-' : ' ', SEG_SET);
    _printf(0, LCD_SEG_L1_2_1, "%2u", a / 10);
    display_char(0, LCD_SEG_L1_0, '0' + a % 10, SEG_SET);
}

static void weather_show(void)
{
    uint32_t p;

    if (!ps_ok_get()) {
        display_chars(0, LCD_SEG_L1_3_0, " ERR", SEG_SET);
        return;
    }
    if (!filter_valid) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        display_chars(0, LCD_SEG_L2_4_0, " ----", SEG_SET);
        return;
    }
    show_temp(ps_get_temp());

    /* Pa, rounded to hPa; 1 Pa = 0.00750062 mmHg (in 1/100 mmHg) */
    p = filter >> FILTER_SHIFT;
    if (mmhg)
        p = p * 3 / 4 + p / 16129;
    _printf(0, LCD_SEG_L2_4_0, "%5u", (p + 50) / 100);
}

static void weather_event(enum sys_message msg)
{
    uint32_t p = ps_get_pa();

    if (!filter_valid) {
        filter = p << FILTER_SHIFT;
        filter_valid = 1;
    } else {
        filter = filter - (filter >> FILTER_SHIFT) + p;
    }
    weather_show();
}

/* UP/DOWN: switch the pressure unit */
static void up_down_pressed(void)
{
    mmhg = !mmhg;
    weather_show();
}

static void weather_activate(void)
{
    filter_valid = 0;
    sys_messagebus_register(&weather_event, SYS_MSG_PS_INT);
    ps_start();
    display_symbol(0, LCD_SEG_L1_DP0, SEG_ON);
    display_symbol(0, LCD_UNIT_L1_DEGREE, SEG_ON);
    menu_arrows(1);
    weather_show();
}

static void weather_deactivate(void)
{
    sys_messagebus_unregister_all(&weather_event);
    ps_stop();
    display_symbol(0, LCD_SEG_L1_DP0, SEG_OFF);
    display_symbol(0, LCD_UNIT_L1_DEGREE, SEG_OFF);
    menu_arrows(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_weather_init(void)
{
    menu_add_entry("METEO", &up_down_pressed, &up_down_pressed, NULL, NULL,
                   NULL, NULL, &weather_activate, &weather_deactivate);
}
