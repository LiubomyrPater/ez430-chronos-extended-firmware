/**
    modules/sync.c: time and event list from the computer over radio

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

/* SYNC in the RADIO list (modules/radio.c): ChronosTool.py sync sends the
   time and, before it, optionally a list of events for EVENT. The
   commands are the same bytes on both protocols (see below), only the
   way they come differs. The time comes last: once it is set the session
   is over (DONE), the radio goes off and # starts a new session. See
   docs/features/radio-time-sync.md.

   SimpliciTI: the dongle's "sync" mode keeps one command from the
   computer and hands it out when the watch asks with a ready-to-receive
   packet (every 0.5 s, 0.1 s once commands come); a status packet back
   confirms it: [3, hour | 0x80, ...] the time as set, [3, 0x7E, command,
   index, result] the others; the computer resends until it sees it. END
   from the computer ends a session without the time (after an error).

   Radio flashing protocol (WBSL, drivers/wbsl.c): the watch looks for the
   dongle every second; the computer sends one session with the number of
   commands, then the commands as numbered packets, each acknowledged by
   the watch from the radio interrupt. A command it cannot take is not
   acknowledged: the dongle repeats it, gives up after ~2 s and the
   computer reports it; the watch shows FAIL. */

#include <string.h>

#include "config.h"
#include "modules/radio.h"
#ifdef RADIO_SYNC

#include "messagebus.h"

#include "drivers/display.h"
#include "drivers/rtca.h"

#ifdef RADIO_SET_SMPL
#include "drivers/timer.h"
#include "drivers/rflink.h"
#include "bsp.h"
#include "mrfi.h"
#include "nwk_types.h"
#include "nwk_api.h"
#include "simpliciti.h"
#else
#include "drivers/wbsl.h"
#endif

/* commands, [0] is the command:
   SET_WATCH: [1] hour (bit 7: 24 h), [2] min, [3] sec, [4..5] year,
              [6] month, [7] day (TI's sync command, alarm etc. ignored)
   EV_ITEM:   [1] index, [2] day, [3] month, [4..5] year (0: yearly),
              [6] hour, [7] min, [8..12] text, [13] melody
   EV_COMMIT: [1] count, [2..3] list id; all items 0..count-1 must have
              come, count 0 goes back to the built-in list
   END:       the session is over without the time (SimpliciTI) */
#define CMD_SET_WATCH   0x03
#define CMD_EV_ITEM     0x10
#define CMD_EV_COMMIT   0x11
#define CMD_END         0x12

#define IDLE_SEC        60      /* give up without a command */

static volatile uint8_t done;   /* 1: time set, 2: END, 3: failed */
static uint8_t idle;

/* ------------------------- commands (shared) ------------------------ */

/* 1 = the time is set */
static uint8_t set_time(const uint8_t *d)
{
    uint16_t year = (d[4] << 8) | d[5];

    if ((d[1] & 0x7f) > 23 || d[2] > 59 || d[3] > 59 || d[6] < 1
        || d[6] > 12 || d[7] < 1 || year < 2012 || year > 2099)
        return 0;

    rtca_stop();
    rtca_time.hour = d[1] & 0x7f;
    rtca_time.min = d[2];
    rtca_time.sec = d[3];
    rtca_time.year = year;
    rtca_time.mon = d[6];
    rtca_time.day = d[7];
    rtca_set_time();
    rtca_set_date();
    return 1;
}

#ifdef CONFIG_MOD_EVENT
#include "modules/event.h"

#define EV_MAX_RADIO    36

static struct event ev_buf[EV_MAX_RADIO];
static uint8_t ev_got[(EV_MAX_RADIO + 7) / 8];
static uint8_t ev_stored;       /* events of the last commit, 0xFF: none */

/* 0 = taken, 1 = not */
static uint8_t ev_item(const uint8_t *d)
{
    uint8_t i = d[1];
    struct event *e = &ev_buf[i];

    if (i >= EV_MAX_RADIO || d[3] < 1 || d[3] > 12 || d[2] < 1
        || d[2] > 31 || d[6] > 23 || d[7] > 59)
        return 1;
    e->day = d[2];
    e->mon = d[3];
    e->year = (d[4] << 8) | d[5];
    e->hh = d[6];
    e->mm = d[7];
    memcpy(e->text, d + 8, 5);
    e->text[5] = 0;
    e->melody = d[13];
    ev_got[i >> 3] |= 1 << (i & 7);
    _printf(0, LCD_SEG_L2_4_0, "EV%3u", i + 1);
    return 0;
}

/* 0 = stored, 1 = items missing */
static uint8_t ev_commit(const uint8_t *d)
{
    uint8_t n = d[1], i;

    /* a resent commit (the computer missed the confirmation): stored
       already, the received marks are cleared since */
    if (ev_stored == n)
        return 0;
    for (i = 0; i < n; i++)
        if (i >= EV_MAX_RADIO || !(ev_got[i >> 3] & (1 << (i & 7))))
            return 1;
    event_store_list(ev_buf, n, (d[2] << 8) | d[3]);
    ev_stored = n;
    memset(ev_got, 0, sizeof(ev_got));
    _printf(0, LCD_SEG_L1_3_0, "EV%2u", n);
    return 0;
}
#endif

static void reset(void)
{
    done = 0;
    idle = 0;
#ifdef CONFIG_MOD_EVENT
    ev_stored = 0xFF;
    memset(ev_got, 0, sizeof(ev_got));
#endif
}

/* ---------------------------- SimpliciTI ---------------------------- */

#ifdef RADIO_SET_SMPL

#define POLL_MS         500
#define FAST_POLL_MS    100
#define ACK_MARK        0x7E    /* in place of the hour of a time status */

static uint8_t fast;

static void send_status(void)
{
    NWK_DELAY(10);
    SMPL_SendOpt(rflink_id, simpliciti_data, BM_SYNC_DATA_LENGTH,
                 SMPL_TXOPTION_NONE);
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
    send_status();
}

/* confirm the time with a status packet (time and date as set) */
static void ack_time(void)
{
    uint8_t *d = simpliciti_data;

    memset(d, 0, BM_SYNC_DATA_LENGTH);
    d[0] = SYNC_ED_TYPE_STATUS;
    d[1] = rtca_time.hour | 0x80;
    d[2] = rtca_time.min;
    d[3] = rtca_time.sec;
    d[4] = rtca_time.year >> 8;
    d[5] = rtca_time.year & 0xff;
    d[6] = rtca_time.mon;
    d[7] = rtca_time.day;
    send_status();
}

static void poll(enum sys_message msg)
{
    uint8_t len, *d = simpliciti_data;
    uint8_t r2r[2] = {SYNC_ED_TYPE_R2R, 0xCB};

    if (done || !radio_simpliciti)
        return;
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    SMPL_SendOpt(rflink_id, r2r, 2, SMPL_TXOPTION_NONE);
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_RXON, 0);
    NWK_DELAY(10);
    while (SMPL_Receive(rflink_id, d, &len) == SMPL_SUCCESS) {
        if (!len)
            continue;
        idle = 0;
        switch (d[0]) {
        case CMD_SET_WATCH:
            if (set_time(d)) {
                done = 1;
                ack_time();
            }
            break;
        case CMD_END:
            ack(CMD_END, 0, 0);
            done = 2;
            break;
#ifdef CONFIG_MOD_EVENT
        case CMD_EV_ITEM:
            ack(CMD_EV_ITEM, d[1], ev_item(d));
            break;
        case CMD_EV_COMMIT:
            ack(CMD_EV_COMMIT, d[1], ev_commit(d));
            break;
#endif
        default:
            break;
        }
        if (!done && !fast) {
            /* commands come: ask more often */
            fast = 1;
            timer0_create_prog_timer(FAST_POLL_MS);
        }
    }
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);

    /* done: radio off right away, nothing more to wait for */
    if (done)
        radio_fn_end(NULL, done == 2 ? "  END" : " DONE");
}

static void sync_start(void)
{
    reset();
    fast = 0;
    display_chars(0, LCD_SEG_L1_3_0, "WAIT", SEG_SET);
    display_symbol(0, LCD_ICON_BEEPER1, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER2, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER3, SEG_ON | BLINK_ON);
    sys_messagebus_register(&poll, SYS_MSG_TIMER_PROG);
    timer0_create_prog_timer(POLL_MS);
}

static void sync_second(void)
{
    /* linked, but no command from the computer */
    if (!done && ++idle == IDLE_SEC)
        radio_fn_end("CMD ", " FAIL");
}

static void sync_stop(void)
{
    timer0_destroy_prog_timer();
    sys_messagebus_unregister_all(&poll);
}

/* ------------------------------ WBSL -------------------------------- */

#else /* RADIO_SET_WBSL */

static volatile uint8_t ws_found;   /* the dongle answered */
static volatile uint8_t ws_heard;   /* a packet in this second */
static uint16_t ws_next;            /* number of the next command */

/* one command; 0 = taken */
static uint8_t command(const uint8_t *d)
{
    switch (d[0]) {
    case CMD_SET_WATCH:
        return !set_time(d);
#ifdef CONFIG_MOD_EVENT
    case CMD_EV_ITEM:
        return ev_item(d);
    case CMD_EV_COMMIT:
        return ev_commit(d);
#endif
    default:
        return 1;
    }
}

/* from the radio interrupt, for every packet for the watch:
   [0] length, [1] watch, [2] dongle, [3..4] number, [5] burst type,
   [6..] the command; the header is 5 long (seen on the watch) */
static void ws_packet(uint8_t r)
{
    uint16_t num;

    /* the answer to a discovery: [3] = 1; the header has the count low
       byte there, which the computer keeps from 1; a data packet the
       number high byte, 0 here */
    if (r == 1 && wbsl_is_answer()) {
        ws_found = 1;
        ws_heard = 1;
        return;
    }
    if (!ws_found || wbsl_buf[2] != wbsl_dongle || done)
        return;
    ws_heard = 1;
    if (r != 1) {
        wbsl_ack(0, ws_next);
        return;
    }
    if (wbsl_buf[0] < 6) {          /* header: [3..4] number of commands */
        ws_next = 0;
        wbsl_ack(1, 0x7FFF);
        display_chars(0, LCD_SEG_L1_3_0, "RECV", SEG_SET);
        return;
    }
    num = (uint16_t)wbsl_buf[3] << 8 | wbsl_buf[4];
    if (num != ws_next) {           /* a repeat: the ack got lost */
        wbsl_ack(1, ws_next - 1);
        return;
    }
    if (command(wbsl_buf + 6)) {
        wbsl_ack(0, num);           /* the dongle repeats, then gives up */
        done = 3;
        return;
    }
    wbsl_ack(1, num);
    ws_next++;
    if (wbsl_buf[6] == CMD_SET_WATCH)
        done = 1;                   /* the time comes last */
}

static void sync_start(void)
{
    reset();
    ws_found = 0;
    ws_heard = 0;
    display_chars(0, LCD_SEG_L1_3_0, "WAIT", SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, " FIND", SEG_SET);
    display_symbol(0, LCD_ICON_BEEPER1, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER2, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER3, SEG_ON | BLINK_ON);
    wbsl_listen(&ws_packet);
    wbsl_discover();
}

static void sync_second(void)
{
    if (done == 1) {
        radio_fn_end(NULL, " DONE");
        return;
    }
    if (done == 3) {
        radio_fn_end(NULL, " FAIL");
        return;
    }
    if (ws_heard) {
        ws_heard = 0;
        idle = 0;
        return;
    }
    if (++idle == IDLE_SEC) {
        radio_fn_end("CMD ", " FAIL");
        return;
    }
    /* a quiet second: not found yet, or the session was over before all
       came (the computer starts a new one): look for the dongle */
    wbsl_discover();
}

#define sync_stop NULL

#endif /* RADIO_SET_WBSL */

const struct radio_fn radio_fn_sync = {
    "SYNC", &sync_start, &sync_second, NULL, NULL, NULL, sync_stop
};

#endif /* RADIO_SYNC */
