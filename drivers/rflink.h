/**
    drivers/rflink.h: link to the kit's USB dongle over SimpliciTI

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

#ifndef __RFLINK_H__
#define __RFLINK_H__

#include <stdint.h>
#include "config.h"
#include "modules/radio.h"

/* SimpliciTI is built in for the SimpliciTI set of radio functions */
#ifdef RADIO_SET_SMPL
#define USE_SIMPLICITI
/* TI's stack is not part of every copy of this firmware (TI's licence) */
#if defined(__has_include)
#if !__has_include("simpliciti.h")
#error "SimpliciTI is not in simpliciti/: see docs/simpliciti.md, or choose the radio flashing protocol in make config"
#endif
#endif
#endif

/* set while the radio belongs to SimpliciTI (radio ISR forwarded) */
extern uint8_t radio_simpliciti;

/* link id of the connection to the access point (the dongle) */
extern uint8_t rflink_id;

/* RSSI in dBm of the last frame the stack handed out (also ping replies) */
extern int8_t nwk_last_rssi;

/* Start the stack and link to the access point: blocking, one try per
   second for up to `tries` seconds. 1 = linked; 0 = no link, the radio
   is off again. */
uint8_t rflink_open(uint8_t tries);

/* radio off (powered down as at boot), Timer1 back to the buzzer; does
   nothing when it is off already */
void rflink_close(void);

#endif
