/**
    modules/radio.h: radio functions with the kit's USB dongle (RADIO)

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

#ifndef __RADIO_MOD_H__
#define __RADIO_MOD_H__

#include <stdint.h>
#include "config.h"

/* All radio functions use one protocol, chosen in make config:
   RADIO_SET_SMPL  TI's SimpliciTI (drivers/rflink.c, ~7 KB): SYNC,
                   RANGE, KEYS;
   RADIO_SET_WBSL  the protocol of radio flashing (drivers/wbsl.c,
                   ~1 KB): RANGE (SYNC follows). */
#ifdef CONFIG_MOD_RADIO
#ifdef CONFIG_MOD_RADIO_SMPL
#define RADIO_SET_SMPL
#else
#define RADIO_SET_WBSL
#endif
/* the functions built in (make config) */
#if defined(CONFIG_MOD_RADIO_SYNC) && defined(RADIO_SET_SMPL)
#define RADIO_SYNC              /* time and event list from the computer */
#endif
#ifdef CONFIG_MOD_RADIO_RANGE
#define RADIO_RANGE             /* range test */
#endif
#if defined(CONFIG_MOD_RADIO_KEYS) && defined(RADIO_SET_SMPL)
#define RADIO_KEYS              /* the watch as a key remote for the PC */
#endif
#endif

/* one function of the RADIO list; NULL: nothing to do */
struct radio_fn {
    const char *name;           /* line 2, up to 5 characters */
    void (*start)(void);        /* the dongle is linked / radio on */
    void (*second)(void);       /* every second while it runs */
    void (*num)(void);          /* buttons while it runs */
    void (*up)(void);
    void (*down)(void);
    void (*stop)(void);         /* before the radio goes off */
};

/* the function ended by itself (done, failed): radio off, the arcs off,
   l1 / l2 in the lines (NULL: keep); # starts it again */
void radio_fn_end(const char *l1, const char *l2);

/* arcs ((( as signal bars, 0-3 */
void radio_arcs(uint8_t n);

#ifdef RADIO_SYNC
extern const struct radio_fn radio_fn_sync;     /* modules/sync.c */
#endif

#endif
