/**
    modules/sync.c: set the time from the computer over radio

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

/* The USB dongle with TI's access point firmware speaks SimpliciTI; its
   "sync" mode keeps one command from the computer (ChronosTool.py sync) and
   hands it out when the watch asks with a ready-to-receive packet; a
   status packet back confirms it. When
   SYNC is opened: link to the dongle (blocking, up to 30 s), then every
   0.5 s send ready-to-receive and listen 10 ms for a command. SET_WATCH
   sets the time and date (the alarm, temperature and altitude in that
   command are ignored). The radio goes off right after that (DONE), or
   when SYNC is left. See docs/features/radio-time-sync.md.

   Before the time the computer may send a list of events for EVENT (own
   commands, see below), one event per command; every command is
   confirmed with a status packet [3, 0x7E, command, index, result], the
   computer resends until it sees it. While events come the watch asks
   every 0.1 s instead of 0.5 s. END (0x12) from the computer ends a
   session without the time (after an error). After DONE, END or a
   failure the radio is off and # starts a new session. */

#include <string.h>

#include "config.h"
#ifdef CONFIG_MOD_SYNC

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/rtca.h"
#include "drivers/timer.h"
#include "drivers/rflink.h"

#include "bsp.h"
#include "mrfi.h"
#include "nwk_types.h"
#include "nwk_api.h"
#include "simpliciti.h"

#ifdef CONFIG_MOD_EVENT
#include "modules/event.h"

/* own commands of the sync channel for the event list:
   EV_ITEM:   [1] index, [2] day, [3] month, [4..5] year (0: yearly),
              [6] hour, [7] min, [8..12] text, [13] melody
   EV_COMMIT: [1] count, [2..3] list id; all items 0..count-1 must have
              come, count 0 goes back to the built-in list */
#define CMD_EV_ITEM     0x10
#define CMD_EV_COMMIT   0x11
#define ACK_MARK        0x7E    /* in place of the hour of a time status */
#define EV_MAX_RADIO    36
#define FAST_POLL_MS    100

static struct event ev_buf[EV_MAX_RADIO];
static uint8_t ev_got[(EV_MAX_RADIO + 7) / 8];
static uint8_t ev_stored;       /* events of the last commit, NONE: none */
#endif

/* END from the computer: the session is over (also without the time),
   confirmed like the event commands */
#define CMD_END         0x12

#define POLL_MS         500
#define LINK_TRIES      30      /* seconds */
#define IDLE_SEC        60      /* give up without a command */

static uint8_t linked;
static uint8_t done;
static uint8_t idle;

static void show(const char *l1, const char *l2)
{
    display_chars(0, LCD_SEG_L1_3_0, l1, SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, l2, SEG_SET);
}

/* SET_WATCH: [1] hour (bit 7: 24 h), [2] min, [3] sec, [4..5] year,
   [6] month, [7] day */
static void set_watch(void)
{
    uint8_t *d = simpliciti_data;
    uint16_t year = (d[4] << 8) | d[5];

    if ((d[1] & 0x7f) > 23 || d[2] > 59 || d[3] > 59 || d[6] < 1
        || d[6] > 12 || d[7] < 1 || year < 2012 || year > 2099)
        return;

    rtca_stop();
    rtca_time.hour = d[1] & 0x7f;
    rtca_time.min = d[2];
    rtca_time.sec = d[3];
    rtca_time.year = year;
    rtca_time.mon = d[6];
    rtca_time.day = d[7];
    rtca_set_time();
    rtca_set_date();
    done = 1;

    /* confirm with a status packet (time and date as set); the computer
       sees it in the access point's buffer and stops resending */
    d[0] = SYNC_ED_TYPE_STATUS;
    d[1] = rtca_time.hour | 0x80;
    d[2] = rtca_time.min;
    d[3] = rtca_time.sec;
    d[4] = rtca_time.year >> 8;
    d[5] = rtca_time.year & 0xff;
    d[6] = rtca_time.mon;
    d[7] = rtca_time.day;
    memset(d + 8, 0, BM_SYNC_DATA_LENGTH - 8);
    NWK_DELAY(10);
    SMPL_SendOpt(rflink_id, d, BM_SYNC_DATA_LENGTH, SMPL_TXOPTION_NONE);
}

static void ack(uint8_t cmd, uint8_t index, uint8_t result)
{
    uint8_t *d = simpliciti_data;

    memset(d, 0, BM_SYNC_DATA_LENGTH);
    d[0] = SYNC_ED_TYPE_STATUS;
    d[1] = ACK_MARK;
    d[2] = cmd;
    d[3] = index;
    d[4] = result;
    NWK_DELAY(10);
    SMPL_SendOpt(rflink_id, d, BM_SYNC_DATA_LENGTH, SMPL_TXOPTION_NONE);
}

#ifdef CONFIG_MOD_EVENT
static uint8_t fast;

static void ev_item(void)
{
    uint8_t *d = simpliciti_data;
    uint8_t i = d[1];
    struct event *e = &ev_buf[i];

    if (i >= EV_MAX_RADIO || d[3] < 1 || d[3] > 12 || d[2] < 1
        || d[2] > 31 || d[6] > 23 || d[7] > 59) {
        ack(CMD_EV_ITEM, i, 1);
        return;
    }
    e->day = d[2];
    e->mon = d[3];
    e->year = (d[4] << 8) | d[5];
    e->hh = d[6];
    e->mm = d[7];
    memcpy(e->text, d + 8, 5);
    e->text[5] = 0;
    e->melody = d[13];
    ev_got[i >> 3] |= 1 << (i & 7);
    ack(CMD_EV_ITEM, i, 0);
    _printf(0, LCD_SEG_L2_4_0, "EV%3u", i + 1);
}

static void ev_commit(void)
{
    uint8_t *d = simpliciti_data;
    uint8_t n = d[1], i;

    /* a resent commit (the computer missed the confirmation): stored
       already, the received marks are cleared since */
    if (ev_stored == n) {
        ack(CMD_EV_COMMIT, n, 0);
        return;
    }
    for (i = 0; i < n; i++)
        if (i >= EV_MAX_RADIO || !(ev_got[i >> 3] & (1 << (i & 7)))) {
            ack(CMD_EV_COMMIT, n, 1);      /* something is missing */
            return;
        }
    event_store_list(ev_buf, n, (d[2] << 8) | d[3]);
    ev_stored = n;
    memset(ev_got, 0, sizeof(ev_got));
    ack(CMD_EV_COMMIT, n, 0);
    _printf(0, LCD_SEG_L1_3_0, "EV%2u", n);
}
#endif

static void finish(const char *l1, const char *l2);

static void poll(enum sys_message msg)
{
    uint8_t len, r2r[2] = {SYNC_ED_TYPE_R2R, 0xCB};

    if (done || !radio_simpliciti)
        return;
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    SMPL_SendOpt(rflink_id, r2r, 2, SMPL_TXOPTION_NONE);
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_RXON, 0);
    NWK_DELAY(10);
    while (SMPL_Receive(rflink_id, simpliciti_data, &len) == SMPL_SUCCESS) {
        if (!len)
            continue;
        idle = 0;
        switch (simpliciti_data[0]) {
        case SYNC_AP_CMD_SET_WATCH:
            set_watch();
            break;
        case CMD_END:
            ack(CMD_END, 0, 0);
            done = 2;
            break;
#ifdef CONFIG_MOD_EVENT
        case CMD_EV_ITEM:
            ev_item();
            break;
        case CMD_EV_COMMIT:
            ev_commit();
            break;
#endif
        default:
            break;
        }
#ifdef CONFIG_MOD_EVENT
        if (!done && !fast) {
            /* events come: ask more often */
            fast = 1;
            timer0_create_prog_timer(FAST_POLL_MS);
        }
#endif
    }
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);

    /* done: radio off right away, nothing more to wait for */
    if (done)
        finish(NULL, done == 2 ? "  END" : " DONE");
}

static void second(enum sys_message msg)
{
    /* linked, but no command from the computer */
    if (radio_simpliciti && !done && ++idle == IDLE_SEC)
        finish("CMD ", " FAIL");
}

static void radio_off(void)
{
    /* only once per session. The listeners stay registered until SYNC is
       left: radio_off() also runs inside poll() (the message bus copes
       with that since then, but this keeps it simple). */
    if (!radio_simpliciti)
        return;
    timer0_destroy_prog_timer();
    linked = 0;
    rflink_close();
}

static void arcs(uint8_t mode)
{
    display_symbol(0, LCD_ICON_BEEPER1, mode);
    display_symbol(0, LCD_ICON_BEEPER2, mode);
    display_symbol(0, LCD_ICON_BEEPER3, mode);
}

/* end of a session: radio off, the arcs stop blinking; # starts anew */
static void finish(const char *l1, const char *l2)
{
    radio_off();
    arcs(SEG_OFF | BLINK_OFF);
    if (l1)
        display_chars(0, LCD_SEG_L1_3_0, l1, SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, l2, SEG_SET);
}

/* link to the dongle and wait for commands */
static void start(void)
{
    done = 0;
    idle = 0;
#ifdef CONFIG_MOD_EVENT
    fast = 0;
    ev_stored = 0xFF;
    memset(ev_got, 0, sizeof(ev_got));
#endif
    show("SYNC", " LINK");
    arcs(SEG_ON | BLINK_ON);

    linked = rflink_open(LINK_TRIES);
    if (!linked) {
        finish("LINK", " FAIL");
        return;
    }
    show("SYNC", " WAIT");
    timer0_create_prog_timer(POLL_MS);
}

/* #: a new session once the last one is over */
static void num_pressed(void)
{
    if (!radio_simpliciti)
        start();
}

static void sync_activate(void)
{
    sys_messagebus_register(&poll, SYS_MSG_TIMER_PROG);
    sys_messagebus_register(&second, SYS_MSG_RTC_SECOND);
    start();
}

static void sync_deactivate(void)
{
    radio_off();
    sys_messagebus_unregister_all(&poll);
    sys_messagebus_unregister_all(&second);
    arcs(SEG_OFF | BLINK_OFF);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_sync_init(void)
{
    menu_set_icon(menu_add_entry("SYNC", NULL, NULL, &num_pressed, NULL, NULL, NULL,
                                 &sync_activate, &sync_deactivate),
                  LCD_ICON_BEEPER1, 3);
}

#endif /* CONFIG_MOD_SYNC */
