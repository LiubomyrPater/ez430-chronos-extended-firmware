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
   when SYNC is left. See docs/features/radio-time-sync.md. */

#include <string.h>

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/rtca.h"
#include "drivers/timer.h"
#include "drivers/radio.h"
#include "drivers/wdt.h"

#include "bsp.h"
#include "mrfi.h"
#include "nwk_types.h"
#include "nwk_api.h"
#include "simpliciti.h"

#define POLL_MS         500
#define LINK_TRIES      30      /* seconds */
#define IDLE_SEC        60      /* give up without a command */

/* used by the SimpliciTI stack and the radio ISR */
unsigned char simpliciti_data[SIMPLICITI_MAX_PAYLOAD_LENGTH];
unsigned char simpliciti_ed_address[4] = {0x79, 0x56, 0x34, 0x12};
unsigned char simpliciti_flag;
uint8_t radio_simpliciti;           /* drivers/radio.c forwards the ISR */
unsigned char rf_frequoffset;      /* radio frequency offset, 0 */
extern uint8_t sInit_done;

static linkID_t link_id;
static uint8_t linked;
static uint8_t done;
static uint8_t idle;

static void show(const char *l1, const char *l2)
{
    display_chars(0, LCD_SEG_L1_3_0, l1, SEG_SET);
    display_chars(0, LCD_SEG_L2_4_0, l2, SEG_SET);
}

static uint8_t link(void)
{
    addr_t addr;
    uint8_t i, pwr, phase = 0;

    BSP_InitBoard();
    for (i = 0; i < NET_ADDR_SIZE; i++)
        addr.addr[i] = simpliciti_ed_address[i];
    SMPL_Ioctl(IOCTL_OBJ_ADDR, IOCTL_ACT_SET, &addr);

    for (i = 0; i < LINK_TRIES; i++) {
        if (phase == 0) {
            if (SMPL_Init(0) == SMPL_SUCCESS) {
                phase = 1;
                pwr = IOCTL_LEVEL_2;
                SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SETPWR, &pwr);
            }
        } else if (SMPL_Link(&link_id) == SMPL_SUCCESS) {
            return 1;
        }
        NWK_DELAY(1000);
        wdt_poll();
    }
    sInit_done = 0;
    return 0;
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
    SMPL_SendOpt(link_id, d, BM_SYNC_DATA_LENGTH, SMPL_TXOPTION_NONE);
}

static void radio_off(void);

static void poll(enum sys_message msg)
{
    uint8_t len, r2r[2] = {SYNC_ED_TYPE_R2R, 0xCB};

    if (done)
        return;
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    SMPL_SendOpt(link_id, r2r, 2, SMPL_TXOPTION_NONE);
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_RXON, 0);
    NWK_DELAY(10);
    while (SMPL_Receive(link_id, simpliciti_data, &len) == SMPL_SUCCESS) {
        if (!len)
            continue;
        idle = 0;
        if (simpliciti_data[0] == SYNC_AP_CMD_SET_WATCH)
            set_watch();
    }
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SLEEP, 0);

    /* done: radio off right away, nothing more to wait for */
    if (done) {
        radio_off();
        show("SYNC", " DONE");
    }
}

static void second(enum sys_message msg)
{
    /* linked, but no command from the computer */
    if (!done && ++idle == IDLE_SEC)
        show("CMD ", " FAIL");
}

static void radio_off(void)
{
    /* only once per session. The listeners stay registered until SYNC is
       left: radio_off() also runs inside poll() (the message bus copes
       with that since then, but this keeps it simple).
       close_radio() is not used: after the stack's sleep (SXOFF) its
       radio_reset() hangs (watchdog reset after DONE). Instead the stack
       wakes the radio its own way, then it is powered down as at boot. */
    if (!radio_simpliciti)
        return;
    timer0_destroy_prog_timer();
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    RF1AIE = 0;
    RF1AIFG = 0;
    linked = 0;
    sInit_done = 0;
    radio_simpliciti = 0;
    radio_powerdown();
    /* the stack's delay used Timer1, give it back to the buzzer */
    TA1CTL = TACLR | TASSEL__SMCLK | MC__STOP;
    TA1CCTL0 = OUTMOD_4;
}

static void sync_activate(void)
{
    done = 0;
    idle = 0;
    show("SYNC", " LINK");
    display_symbol(0, LCD_ICON_BEEPER1, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER2, SEG_ON | BLINK_ON);
    display_symbol(0, LCD_ICON_BEEPER3, SEG_ON | BLINK_ON);

    radio_simpliciti = 1;
    linked = link();
    if (!linked) {
        radio_off();
        show("LINK", " FAIL");
        return;
    }
    show("SYNC", " WAIT");
    sys_messagebus_register(&poll, SYS_MSG_TIMER_PROG);
    sys_messagebus_register(&second, SYS_MSG_RTC_SECOND);
    timer0_create_prog_timer(POLL_MS);
}

static void sync_deactivate(void)
{
    radio_off();
    sys_messagebus_unregister_all(&poll);
    sys_messagebus_unregister_all(&second);
    display_symbol(0, LCD_ICON_BEEPER1, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER2, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER3, SEG_OFF | BLINK_OFF);
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_sync_init(void)
{
    menu_set_icon(menu_add_entry("SYNC", NULL, NULL, NULL, NULL, NULL, NULL,
                                 &sync_activate, &sync_deactivate),
                  LCD_ICON_BEEPER1, 3);
}
