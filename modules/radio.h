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
                   RANGE, CLICK;
   RADIO_SET_WBSL  the protocol of radio flashing (drivers/wbsl.c,
                   ~1 KB): SYNC, RANGE. */
#ifdef CONFIG_MOD_RADIO
#ifdef CONFIG_MOD_RADIO_SMPL
#define RADIO_SET_SMPL
#else
#define RADIO_SET_WBSL
#endif
/* the functions built in (make config) */
#ifdef CONFIG_MOD_RADIO_SYNC
#define RADIO_SYNC              /* time and event list from the computer */
#endif
#ifdef CONFIG_MOD_RADIO_RANGE
#define RADIO_RANGE             /* range test */
#endif
#ifdef CONFIG_MOD_RADIO_PAGE
#define RADIO_PAGE              /* pager: messages from the computer */
#endif
#if defined(CONFIG_MOD_RADIO_KEYS) && defined(RADIO_SET_SMPL)
#define RADIO_KEYS              /* the watch as a key remote for the PC */
#endif
#ifdef CONFIG_MOD_RADIO_JAM
#define RADIO_JAM               /* jammer detector, no dongle needed */
#endif
#if defined(CONFIG_MOD_RADIO_CTRL) && defined(RADIO_SET_WBSL)
#define RADIO_CTRL              /* remote for devices with their own radio */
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
    /* while chosen in the list, the radio off (all may be NULL): */
    void (*show)(void);         /* draw it (after the name in line 2) */
    void (*hide)(void);         /* another one is chosen / RADIO left */
    uint8_t (*idle_num)(void);  /* #: 1 = handled, 0 = start it */
    void (*lnum)(void);         /* long # */
    /* while it runs: long UP / DOWN (UP and DOWN then act on release),
       UP and DOWN pressed together */
    void (*lup)(void);
    void (*ldown)(void);
    void (*updown)(void);
    uint8_t own_radio;          /* 1: no link to the dongle (JAM) */
};

/* the function ended by itself (done, failed): radio off, the arcs off,
   l1 / l2 in the lines (NULL: keep); # starts it again */
void radio_fn_end(const char *l1, const char *l2);

/* arcs ((( as signal bars, 0-3 */
void radio_arcs(uint8_t n);

/* The arcs mean (user's design, 2026-10-27): all three blinking = a
   pager message not read (clock screen); growing one per second, then
   all off = a radio function at work: PAGE from the largest arc, the
   others from the smallest. One step: */
void radio_anim_step(void);
extern uint8_t radio_anim_rev;      /* 1: from the largest (PAGE) */

/* a radio function runs (also a background check, radio_bg) */
uint8_t radio_busy(void);
extern uint8_t radio_bg;

/* a new pager message: show RADIO > PAGE with it and beep (once the menu
   is closed) */
void radio_page_alert(void);

/* open RADIO at the function fn and beep, once the menu is closed */
struct radio_fn;
void radio_alert(const struct radio_fn *fn);

#ifdef RADIO_SYNC
extern const struct radio_fn radio_fn_sync;     /* modules/sync.c */
#endif
#ifdef RADIO_JAM
extern const struct radio_fn radio_fn_jam;      /* modules/jam.c */
void radio_jam_init(void);
#endif
#ifdef RADIO_CTRL
/* quick access of the remote: ✱ + UP or # + DOWN held (from the menu
   code, outside the menu); 1 = it was one, handled */
uint8_t radio_quick_poll(void);
#endif
#ifdef RADIO_PAGE
extern const struct radio_fn radio_fn_page;     /* modules/sync.c */
void radio_page_init(void);
uint8_t radio_page_icon(void);
#endif

#endif
