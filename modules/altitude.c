/**
    modules/altitude.c: altitude module

    Copyright (C) 2017 Ralf Horstmann <ralf@ackstorm.de>

    http://github.com/ra1fh/openchronos-ng-elf

    This file is part of openchronos-ng-elf.

    openchronos-ng-elf is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    openchronos-ng-elf is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
**/

/*
 Relative altimeter.

 Line 1: altitude in metres relative to the point where the altimeter was
         switched on, arrow up = above, arrow down = below.
 Line 2: air pressure, UP/DOWN switch between hPa and mmHg.

 Opening the module from the menu switches the altimeter on (zero point =
 current altitude). Leaving it via STAR / menu keeps it running; on the
 clock screen the arrows blink alternately to show this.

 NUM (long):   switch the altimeter off (no measurements, saves battery).
               Opening the module again switches it on again.

 Absolute altitude would need the current sea level pressure (QNH), which
 changes with the weather by hundreds of metres, so it is not shown.
*/

#include "messagebus.h"
#include "menu.h"

/* drivers */
#include "drivers/display.h"
#include "drivers/ps.h"

#include "altitude.h"

#ifdef CONFIG_MOD_CLOCK
uint8_t clock_is_active(void);
#endif

/* low pass filter on the pressure: p_filtered = filter / 2^FILTER_SHIFT */
#define FILTER_SHIFT 2

static uint8_t altitude_on;         /* measuring (also in the background) */
static uint8_t altitude_active;     /* module screen is shown */
static uint8_t altitude_mmhg;       /* pressure unit: 0 = hPa, 1 = mmHg */
static uint8_t altitude_blink;      /* background indicator state */
static uint8_t filter_valid;
static uint32_t filter;
static int32_t zero_cm;
static int32_t rel_cm;

/* movement: change of the altitude within 10 s (6 values, every 2 s) */
#define TREND_N     6
#define TREND_HOLD  5   /* keep showing it for 10 s after it stopped */
#define TREND_CM    100 /* moving: at least 1 m within 10 s (stairs with
                       landings are often only ~1.5 m per 10 s) */
static int32_t trend_hist[TREND_N];
static uint8_t trend_count;         /* values in trend_hist */
static uint8_t trend_pos;           /* next entry = the oldest one */
static int8_t trend_seen;           /* direction seen in the last check */
static int8_t trend;                /* +1 up, -1 down, 0 none */
static uint8_t trend_hold;

static void trend_update(void)
{
	int32_t diff;
	int8_t dir = 0;

	diff = rel_cm - trend_hist[trend_pos];
	trend_hist[trend_pos] = rel_cm;
	if (++trend_pos == TREND_N)
		trend_pos = 0;
	if (trend_count < TREND_N) {
		trend_count++;
		return;
	}

	if (diff >= TREND_CM)
		dir = 1;
	else if (diff <= -TREND_CM)
		dir = -1;

	if (dir && dir == trend_seen) {
		/* two checks in a row (4 s): a door slam is shorter */
		trend = dir;
		trend_hold = TREND_HOLD;
	} else if (trend_hold && --trend_hold == 0) {
		trend = 0;
	}
	trend_seen = dir;
}

/* altitude in cm for pressure p in Pa (ISA, linear interpolation) */
static int32_t altitude_cm(uint32_t p)
{
	uint16_t i;
	int32_t frac;

	if (p < ALTITUDE_P_LOW)
		p = ALTITUDE_P_LOW;
	if (p > ALTITUDE_P_HIGH - 1)
		p = ALTITUDE_P_HIGH - 1;

	p -= ALTITUDE_P_LOW;
	i = p / ALTITUDE_P_STEP;
	frac = p % ALTITUDE_P_STEP;

	return altitude_table[i] +
		(altitude_table[i + 1] - altitude_table[i]) * frac / (int32_t)ALTITUDE_P_STEP;
}

static void altitude_display(void)
{
	uint32_t m = 0;
	uint32_t p;
	uint8_t up = 0, down = 0;

	if (!altitude_on) {
		/* switched off (long NUM): dashes, NUM switches it on again */
		display_symbol(0, LCD_SYMB_ARROW_UP, SEG_OFF | BLINK_OFF);
		display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_OFF | BLINK_OFF);
		display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
		display_clear(0, 2);
		display_chars(0, LCD_SEG_L2_3_0, "----", SEG_SET);
		return;
	}

	if (rel_cm >= 50) {
		up = 1;
		m = (rel_cm + 50) / 100;
	} else if (rel_cm <= -50) {
		down = 1;
		m = (-rel_cm + 50) / 100;
	}

	display_symbol(0, LCD_SYMB_ARROW_UP, (up ? SEG_ON : SEG_OFF) | BLINK_OFF);
	display_symbol(0, LCD_SYMB_ARROW_DOWN, (down ? SEG_ON : SEG_OFF) | BLINK_OFF);
	_printf(0, LCD_SEG_L1_3_0, "%4u", m);

	display_clear(0, 2);
	if (altitude_on && !ps_ok_get()) {
		display_chars(0, LCD_SEG_L2_4_0, "ERR 0", SEG_SET);
		return;
	}
	if (!filter_valid) {
		/* no measurement yet after switching on */
		_printf(0, LCD_SEG_L2_4_0, "%5u", 0);
		return;
	}

	/* whole hPa or mmHg, rounded */
	p = filter >> FILTER_SHIFT;
	if (altitude_mmhg) {
		/* 1 Pa = 0.00750062 mmHg, in 1/100 mmHg */
		p = p * 3 / 4 + p / 16129;
	}
	_printf(0, LCD_SEG_L2_5_0, "%6u", (p + 50) / 100);
}

static void altitude_event(enum sys_message msg)
{
	uint32_t p = ps_get_pa();
	int32_t alt;

	if (!filter_valid) {
		filter = p << FILTER_SHIFT;
	} else {
		filter = filter - (filter >> FILTER_SHIFT) + p;
	}

	alt = altitude_cm(filter >> FILTER_SHIFT);
	if (!filter_valid) {
		/* first measurement after switching on: zero point */
		zero_cm = alt;
		filter_valid = 1;
	}
	rel_cm = alt - zero_cm;
	trend_update();

	if (altitude_active) {
		altitude_display();
	}
}

#ifdef CONFIG_MOD_CLOCK
/* running in the background: on the clock screen (not in its edit mode,
   not in the menu) blink the arrow of the side of the zero point slowly
   (one second on, one off): up above, down below, both near the zero
   point (within 0.5 m). Moving back towards
   the zero point adds the other arrow blinking fast (hardware blinking of
   the LCD, 2 Hz), near the zero point only the arrow of the movement
   blinks (slowly). */
static void altitude_tick(enum sys_message msg)
{
	int8_t side = 0, move = 0;
	enum display_segstate slow, up, down;

	if (altitude_active || !clock_is_active() || menu_is_active())
		return;

	if (rel_cm >= 50)
		side = 1;
	else if (rel_cm <= -50)
		side = -1;
	move = trend;

	altitude_blink = !altitude_blink;
	slow = (altitude_blink ? SEG_ON : SEG_OFF) | BLINK_OFF;

	if (side == 0) {
		up = (move >= 0) ? slow : SEG_OFF | BLINK_OFF;
		down = (move <= 0) ? slow : SEG_OFF | BLINK_OFF;
	} else {
		enum display_segstate other = (move == -side)
			? SEG_ON | BLINK_ON : SEG_OFF | BLINK_OFF;
		up = (side > 0) ? slow : other;
		down = (side < 0) ? slow : other;
	}
	display_symbol(0, LCD_SYMB_ARROW_UP, up);
	display_symbol(0, LCD_SYMB_ARROW_DOWN, down);
}
#endif

static void altitude_switch_on(void)
{
	altitude_on = 1;
	filter_valid = 0;
	rel_cm = 0;
	trend_count = 0;
	trend_seen = 0;
	trend = 0;
	trend_hold = 0;

	sys_messagebus_register(&altitude_event, SYS_MSG_PS_INT);
#ifdef CONFIG_MOD_CLOCK
	sys_messagebus_register(&altitude_tick, SYS_MSG_RTC_SECOND);
#endif
	ps_start();
}

static void altitude_switch_off(void)
{
	altitude_on = 0;
	filter_valid = 0;
	rel_cm = 0;

	sys_messagebus_unregister_all(&altitude_event);
#ifdef CONFIG_MOD_CLOCK
	sys_messagebus_unregister_all(&altitude_tick);
#endif
	ps_stop();
}

/************************ menu callbacks **********************************/
static void altitude_activated()
{
	altitude_active = 1;

	/* opening the module switches the altimeter on */
	if (!altitude_on)
		altitude_switch_on();

	display_symbol(0, LCD_UNIT_L1_M, SEG_ON);

	altitude_display();
}

static void altitude_deactivated()
{
	altitude_active = 0;

	/* keeps measuring if switched on */
	display_clear(0, 1);
	display_clear(0, 2);
	display_symbol(0, LCD_UNIT_L1_M, SEG_OFF);
	display_symbol(0, LCD_SYMB_ARROW_UP, SEG_OFF | BLINK_OFF);
	display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_OFF | BLINK_OFF);
}

/* NUM: switch on again after long NUM, with a new zero point */
static void num_pressed(void)
{
	if (altitude_on)
		return;

	altitude_switch_on();
	altitude_display();
}

/* long NUM: switch off */
static void num_long_pressed(void)
{
	if (!altitude_on)
		return;

	altitude_switch_off();
	altitude_display();
}

/* UP/DOWN: switch pressure unit */
static void up_down_pressed(void)
{
	altitude_mmhg = !altitude_mmhg;
	altitude_display();
}

/************************ init **********************************/
void mod_altitude_init()
{
	menu_set_icon(menu_add_entry("ALTI",
				                 &up_down_pressed,        /* up         */
				                 &up_down_pressed,        /* down       */
				                 &num_pressed,            /* num        */
				                 NULL,                    /* star long  */
				                 &num_long_pressed,       /* num long   */
				                 NULL,                    /* up + down  */
				                 &altitude_activated,     /* activate   */
				                 &altitude_deactivated), /* deactivate */
	              LCD_UNIT_L1_M, 1);             /* menu icon  */
}
