/**
    modules/event.c: event reminders (scheduler)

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

/* Events come from a text file, turned into events_table.h at build time
   by tools/make_events.py. With SYNC the computer can also send a new list
   over radio (RADIO > SYNC, ChronosTool.py sync events.txt): it is kept in a flash
   segment of its own and used instead of the built-in one, until a
   firmware with a different built-in list is flashed. Otherwise only the
   "done" marks of today are written (info segment B), so a yearly event
   comes back next year by itself.

   Every minute: an event of today at this time (or snoozed to it) that is
   not done rings; CONFIG_MOD_EVENT_ADVANCE days before, at its time, a
   short beep. The EVENT entry is shown for the reminder (not while the
   menu or an edit mode is open, then it waits), afterwards the module
   shown before comes back. */

#include <string.h>

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/rtca.h"
#include "drivers/buzzer.h"

#include "event.h"
#include "modules/radio.h"

#include "events_table.h"

#ifdef RADIO_SYNC
/* list received over radio (modules/sync.c): one main flash segment */
#define RADIO_MAX   36
#define STORE_MAGIC 0x4552      /* "ER" */
struct event_store {
    uint16_t magic;
    uint16_t built_id;          /* EVENT_TABLE_ID when it was received */
    uint16_t id;                /* of this list, for the done marks */
    uint8_t count;
    uint8_t pad;
    struct event ev[RADIO_MAX];
};
_Static_assert(sizeof(struct event_store) == 512, "one flash segment");
static const struct event_store ev_store __attribute__((aligned(512))) = {
    0xFFFF
};
#define EV_MAX      (EVENT_COUNT > RADIO_MAX ? EVENT_COUNT : RADIO_MAX)
#else
#define EV_MAX      EVENT_COUNT
#endif

/* the list in use: built-in or received */
static const struct event *events = event_table;
static uint8_t ev_count = EVENT_COUNT;
static uint16_t table_id = EVENT_TABLE_ID;

#ifndef CONFIG_MOD_EVENT_ADVANCE
#define CONFIG_MOD_EVENT_ADVANCE 0
#endif
#define ADVANCE     CONFIG_MOD_EVENT_ADVANCE

#define RING_SEC    30
#define SNOOZE_MIN  60
#define NO_SNOOZE   0xFFFF
#define NONE        0xFF
#define PAST        0xFFFF
#define DONE_BYTES  ((EV_MAX + 7) / 8 + 1)

/* "done" marks of today in info flash segment B (C: alarms, D: level) */
#define SAVE_ADDR   ((volatile uint16_t *)0x1900)
#define SAVE_DONE   ((volatile uint8_t *)0x1906)
#define SAVE_MAGIC  0x4556      /* "EV" */

void clock_icons_changed(void);

static struct menu *event_menu;
static struct menu *ring_prev;  /* module shown before the reminder */
static uint8_t ring = NONE;     /* event ringing now */
static uint8_t ring_adv;        /* advance reminder: no snooze, no done */
static uint8_t ring_sec;
static uint8_t pending = NONE;  /* waits for the menu to close */
static uint8_t pending_adv;
static uint8_t cur = NONE;      /* event shown in the list */
static uint8_t confirm;         /* clear asked with long NUM, seconds */
static uint8_t heart;

static uint16_t today;          /* day number of done[] and snooze[] */
static uint8_t done[DONE_BYTES];
static uint16_t snooze[EV_MAX ? EV_MAX : 1];    /* minute of day */

static note beep[4] = {0x3234, 0x1900, 0x3234, 0x000F};    /* as alarms */
static note adv_beep[2] = {0x1931, 0x000F};

/******************************* dates ************************************/

/* days since 1.1.2000 (good until 2099) */
static uint16_t day_number(uint16_t y, uint8_t m, uint8_t d)
{
    static const uint16_t before[12] = {
        0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
    };
    uint16_t n = (y - 2000) * 365 + (y - 2000 + 3) / 4 + before[m - 1] + d - 1;

    if (m > 2 && !(y & 3))
        n++;
    return n;
}

/* days from today to the next day of event i (0: today), PAST if gone */
static uint16_t ev_days(uint8_t i)
{
    const struct event *e = &events[i];
    uint16_t y = e->year ? e->year : rtca_time.year;
    uint16_t n;

    for (;;) {
        if (!(e->mon == 2 && e->day == 29 && (y & 3))) {
            n = day_number(y, e->mon, e->day);
            if (n >= today)
                return n - today;
        }
        if (e->year || y > rtca_time.year + 8)
            return PAST;
        y++;
    }
}

static uint8_t is_done(uint8_t i)
{
    return done[i >> 3] & (1 << (i & 7));
}

static void done_save(void)
{
    volatile uint16_t *p = SAVE_ADDR;
    uint8_t i;

    __disable_interrupt();
    FCTL3 = FWKEY;
    FCTL4 = FWKEY;
    FCTL1 = FWKEY | ERASE;
    *p = 0;                         /* dummy write erases the segment */
    FCTL1 = FWKEY | WRT;
    p[1] = table_id;
    p[2] = today;
    for (i = 0; i < DONE_BYTES; i++)
        SAVE_DONE[i] = done[i];
    p[0] = SAVE_MAGIC;              /* last: valid only when complete */
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    __enable_interrupt();
}

/* clear_event: erase segment B, all events of today are open again */
static void clear_event(void)
{
    volatile uint16_t *p = SAVE_ADDR;

    __disable_interrupt();
    FCTL3 = FWKEY;
    FCTL4 = FWKEY;
    FCTL1 = FWKEY | ERASE;
    *p = 0;                         /* dummy write erases the segment */
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    __enable_interrupt();

    memset(done, 0, sizeof(done));
}

/* a new day (or the time was set): forget snoozes, done marks only from
   the flash record of that day */
static void check_day(void)
{
    uint16_t n = day_number(rtca_time.year, rtca_time.mon, rtca_time.day);
    uint8_t i;

    if (n == today)
        return;
    today = n;
    for (i = 0; i < ev_count; i++)
        snooze[i] = NO_SNOOZE;
    memset(done, 0, sizeof(done));
    if (SAVE_ADDR[0] == SAVE_MAGIC && SAVE_ADDR[1] == table_id
        && SAVE_ADDR[2] == today) {
        for (i = 0; i < DONE_BYTES; i++)
            done[i] = SAVE_DONE[i];
    }
}

/* 1: an event of today is open, 2: an event in the next ADVANCE days */
static uint8_t heart_state(void)
{
    uint8_t i, h = 0;
    uint16_t d;

    for (i = 0; i < ev_count; i++) {
        d = ev_days(i);
        if (d == 0 && !is_done(i))
            return 1;
        if (d && d <= ADVANCE)
            h = 2;
    }
    return h;
}

/* for the clock screens */
uint8_t event_heart(void)
{
    check_day();
    heart = heart_state();
    return heart;
}

static void update_heart(void)
{
    uint8_t h = heart_state();

    if (h != heart) {
        heart = h;
        clock_icons_changed();
    }
}

/******************************* list *************************************/

/* time order of the next days of the events */
static uint32_t ev_key(uint8_t i)
{
    uint16_t d = ev_days(i);

    if (d == PAST)
        return 0xFFFFFFFF;
    return (uint32_t)d * 1440 + events[i].hh * 60 + events[i].mm;
}

/* next (fwd) or previous event in time order, wraps around; from NONE:
   the first one. NONE if there is none. */
static uint8_t step(uint8_t from, uint8_t fwd)
{
    uint32_t kf = from == NONE ? 0 : ev_key(from);
    uint32_t k, kb = 0, kw = 0;
    uint8_t i, best = NONE, wrap = NONE;

    for (i = 0; i < ev_count; i++) {
        k = ev_key(i);
        if (k == 0xFFFFFFFF)
            continue;
        if (fwd) {
            uint8_t after = from == NONE || k > kf || (k == kf && i > from);
            if (after && (best == NONE || k < kb)) {
                best = i;
                kb = k;
            }
            if (wrap == NONE || k < kw) {
                wrap = i;
                kw = k;
            }
        } else {
            uint8_t before = k < kf || (k == kf && i < from);
            if (before && (best == NONE || k >= kb)) {
                best = i;
                kb = k;
            }
            if (wrap == NONE || k >= kw) {
                wrap = i;
                kw = k;
            }
        }
    }
    return best != NONE ? best : wrap;
}

/* line 1: DD.MM, line 2: the text */
static void show_event(uint8_t i, uint8_t blink_date, uint8_t blink_text)
{
    char buf[6] = "     ";
    uint8_t n;

    for (n = 0; n < 5 && events[i].text[n]; n++)
        buf[n] = events[i].text[n];

    _printf(0, LCD_SEG_L1_3_2, "%02u", events[i].day);
    _printf(0, LCD_SEG_L1_1_0, "%02u", events[i].mon);
    display_symbol(0, LCD_SEG_L1_DP1, SEG_ON);
    display_chars(0, LCD_SEG_L2_4_0, buf, SEG_SET);

    display_chars(0, LCD_SEG_L1_3_0, NULL, blink_date ? BLINK_ON : BLINK_OFF);
    display_chars(0, LCD_SEG_L2_4_0, NULL, blink_text ? BLINK_ON : BLINK_OFF);
}

/* heart in the list, only for events of today: on = still to come,
   blinking = its time has passed but it is not done (snoozed or missed),
   off = done (and for the events of other days) */
static void show_list_heart(void)
{
    enum display_segstate st = SEG_OFF | BLINK_OFF;
    uint16_t now = rtca_time.hour * 60 + rtca_time.min;

    if (cur != NONE && ev_days(cur) == 0 && !is_done(cur)) {
        if (events[cur].hh * 60 + events[cur].mm > now)
            st = SEG_ON | BLINK_OFF;
        else
            st = SEG_ON | BLINK_ON;
    }
    display_symbol(0, LCD_ICON_HEART, st);
}

static void show_list(void)
{
    if (cur == NONE || ev_key(cur) == 0xFFFFFFFF)
        cur = step(NONE, 1);
    if (cur == NONE) {
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        display_chars(0, LCD_SEG_L2_4_0, " NONE", SEG_SET);
        display_chars(0, LCD_SEG_L2_4_0, NULL, BLINK_OFF);
        display_symbol(0, LCD_ICON_HEART, SEG_OFF | BLINK_OFF);
        menu_arrows(0);
        return;
    }
    show_event(cur, 0, 0);
    show_list_heart();
    menu_arrows(step(cur, 1) != cur);
}

/******************************* ringing **********************************/

static void ring_play(void)
{
    const note *n = beep;

    if (ring_adv)
        n = adv_beep;
    else if (event_melodies[events[ring].melody])
        n = event_melodies[events[ring].melody];
    buzzer_play_light((note *)n);
}

static void ring_start(void)
{
    if (menu_is_active())
        return;                     /* again next second */

    confirm = 0;
    ring = pending;
    ring_adv = pending_adv;
    pending = NONE;
    ring_sec = 0;
    cur = ring;

    ring_prev = menu_current();
    if (ring_prev == event_menu) {
        display_symbol(0, LCD_ICON_HEART, SEG_OFF | BLINK_OFF);
        show_event(ring, ring_adv, !ring_adv);
    }
    else
        menu_switch_to(event_menu); /* shows the reminder */
    ring_play();
}

/* end of a reminder: snooze or done; back = show the module from before */
static void ring_end(uint8_t snooze_it, uint8_t back)
{
    uint8_t i = ring;
    uint16_t at;

    buzzer_off();
    ring = NONE;
    if (!ring_adv) {
        if (snooze_it) {
            at = rtca_time.hour * 60 + rtca_time.min + SNOOZE_MIN;
            snooze[i] = at < 1440 ? at : NO_SNOOZE;
        } else {
            done[i >> 3] |= 1 << (i & 7);
            done_save();
        }
    }
    update_heart();

    if (!back)
        return;
    if (ring_prev && ring_prev != event_menu)
        menu_switch_to(ring_prev);
    else
        show_list();
}

/* every second: a waiting reminder, the ringing one; every minute: check
   the events */
static void event_tick(enum sys_message msg)
{
    uint16_t now, d;
    uint8_t i, at;

    if (confirm && ++confirm > 10) {
        confirm = 0;                /* no answer: cancel */
        show_list();
    }
    if (ring != NONE) {
        if (++ring_sec >= RING_SEC)
            ring_end(1, 1);
        else if (!ring_adv && !is_buzzer_playing())
            ring_play();            /* beep again, or repeat the melody */
        return;
    }
    if (pending != NONE) {
        ring_start();
        return;
    }
    if (!(msg & SYS_MSG_RTC_MINUTE))
        return;

    check_day();
    update_heart();
    if (menu_current() == event_menu && !menu_is_active())
        show_list_heart();

    now = rtca_time.hour * 60 + rtca_time.min;
    for (i = 0; i < ev_count; i++) {
        d = ev_days(i);
        at = events[i].hh == rtca_time.hour && events[i].mm == rtca_time.min;
        if (d == 0 && !is_done(i) && (at || snooze[i] == now)) {
            pending_adv = 0;
        } else if (ADVANCE && d == ADVANCE && at) {
            pending_adv = 1;
        } else {
            continue;
        }
        pending = i;
        ring_start();
        return;
    }
}

/******************************* menu *************************************/

/* long NUM: ask to clear the "done" marks of today (segment B) */
static void num_long_pressed(void)
{
    if (ring != NONE)
        return;
    confirm = 1;
    menu_arrows(0);
    display_symbol(0, LCD_ICON_HEART, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_SEG_L1_DP1, SEG_OFF);
    display_chars(0, LCD_SEG_L1_3_0, "  ? ", SEG_SET);
    display_chars(0, LCD_SEG_L1_3_0, NULL, BLINK_OFF);
    display_chars(0, LCD_SEG_L2_4_0, "CLEAR", SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, NULL, BLINK_ON);
}

/* any button but NUM while asking: cancel */
static uint8_t cancel_confirm(void)
{
    if (!confirm)
        return 0;
    confirm = 0;
    show_list();
    return 1;
}

/* DOWN: snooze the reminder, or the next event */
static void down_pressed(void)
{
    if (cancel_confirm())
        return;
    if (ring != NONE) {
        ring_end(1, 1);
        return;
    }
    cur = step(cur, 1);
    show_list();
}

/* UP: snooze the reminder, or the previous event */
static void up_pressed(void)
{
    if (cancel_confirm())
        return;
    if (ring != NONE) {
        ring_end(1, 1);
        return;
    }
    cur = step(cur, 0);
    show_list();
}

/* NUM: the reminder (or the event of today shown) is done; confirms
   the clear after long NUM */
static void num_pressed(void)
{
    if (confirm) {
        confirm = 0;
        clear_event();
        update_heart();
        buzzer_play(adv_beep);
        show_list();
        return;
    }
    if (ring != NONE) {
        ring_end(0, 1);
        return;
    }
    if (cur != NONE && ev_days(cur) == 0 && !is_done(cur)) {
        done[cur >> 3] |= 1 << (cur & 7);
        done_save();
        update_heart();
        show_list_heart();
        buzzer_play(adv_beep);
    }
}

static void event_activate(void)
{
    check_day();
    if (ring != NONE) {
        display_symbol(0, LCD_ICON_HEART, SEG_OFF | BLINK_OFF);
        show_event(ring, ring_adv, !ring_adv);
    } else {
        cur = NONE;                 /* open at the nearest event */
        show_list();
    }
}

static void event_deactivate(void)
{
    confirm = 0;
    /* left during a reminder (STAR): snooze it */
    if (ring != NONE)
        ring_end(1, 0);
    display_chars(0, LCD_SEG_L1_3_0, NULL, BLINK_OFF);
    display_chars(0, LCD_SEG_L2_4_0, NULL, BLINK_OFF);
    display_symbol(0, LCD_SEG_L1_DP1, SEG_OFF);
    display_symbol(0, LCD_ICON_HEART, SEG_OFF | BLINK_OFF);
    display_clear(0, 1);
    display_clear(0, 2);
    menu_arrows(0);
}

#ifdef RADIO_SYNC
/* the stored list, read through a pointer the compiler cannot follow:
   ev_store is const with a known initializer */
static const struct event_store *store(void)
{
    const struct event_store *p = &ev_store;

    __asm__("" : "+r"(p));
    return p;
}

/* use the received list if there is one for this firmware */
static void load_list(void)
{
    const struct event_store *st = store();

    events = event_table;
    ev_count = EVENT_COUNT;
    table_id = EVENT_TABLE_ID;
    if (st->magic == STORE_MAGIC && st->built_id == EVENT_TABLE_ID
        && st->count <= RADIO_MAX) {
        events = st->ev;
        ev_count = st->count;
        table_id = st->id;
    }
}

/* store a list received over radio (count 0: back to the built-in list)
   and start using it */
void event_store_list(const struct event *ev, uint8_t count, uint16_t id)
{
    volatile uint16_t *dst = (volatile uint16_t *)store();
    const uint16_t *src = (const uint16_t *)ev;
    uint16_t i, words = (count * sizeof(struct event)) / 2;

    if (count > RADIO_MAX)
        return;
    if (ring != NONE)
        ring_end(1, 0);
    pending = NONE;
    cur = NONE;

    __disable_interrupt();
    FCTL3 = FWKEY;
    FCTL1 = FWKEY | ERASE;
    *dst = 0;                       /* dummy write erases the segment */
    if (count) {
        FCTL1 = FWKEY | WRT;
        dst[1] = EVENT_TABLE_ID;
        dst[2] = id;
        dst[3] = count;
        for (i = 0; i < words; i++)
            dst[4 + i] = src[i];
        dst[0] = STORE_MAGIC;       /* last: valid only when complete */
    }
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    __enable_interrupt();

    load_list();
    today = 0;                      /* done marks and snoozes anew */
    check_day();
    update_heart();
}
#endif

void mod_event_init(void)
{
#ifdef RADIO_SYNC
    load_list();
#endif
    check_day();
    heart = heart_state();
    clock_icons_changed();

    sys_messagebus_register(&event_tick,
                            SYS_MSG_RTC_SECOND | SYS_MSG_RTC_MINUTE);
    event_menu = menu_add_entry("EVENT",
                                &up_pressed,
                                &down_pressed,
                                &num_pressed,
                                NULL,
                                &num_long_pressed,
                                NULL,
                                &event_activate,
                                &event_deactivate);
    menu_set_icon(event_menu, LCD_ICON_HEART, 1);
}
