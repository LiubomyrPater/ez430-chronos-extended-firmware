/**
    modules/event.h: event reminders, shared with the SYNC module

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

#ifndef __EVENT_H__
#define __EVENT_H__

#include <stdint.h>

/* one event, the same layout in the built-in table, in flash and in the
   radio packets of SYNC (14 bytes) */
struct event {
    uint8_t day, mon;
    uint16_t year;              /* 0: every year */
    uint8_t hh, mm;
    char text[6];
    uint8_t melody;             /* index in event_melodies, 0: alarm beep */
};

/* list received over radio: store it in flash and use it (count 0: back
   to the built-in list); id keys the done marks of today */
void event_store_list(const struct event *ev, uint8_t count, uint16_t id);

#endif
