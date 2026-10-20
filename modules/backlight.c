/**
    modules/backlight.c: backlight module

	Copyright (C) 2021 Ralf Horstmann <ralf@ackstorm.de>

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

#include "openchronos.h"
#include "messagebus.h"
#include "menu.h"
#include "drivers/ports.h"

/* seconds the backlight stays on after returning to the clock screen (the
   RTC counts whole seconds, so 1-2 s), and without any button press */
#define BACKLIGHT_LINGER 1
#define BACKLIGHT_IDLE   10

static uint8_t backlight_sec = 0;
static uint8_t backlight_idle_sec = 0;

#ifdef CONFIG_MOD_CLOCK
uint8_t clock_is_active(void);
#endif

/* keep the backlight on anywhere except on the clock screen: in the menu,
   in edit modes and in all other modules (without the clock module: only
   in the menu and edit modes) */
static uint8_t backlight_keep_on(void)
{
#ifdef CONFIG_MOD_CLOCK
	return menu_is_active() || !clock_is_active();
#else
	return menu_is_active();
#endif
}

static void backlight_timer(enum sys_message msg)
{
	/* keep the backlight on until back on the clock screen, then for
	   BACKLIGHT_LINGER more seconds. Switch off anyway if no button was
	   pressed for BACKLIGHT_IDLE seconds. */
	if (backlight_keep_on()) {
		if (++backlight_idle_sec < BACKLIGHT_IDLE) {
			backlight_sec = BACKLIGHT_LINGER + 1;
			return;
		}
		backlight_sec = 1;
	}

	if (--backlight_sec == 0) {
		sys_messagebus_unregister(&backlight_timer, SYS_MSG_RTC_SECOND);
		P2OUT &= ~PORTS_BTN_BL_PIN;
		P2DIR &= ~PORTS_BTN_BL_PIN;
	}
}

/* switch the backlight off now, e.g. an alarm takes it over to blink */
void backlight_off(void)
{
	sys_messagebus_unregister(&backlight_timer, SYS_MSG_RTC_SECOND);
	backlight_sec = 0;
	P2OUT &= ~PORTS_BTN_BL_PIN;
	P2DIR &= ~PORTS_BTN_BL_PIN;
}

/* The BL button itself powers the backlight while it is held (hardware;
   seen while the firmware was busy linking a radio session). On the
   clock screen that is all: light only while held, nothing carried into
   the menu. Elsewhere the firmware keeps it on by driving the pin. */
static void backlight_button(enum sys_message msg)
{
	backlight_idle_sec = 0;

	if (!backlight_keep_on())
		return;
	if (backlight_sec == 0 && ports_button_pressed_peek(PORTS_BTN_BL_PIN, 0)) {
		sys_messagebus_register(&backlight_timer, SYS_MSG_RTC_SECOND);
		P2OUT |= PORTS_BTN_BL_PIN;
		P2DIR |= PORTS_BTN_BL_PIN;
		backlight_sec = 5;
	}
}

void mod_backlight_init()
{
	sys_messagebus_register(&backlight_button, SYS_MSG_BUTTON);
}
