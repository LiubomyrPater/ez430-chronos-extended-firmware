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
#if defined(RADIO_SYNC) || defined(RADIO_PAGE)

#include "messagebus.h"
#include "menu.h"
#include "drivers/buzzer.h"

#include "drivers/display.h"
#include "drivers/rtca.h"
#include "drivers/timer.h"

#ifdef RADIO_SET_SMPL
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
   END:       the session is over without the time (SimpliciTI)
   TEXT:      [1] offset, [2] total length (up to PAGE_MAX), [3..18] up
              to 16 characters of an INFO message, in order; offset 0
              starts a new message, a session may hold several
   NOP:       nothing (pads a WBSL session that would have 1 packet:
              a header count with low byte 1 reads as a discovery answer) */
#define CMD_SET_WATCH   0x03
#define CMD_EV_ITEM     0x10
#define CMD_EV_COMMIT   0x11
#define CMD_END         0x12
#define CMD_TEXT        0x13
#define CMD_NOP         0x14

#define IDLE_SEC        60      /* SYNC: give up without a command */
#define IDLE_PAGE       5       /* INFO: nothing for the watch */
#define IDLE_AFTER      2       /* INFO: quiet after messages: done */

/* 1: time set, 2: END, 3: failed */
static volatile uint8_t done;
static uint8_t idle;
static uint8_t paging;          /* the session is INFO's, not SYNC's */
static uint8_t quiet;           /* background check: nothing shown */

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
    if (!quiet)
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
    if (!quiet)
        _printf(0, LCD_SEG_L1_3_0, "EV%2u", n);
    return 0;
}
#endif

/* ------------------------------ INFO ------------------------------- */

/* INFO (RADIO_PAGE): the watch asks "anything for me?"; whoever has news
   answers: the computer through the dongle (ChronosTool.py info) or a
   device with its own 868 MHz radio. Each sends its messages ("BOIL E4",
   "PUMP OK"), then keeps quiet until it has news again; within one check
   the watch asks again until nobody answers. The watch keeps the last
   INFO_KEEP messages; # deletes the one shown (read). No list of devices
   on the watch: the device's name is in its text. */

#ifdef RADIO_PAGE
#define PAGE_MAX        32
#define INFO_KEEP       3       /* messages kept (user) */
#define PAGE_EVERY      5       /* minutes between background checks */
#define SCROLL_TICKS    7       /* 20 Hz ticks per character */

static char box[INFO_KEEP][PAGE_MAX + 1];   /* oldest first */
static uint8_t box_n;
static char rx[PAGE_MAX];       /* a message coming */
static uint8_t rx_have;
static uint8_t got_n;           /* messages in this check */
static uint8_t view_pos, view_tick, viewing;
static note page_beep[6] = {0x1931, 0x1900, 0x1931, 0x1900, 0x1931, 0x000F};

void clock_icons_changed(void);

static void box_add(void)
{
    uint8_t i;

    /* the same text again in this check: a repeat (SimpliciTI, the
       confirmation got lost) */
    if (got_n && box_n && !memcmp(box[box_n - 1], rx, rx_have)
        && !box[box_n - 1][rx_have])
        return;
    if (box_n == INFO_KEEP) {       /* full: the oldest goes */
        for (i = 1; i < INFO_KEEP; i++)
            memcpy(box[i - 1], box[i], PAGE_MAX + 1);
        box_n--;
    }
    memcpy(box[box_n], rx, rx_have);
    box[box_n][rx_have] = 0;
    box_n++;
    got_n++;
    clock_icons_changed();
}

/* 0 = taken */
static uint8_t page_text(const uint8_t *d)
{
    uint8_t off = d[1], tot = d[2], n;

    if (!tot || tot > PAGE_MAX || off >= tot)
        return 1;
    if (!off)
        rx_have = 0;                /* a new message */
    if (off < rx_have)
        return 0;                   /* a repeat (the ack got lost) */
    if (off != rx_have)
        return 1;
    n = tot - off;
    if (n > 16)
        n = 16;
    memcpy(rx + off, d + 3, n);
    rx_have = off + n;
    if (rx_have == tot)
        box_add();
    return 0;
}

/* line 2: five characters of the oldest message from view_pos on */
static void view_draw(void)
{
    char w[6];
    uint8_t i, k, len = strlen(box[0]);

    for (i = 0; i < 5; i++) {
        k = view_pos + i;
        w[i] = k < len ? box[0][k] : ' ';
    }
    w[5] = 0;
    display_chars(0, LCD_SEG_L2_4_0, w, SEG_SET);
}

static void view_scroll(enum sys_message m)
{
    if (++view_tick < SCROLL_TICKS)
        return;
    view_tick = 0;
    if (++view_pos > strlen(box[0]))    /* one blank window between rounds */
        view_pos = 0;
    view_draw();
}

static void page_hide(void)
{
    if (!viewing)
        return;
    viewing = 0;
    sys_messagebus_unregister_all(&view_scroll);
    stop_timer0_20hz();
}

/* INFO chosen in RADIO: line 1 the number of messages (---- none), line 2
   the oldest, scrolling when longer than 5 characters */
static void page_show(void)
{
    page_hide();
    if (!box_n) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        return;                     /* line 2 keeps "INFO" */
    }
    _printf(0, LCD_SEG_L1_3_0, "%4u", box_n);
    view_pos = 0;
    view_tick = 0;
    view_draw();
    if (strlen(box[0]) > 5) {
        viewing = 1;
        sys_messagebus_register(&view_scroll, SYS_MSG_TIMER_20HZ);
        start_timer0_20hz();
    }
}

/* #: the message shown is read and deleted; none: check now (0) */
static uint8_t page_idle_num(void)
{
    uint8_t i;

    if (!box_n)
        return 0;
    for (i = 1; i < box_n; i++)
        memcpy(box[i - 1], box[i], PAGE_MAX + 1);
    box_n--;
    buzzer_off();
    if (!box_n)
        display_chars(0, LCD_SEG_L2_4_0, "INFO", SEG_SET);
    page_show();
    clock_icons_changed();
    return 1;
}

/* an INFO check from the menu is over: the messages, or NONE */
static void page_end(void)
{
    uint8_t n = got_n;

    radio_fn_end(NULL, NULL);
    page_show();
    if (n)
        buzzer_play_light(page_beep);
    else
        display_chars(0, LCD_SEG_L1_3_0, "NONE", SEG_SET);
}
#endif /* RADIO_PAGE */

static void reset(void)
{
    done = 0;
    idle = 0;
#ifdef RADIO_PAGE
    got_n = 0;
    rx_have = 0;
#endif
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
#ifdef RADIO_PAGE
        case CMD_TEXT:
            ack(CMD_TEXT, d[1], page_text(d));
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
#ifdef RADIO_PAGE
    if (done && paging) {           /* END after the messages */
        page_end();
        return;
    }
#endif
    if (done)
        radio_fn_end(NULL, done == 2 ? "  END" : " DONE");
}

static void sync_start(void)
{
    reset();
    fast = 0;
    display_chars(0, LCD_SEG_L1_3_0, "WAIT", SEG_SET);
    radio_anim_step();
    sys_messagebus_register(&poll, SYS_MSG_TIMER_PROG);
    timer0_create_prog_timer(POLL_MS);
}

static void sync_second(void)
{
    /* linked, but no command from the computer */
    if (done)
        return;
    radio_anim_step();
#ifdef RADIO_PAGE
    if (paging) {
        if (++idle == IDLE_PAGE * 2)
            page_end();
        return;
    }
#endif
    if (++idle == IDLE_SEC)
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
static uint16_t ws_total;           /* commands in this session */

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
#ifdef RADIO_PAGE
    case CMD_TEXT:
        return page_text(d);
#endif
    case CMD_NOP:
        return 0;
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
        ws_total = wbsl_buf[3] | (uint16_t)wbsl_buf[4] << 8;
        ws_next = 0;
        wbsl_ack(1, 0x7FFF);
        if (!quiet)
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
    /* INFO: this one has sent all; others may follow (the next quiet
       second asks again) */
    if (paging && ws_next == ws_total)
        ws_found = 0;
}

static void sync_start(void)
{
    reset();
    ws_found = 0;
    ws_heard = 0;
    display_chars(0, LCD_SEG_L1_3_0, "WAIT", SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, " FIND", SEG_SET);
    radio_anim_step();
    wbsl_listen(&ws_packet);
    wbsl_discover();
}

static void sync_second(void)
{
#ifdef RADIO_PAGE
    if (paging && (done || idle >= (got_n ? IDLE_AFTER : IDLE_PAGE))) {
        page_end();
        return;
    }
#endif
    if (done == 1) {
        radio_fn_end(NULL, " DONE");
        return;
    }
    if (done == 3) {
        radio_fn_end(NULL, " FAIL");
        return;
    }
    radio_anim_step();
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

#ifdef RADIO_SYNC
static void sync_fn_start(void)
{
    paging = 0;
    sync_start();
}

const struct radio_fn radio_fn_sync = {
    "SYNC", &sync_fn_start, &sync_second, NULL, NULL, NULL, sync_stop
};
#endif

#ifdef RADIO_PAGE
static void page_start(void)
{
    page_hide();
    paging = 1;
    sync_start();
}

/* ------------------------ background check -------------------------- */

#ifdef RADIO_SET_WBSL

#define BG_QUIET        3       /* seconds without a packet: over */

uint8_t radio_bg;
static uint8_t bg_on, bg_min;        /* off after a reset or flashing (user) */

static void bg_second(enum sys_message m);

static void bg_end(void)
{
    sys_messagebus_unregister_all(&bg_second);
    wbsl_close();
    quiet = 0;
    radio_bg = 0;
    if (got_n)
        radio_page_alert();
}

static void bg_second(enum sys_message m)
{
    if (done) {
        bg_end();
        return;
    }
    if (ws_heard) {
        ws_heard = 0;
        idle = 0;
        return;
    }
    if (++idle >= BG_QUIET) {
        bg_end();
        return;
    }
    wbsl_discover();                /* another one with news? */
}

/* every PAGE_EVERY minutes: one discovery, ~0.1 s listening; a session
   only when someone answers (has news) */
static void bg_minute(enum sys_message m)
{
    if (!bg_on || ++bg_min < PAGE_EVERY)
        return;
    bg_min = 0;
    if (radio_busy() || !wbsl_open())
        return;
    wbsl_discover();
    if (wbsl_receive(100) != 1 || !wbsl_is_answer()) {
        wbsl_close();
        return;
    }
    radio_bg = 1;
    quiet = 1;
    paging = 1;
    reset();
    ws_found = 1;
    ws_heard = 1;
    wbsl_listen(&ws_packet);
    sys_messagebus_register(&bg_second, SYS_MSG_RTC_SECOND);
}

/* long #: background check on / off */
static void page_lnum(void)
{
    bg_on = !bg_on;
    bg_min = 0;
    display_chars(0, LCD_SEG_L1_3_0, bg_on ? " ON " : " OFF", SEG_SET);
    clock_icons_changed();
}

void radio_page_init(void)
{
    sys_messagebus_register(&bg_minute, SYS_MSG_RTC_MINUTE);
}

#define PAGE_LNUM &page_lnum
#define BG_ON bg_on
#else
uint8_t radio_bg;

void radio_page_init(void)
{
}

#define PAGE_LNUM NULL
#define BG_ON 0
#endif /* RADIO_SET_WBSL */

/* the clock's arcs: 2 messages kept (blinking), 1 the background check
   is on (growing), 0 off */
uint8_t radio_page_icon(void)
{
    return box_n ? 2 : BG_ON;
}

const struct radio_fn radio_fn_page = {
    "INFO", &page_start, &sync_second, NULL, NULL, NULL, sync_stop,
    &page_show, &page_hide, &page_idle_num, PAGE_LNUM
};
#endif /* RADIO_PAGE */

#endif /* RADIO_SYNC || RADIO_PAGE */
