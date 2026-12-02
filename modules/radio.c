/**
    modules/radio.c: radio functions with the kit's USB dongle (RADIO)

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

/* RADIO: one menu entry with its own list of radio functions with the
   kit's USB dongle, all over one protocol chosen in make config
   (modules/radio.h): TI's SimpliciTI or the protocol of radio flashing
   (WBSL). Line 2 shows the function, UP/DOWN choose it (DOWN = next), #
   starts it, it runs until it is done, ✱ (back to the clock) or 10
   minutes without a button press (radio off, " OFF"). The radio is on
   only while a function runs. The computer side is
   "python3 contrib/ChronosTool.py <function>", the protocol taken from
   config.h.

   SimpliciTI: # links to the dongle first (LINK, up to 30 s, FAIL).
   WBSL: the watch looks for the dongle with a discovery packet, the
   dongle then sends on its own (drivers/wbsl.c).

   SYNC: time and event list from the computer, modules/sync.c.

   RANGE, range test: every second line 1 the RSSI in dBm ("----": none),
   line 2 the seconds with an answer of the last 10 in percent, arcs (((
   3 from -60 dBm, 2 from -75 dBm, 1 below, none when lost; three seconds
   without an answer beep once. # counts the percentage anew.
     SimpliciTI: the watch pings the dongle (its stack answers by itself)
     and reports [0x03, sequence, RSSI, percent] to the computer.
     WBSL: the dongle sends a small packet ~9 times a second, the watch
     acknowledges each; after a second without one it looks for the
     dongle again (the computer starts a new session).

   CLICK, was KEYS (SimpliciTI only: over WBSL the computer cannot see data from the
   watch): the watch as a key remote. UP, DOWN and # send [0x02, key,
   sequence, 0], the computer presses keys (default Page Up, Page Down,
   F5); line 1 shows the button sent last. */

#include "config.h"
#include "modules/radio.h"
#ifdef CONFIG_MOD_RADIO

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/buzzer.h"

#ifdef RADIO_SET_SMPL
#include "drivers/rflink.h"
#include "bsp.h"
#include "mrfi.h"
#include "nwk_types.h"
#include "nwk_api.h"
/* the ping itself: SMPL_Ping() would need the stack's EXTENDED_API */
#include "nwk_ping.h"
#else
#include "drivers/wbsl.h"
#endif

#define LINK_TRIES      30          /* seconds */
#define RUN_MAX_SEC     600         /* radio off after 10 minutes idle */

static uint8_t sel;                 /* function in the list */
static uint8_t running;
static uint16_t run_sec;            /* seconds since the last button */

static void show_list(const char *l1);
/* the list (UP/DOWN choose, # enters) or inside one function: there
   UP/DOWN are its own and never switch to another one (user); ✱ leaves
   to the clock, RADIO opens at the list again */
static uint8_t entered;
static uint8_t enter_at_open;       /* radio_activate(): enter at once */
static struct menu *radio_menu;
void clock_icons_changed(void);
static void radio_second_cb(enum sys_message msg);

uint8_t radio_anim_rev;
static uint8_t anim_n;

void radio_anim_step(void)
{
    uint8_t n = anim_n = (anim_n + 1) & 3;

    if (radio_anim_rev) {
        display_symbol(0, LCD_ICON_BEEPER3, (n >= 1 ? SEG_ON : SEG_OFF) | BLINK_OFF);
        display_symbol(0, LCD_ICON_BEEPER2, (n >= 2 ? SEG_ON : SEG_OFF) | BLINK_OFF);
        display_symbol(0, LCD_ICON_BEEPER1, (n >= 3 ? SEG_ON : SEG_OFF) | BLINK_OFF);
    } else {
        radio_arcs(n);
    }
}

void radio_arcs(uint8_t n)
{
    display_symbol(0, LCD_ICON_BEEPER1, (n >= 1 ? SEG_ON : SEG_OFF) | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER2, (n >= 2 ? SEG_ON : SEG_OFF) | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER3, (n >= 3 ? SEG_ON : SEG_OFF) | BLINK_OFF);
}

/* ------------------------------ link ------------------------------- */

#ifdef RADIO_SET_SMPL
static uint8_t link_open(void)
{
    uint8_t ok;

    show_list("LINK");
    anim_n = 0;
    radio_anim_step();              /* rflink_open() steps every second */
    ok = rflink_open(LINK_TRIES);
    radio_arcs(0);
    return ok;
}

#define link_close rflink_close
#else
#define link_open wbsl_open
#define link_close wbsl_close
#endif

#ifdef RADIO_RANGE
/* dBm in line 1: " -75", "-102", "  10" (RSSI, transmit power) */
static void show_rssi(int8_t rssi)
{
    uint8_t a = -rssi;

    if (rssi >= 0) {
        _printf(0, LCD_SEG_L1_3_0, "%4u", rssi);
    } else if (a >= 100) {
        display_char(0, LCD_SEG_L1_3, '-', SEG_SET);
        _printf(0, LCD_SEG_L1_2_0, "%3u", a);
    } else {
        display_char(0, LCD_SEG_L1_3, ' ', SEG_SET);
        display_char(0, LCD_SEG_L1_2, '-', SEG_SET);
        _printf(0, LCD_SEG_L1_1_0, "%2u", a);
    }
}

#endif

#ifdef RADIO_RANGE

/* ------------------------------ RANGE ------------------------------ */

#define RANGE_WINDOW    10          /* seconds for the percentage */
#define RANGE_LOST      3           /* missed in a row: link lost */

static uint16_t range_hist;         /* bit set = answered, newest bit 0 */
static uint8_t range_count;         /* seconds in range_hist, max WINDOW */
static uint8_t range_missed;        /* missed in a row */
static note range_lost_beep[4] = {0x1931, 0x1900, 0x1931, 0x000F};

static uint8_t range_percent(void)
{
    uint8_t i, n = 0;

    for (i = 0; i < range_count; i++)
        n += (range_hist >> i) & 1;
    return range_count ? (uint16_t)n * 100 / range_count : 0;
}

static void range_num(void)
{
    range_hist = 0;
    range_count = 0;
    range_missed = 0;
    display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    display_clear(0, 2);
}

/* one second of the range test: the display; returns the percentage */
static uint8_t range_tick(uint8_t ok, int8_t rssi)
{
    uint8_t pct;

    range_hist = (range_hist << 1) | ok;
    if (range_count < RANGE_WINDOW)
        range_count++;
    pct = range_percent();

    if (ok) {
        range_missed = 0;
        show_rssi(rssi);
        radio_arcs(rssi >= -60 ? 3 : rssi >= -75 ? 2 : 1);
    } else {
        if (++range_missed == RANGE_LOST)
            buzzer_play(range_lost_beep);
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        radio_arcs(0);
    }
    display_clear(0, 2);
    _printf(0, LCD_SEG_L2_2_0, "%3u", pct);
    return pct;
}

#ifdef RADIO_SET_SMPL

#define RANGE_REPORT    0x03        /* report type in the data mode */

static uint8_t range_seq;

static void range_start(void)
{
    range_num();
    radio_arcs(0);
}

static void range_second(void)
{
    uint8_t ok, pct, report[4];
    int8_t rssi = nwk_last_rssi;

    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    ok = nwk_ping(rflink_id) == SMPL_SUCCESS;
    if (ok)
        rssi = nwk_last_rssi;
    pct = range_tick(ok, rssi);

    /* the report for the computer, also when the ping got no answer */
    report[0] = RANGE_REPORT;
    report[1] = ++range_seq;
    report[2] = ok ? (uint8_t)rssi : 0x80;
    report[3] = pct;
    SMPL_SendOpt(rflink_id, report, sizeof(report), SMPL_TXOPTION_NONE);
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);
}

#else /* RADIO_SET_WBSL */

static volatile uint8_t wr_found;   /* the dongle answered once */
static volatile uint8_t wr_got;     /* a new packet in this second */
static volatile int8_t wr_rssi;
static uint16_t wr_last;            /* number of the last packet */

/* from the radio interrupt, for every packet for the watch */
static void wr_packet(uint8_t r)
{
    uint16_t num;

    /* the answer to the discovery; later answers (a new session of the
       same dongle) need no care, its header follows */
    if (!wr_found) {
        if (r == 1 && wbsl_is_answer())
            wr_found = 1;
        return;
    }
    if (wbsl_buf[2] != wbsl_dongle)
        return;
    if (r != 1) {
        wbsl_ack(0, wr_last + 1);
        return;
    }
    if (wbsl_buf[0] < 6) {          /* header (5 long): number of packets */
        wr_last = 0xFFFF;
        wbsl_ack(1, 0x7FFF);
        return;
    }
    num = (uint16_t)wbsl_buf[3] << 8 | wbsl_buf[4];
    wbsl_ack(1, num);
    wr_rssi = wbsl_rssi();
    if (num != wr_last) {           /* not a repeat */
        wr_last = num;
        wr_got = 1;
    }
}

static void range_start(void)
{
    range_num();
    radio_arcs(0);
    display_chars(0, LCD_SEG_L2_4_0, " FIND", SEG_SET);
    wr_found = 0;
    wr_got = 0;
    wbsl_listen(&wr_packet);
    wbsl_discover();
}

static void range_second(void)
{
    uint8_t ok = wr_got;

    wr_got = 0;
    if (!wr_found) {
        radio_anim_step();
        wbsl_discover();
        return;
    }
    range_tick(ok, wr_rssi);
    /* a second without a packet: the session may be over (the script
       starts the next one) or the dongle gave up, look for it again; a
       new session is found before the beep after RANGE_LOST seconds */
    if (range_missed)
        wbsl_discover();
}

#endif /* RADIO_SET_WBSL */

static const struct radio_fn radio_fn_range = {
    "RANGE", &range_start, &range_second, &range_num, NULL, NULL, NULL
};

#endif /* RADIO_RANGE */

/* ------------------------------ CLICK ------------------------------ */

#ifdef RADIO_KEYS

#define KEY_REPORT      0x02        /* as TI's PPt mode */
#define KEY_NUM         0x20
#define KEY_UP          0x30
#define KEY_DOWN        0x40

static uint8_t key_seq;

static void keys_send(uint8_t key, const char *label)
{
    uint8_t p[4] = {KEY_REPORT, 0, 0, 0};

    p[1] = key;
    p[2] = ++key_seq;
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    SMPL_SendOpt(rflink_id, p, sizeof(p), SMPL_TXOPTION_NONE);
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);
    display_chars(0, LCD_SEG_L1_3_0, label, SEG_SET);
}

static void keys_start(void)
{
    key_seq = 0;
    display_chars(0, LCD_SEG_L1_3_0, "    ", SEG_SET);
    radio_anim_step();
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);
}

static void keys_num(void)
{
    keys_send(KEY_NUM, " NUM");
}

static void keys_up(void)
{
    keys_send(KEY_UP, " UP ");
}

static void keys_down(void)
{
    keys_send(KEY_DOWN, "DOWN");
}

static const struct radio_fn radio_fn_keys = {
    "CLICK", &keys_start, &radio_anim_step, &keys_num, &keys_up, &keys_down,
    NULL
};

#endif /* RADIO_KEYS */

/* ------------------------------ CTRL ------------------------------- */

#ifdef RADIO_CTRL

/* Remote for devices with their own 868 MHz radio (the settings of
   drivers/wbsl.c). No list of devices or commands: UP and DOWN send a
   key, the devices that hear it act and answer. Which ones hear it is
   chosen by the transmit power, three levels shown by the arcs (1-3):
   long UP / DOWN change it, it starts at the lowest when CTRL is entered
   (only the device next to the watch). A key is sent again until a
   device answers (OK, a short beep) or 2 s have passed (FAIL, a low
   beep).

   UP and DOWN together send a third key (on release).

   Quick access on the clock screen, at full power (e.g. a gate): hold ✱
   and press UP, or hold # and press DOWN, or hold UP and DOWN together
   for a second (the third key); the key goes again and again while UP /
   DOWN are held, until a device answers.

   Packets: watch -> all [6, 0x00, 0xAD, 0x20, key, sequence, level],
   key 0x30 UP / 0x40 DOWN / 0x50 both, level 0..2; device -> watch [4, 0xAD, its
   address, 0x21, sequence]. */

#include "drivers/wdt.h"
#include "drivers/ports.h"

#define CTRL_CMD        0x20
#define CTRL_ACK        0x21
#define CTRL_UP         0x30
#define CTRL_DOWN       0x40
#define CTRL_BOTH       0x50
#define BTN_UPDOWN      (PORTS_BTN_UP | PORTS_BTN_DOWN)
#define CTRL_TRY_MS     2000
#define QUICK_MAX_MS    10000
#define CTRL_SLOT_MS    50          /* send, then listen this long */

/* three levels (user): -30, 0, +12 dBm (CC430 at 868 MHz, TI's table) */
static const uint8_t levels[] = {0x03, 0x8D, 0xC0};
#define LEVELS (sizeof(levels) / sizeof(levels[0]))

static uint8_t ctrl_level, ctrl_seq;
static note ok_beep[2] = {0x2C64, 0x000F};
static note fail_beep[4] = {0x1931, 0x1900, 0x1931, 0x000F};

/* send a key at a level until a device answers: for 2 s, or while the
   button pin is held (quick access); 1 = answered */
static uint8_t ctrl_send(uint8_t key, uint8_t level, uint8_t hold_pin)
{
    uint8_t p[7] = {6, 0x00, 0xAD, CTRL_CMD, 0, 0, 0};
    uint16_t t;
    uint8_t ok = 0;

    if (!wbsl_open())
        return 0;
    wbsl_power(levels[level]);
    p[4] = key;
    p[5] = ++ctrl_seq;
    p[6] = level;
    for (t = 0; ; t += CTRL_SLOT_MS) {
        wbsl_send(p, sizeof(p));
        if (wbsl_receive(CTRL_SLOT_MS) == 1 && wbsl_buf[3] == CTRL_ACK
            && wbsl_buf[4] == ctrl_seq) {
            ok = 1;
            break;
        }
        wdt_poll();
        if (hold_pin ? !(P2IN & hold_pin) || t >= QUICK_MAX_MS
                     : t >= CTRL_TRY_MS)
            break;
    }
    wbsl_close();
    buzzer_play_light(ok ? ok_beep : fail_beep);
    return ok;
}

/* the level as arcs: 1, 2 or 3 */
static void ctrl_show_level(void)
{
    radio_arcs(ctrl_level + 1);
}

static void ctrl_start(void)
{
    wbsl_close();                   /* on only while a key goes */
    ctrl_level = 0;
    ctrl_show_level();
}

static void ctrl_key(uint8_t key, const char *l2)
{
    display_chars(0, LCD_SEG_L2_4_0, l2, SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0,
                  ctrl_send(key, ctrl_level, 0) ? "   OK" : " FAIL", SEG_SET);
}

/* UP and DOWN were held together in this press */
static uint8_t chord_both(void)
{
    return (ports_chord_mask & BTN_UPDOWN) == BTN_UPDOWN;
}

/* UP or DOWN released: alone its own key; after both together the third
   key, once the other one is up as well */
static void ctrl_release(uint8_t key, const char *l2, uint8_t other)
{
    if (!chord_both()) {
        ctrl_key(key, l2);
        return;
    }
    if (!(P2IN & other))
        ctrl_key(CTRL_BOTH, " BOTH");
}

static void ctrl_up(void)
{
    ctrl_release(CTRL_UP, "  UP ", PORTS_BTN_DOWN);
}

static void ctrl_down(void)
{
    ctrl_release(CTRL_DOWN, " DOWN", PORTS_BTN_UP);
}

/* pressed together within one 20 Hz tick: the menu reports it as one
   press and nothing on release, so wait for the release here */
static void ctrl_updown(void)
{
    while (P2IN & BTN_UPDOWN)
        wdt_poll();
    ctrl_key(CTRL_BOTH, " BOTH");
}

static void ctrl_lup(void)
{
    if (chord_both())
        return;
    if (ctrl_level < LEVELS - 1)
        ctrl_level++;
    ctrl_show_level();
}

static void ctrl_ldown(void)
{
    if (chord_both())
        return;
    if (ctrl_level)
        ctrl_level--;
    ctrl_show_level();
}

static const struct radio_fn radio_fn_ctrl = {
    "CTRL", &ctrl_start, NULL, NULL, &ctrl_up, &ctrl_down, NULL,
    NULL, NULL, NULL, NULL, &ctrl_lup, &ctrl_ldown, &ctrl_updown
};

uint8_t radio_quick_poll(void)
{
    uint8_t held = P2IN, key, pin;

    if ((held & BTN_UPDOWN) == BTN_UPDOWN) {
        /* UP and DOWN held together for a long press: the third key */
        if (!ports_button_pressed_peek(PORTS_BTN_LUP, 1)
            && !ports_button_pressed_peek(PORTS_BTN_LDOWN, 1))
            return 0;
        key = CTRL_BOTH;
        pin = BTN_UPDOWN;
    } else if ((held & (PORTS_BTN_STAR | PORTS_BTN_UP))
               == (PORTS_BTN_STAR | PORTS_BTN_UP)) {
        key = CTRL_UP;
        pin = PORTS_BTN_UP;
    } else if ((held & (PORTS_BTN_NUM | PORTS_BTN_DOWN))
               == (PORTS_BTN_NUM | PORTS_BTN_DOWN)) {
        key = CTRL_DOWN;
        pin = PORTS_BTN_DOWN;
    } else {
        return 0;
    }
    if (!radio_busy()) {
        radio_arcs(LEVELS);         /* full power while it goes */
        ctrl_send(key, LEVELS - 1, pin);
        clock_icons_changed();      /* the arcs back as they were */
    }
    ports_buttons_swallow();
    return 1;
}

#endif /* RADIO_CTRL */

/* ------------------------------ list ------------------------------- */

#if !defined(RADIO_SYNC) && !defined(RADIO_RANGE) && !defined(RADIO_KEYS) \
    && !defined(RADIO_PAGE) && !defined(RADIO_CTRL) && !defined(RADIO_JAM)
#error "RADIO without any function: switch one on in make config"
#endif

static const struct radio_fn *const fns[] = {
#ifdef RADIO_SYNC
    &radio_fn_sync,
#endif
#ifdef RADIO_PAGE
    &radio_fn_page,
#endif
#ifdef RADIO_RANGE
    &radio_fn_range,
#endif
#ifdef RADIO_KEYS
    &radio_fn_keys,
#endif
#ifdef RADIO_CTRL
    &radio_fn_ctrl,
#endif
#ifdef RADIO_JAM
    &radio_fn_jam,
#endif
};
#define FN_COUNT (sizeof(fns) / sizeof(fns[0]))


static void show_list(const char *l1)
{
    display_chars(0, LCD_SEG_L1_3_0, l1, SEG_SET);
    display_clear(0, 2);
    display_chars(0, LCD_SEG_L2_4_0, fns[sel]->name, SEG_SET);
}

/* the chosen function, the radio off: its name and what it shows */
static void show_idle(void)
{
    show_list("    ");
    if (fns[sel]->show)
        fns[sel]->show();
}

static void hide(void)
{
    if (fns[sel]->hide)
        fns[sel]->hide();
}

uint8_t radio_bg;

uint8_t radio_busy(void)
{
    return running || radio_bg;
}

static void updown_cb(void)
{
    run_sec = 0;
    if (entered && running && fns[sel]->updown)
        fns[sel]->updown();
}

static void lup_cb(void)
{
    run_sec = 0;
    if (running && fns[sel]->lup)
        fns[sel]->lup();
}

static void ldown_cb(void)
{
    run_sec = 0;
    if (running && fns[sel]->ldown)
        fns[sel]->ldown();
}

/* the function stops: radio off (not a background check's) */
static void stop(void)
{
    if (!running)
        return;
    menu_set_long_updown(radio_menu, NULL, NULL);
    sys_messagebus_unregister_all(&radio_second_cb);
    running = 0;
    if (fns[sel]->stop)
        fns[sel]->stop();
    link_close();
}

void radio_fn_end(const char *l1, const char *l2)
{
    stop();
    radio_arcs(0);
    if (l1)
        display_chars(0, LCD_SEG_L1_3_0, l1, SEG_SET);
    if (l2)
        display_chars(0, LCD_SEG_L2_4_0, l2, SEG_SET);
}

static void radio_second_cb(enum sys_message msg)
{
    if (++run_sec >= RUN_MAX_SEC) {
        radio_fn_end(" OFF", NULL);
        return;
    }
    if (fns[sel]->second)
        fns[sel]->second();
}

/* the list (UP/DOWN choose, # enters) or inside one function: there
   UP/DOWN are its own and never switch to another one (user); ✱ leaves
   to the clock, RADIO opens at the list again */

static void enter(void)
{
    entered = 1;
    menu_arrows(0);
    show_idle();
}

static void num_pressed(void)
{
    run_sec = 0;
    if (!entered) {
        enter();
        if (fns[sel]->show)
            return;                 /* INFO: its messages first */
    }
    if (running) {
        if (fns[sel]->num)
            fns[sel]->num();
        return;
    }
    if (radio_bg) {
        display_chars(0, LCD_SEG_L1_3_0, "BUSY", SEG_SET);
        return;
    }
    if (fns[sel]->idle_num && fns[sel]->idle_num())
        return;
    hide();
    anim_n = 0;
#ifdef RADIO_PAGE
    radio_anim_rev = fns[sel] == &radio_fn_page;
#endif
    if (!fns[sel]->own_radio && !link_open()) {
        radio_arcs(0);
        show_list("FAIL");
        return;
    }
    show_list("    ");
    running = 1;
    fns[sel]->start();
    if (fns[sel]->lup || fns[sel]->ldown)
        menu_set_long_updown(radio_menu, &lup_cb, &ldown_cb);
    sys_messagebus_register(&radio_second_cb, SYS_MSG_RTC_SECOND);
}

/* the list: DOWN next function, UP previous; inside one: its own */
static void down_pressed(void)
{
    run_sec = 0;
    if (entered) {
        if (running && fns[sel]->down)
            fns[sel]->down();
        return;
    }
    if (FN_COUNT < 2)
        return;
    sel = (sel + 1) % FN_COUNT;
    show_list("    ");
}

static void up_pressed(void)
{
    run_sec = 0;
    if (entered) {
        if (running && fns[sel]->up)
            fns[sel]->up();
        return;
    }
    if (FN_COUNT < 2)
        return;
    sel = (sel + FN_COUNT - 1) % FN_COUNT;
    show_list("    ");
}

/* long #: the chosen function's own (INFO, JAM: background check on /
   off), also straight from the list */
static void lnum_pressed(void)
{
    run_sec = 0;
    if (running || !fns[sel]->lnum)
        return;
    if (!entered)
        enter();
    fns[sel]->lnum();
}

static void radio_activate(void)
{
    entered = 0;
    if (enter_at_open) {
        enter_at_open = 0;
        enter();
        return;
    }
    menu_arrows(FN_COUNT > 1);
    show_list("    ");
}

static void radio_deactivate(void)
{
    stop();
    hide();
    radio_arcs(0);
    menu_arrows(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

#if defined(RADIO_PAGE) || defined(RADIO_JAM)
static note page_alert_beep[6] = {0x1931, 0x1900, 0x1931, 0x1900, 0x1931,
                                  0x000F};
static const struct radio_fn *alert_fn;

static void alert_retry(enum sys_message msg)
{
    if (menu_is_active())
        return;
    sys_messagebus_unregister_all(&alert_retry);
    radio_alert(alert_fn);
}

void radio_alert(const struct radio_fn *fn)
{
    uint8_t i;

    alert_fn = fn;
    sys_messagebus_unregister_all(&alert_retry);
    if (menu_is_active()) {         /* again once the menu is closed */
        sys_messagebus_register(&alert_retry, SYS_MSG_RTC_SECOND);
        return;
    }
    if (running)
        return;
    for (i = 0; i < FN_COUNT; i++)
        if (fns[i] == fn)
            break;
    enter_at_open = 1;
    if (menu_current() == radio_menu) {
        hide();
        sel = i;
        radio_activate();
    } else {
        sel = i;
        menu_switch_to(radio_menu);
    }
    buzzer_play_light(page_alert_beep);
}
#endif

#ifdef RADIO_PAGE
void radio_page_alert(void)
{
    radio_alert(&radio_fn_page);
}
#endif

void mod_radio_init(void)
{
    radio_menu = menu_add_entry("RADIO", &up_pressed, &down_pressed,
                                &num_pressed, NULL, &lnum_pressed, &updown_cb,
                                &radio_activate, &radio_deactivate);
    menu_set_icon(radio_menu, LCD_ICON_BEEPER1, 3);
#ifdef RADIO_PAGE
    radio_page_init();
#endif
#ifdef RADIO_JAM
    radio_jam_init();
#endif
}

#endif /* CONFIG_MOD_RADIO */
