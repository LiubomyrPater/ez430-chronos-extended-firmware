/**
    modules/alarm.c: Alarm module for openchronos-ng

    Copyright (C) 2011-2012 Angelo Arrifano <miknix@gmail.com>
    Copyright (C) 2016 Benjamin Sølberg <benjamin.soelberg@gmail.com>

    http://github.com/BenjaminSoelberg/openchronos-ng-elf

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

#include "messagebus.h"
#include "menu.h"

/* drivers */
#include "drivers/display.h"
#include "drivers/rtca.h"
#include "drivers/buzzer.h"
#include "drivers/ports.h"

/* Three alarms: 1 and 2 ring every day, 3 on the chosen week days. They
   are checked in software every minute (the RTC hardware alarm holds only
   one time); the CPU wakes every second anyway. */

#define ALARMS      3
#define WEEKLY      2           /* alarm 3 rings only on al_days */
#define RING_SEC    30

static struct {
    uint8_t hh, mm;
} al[ALARMS];
static uint8_t al_on;           /* bit n: alarm n + 1 is on */
static uint8_t al_days;         /* alarm 3: bit 0 Monday ... bit 6 Sunday */
static uint8_t cur;             /* alarm shown in the menu */
static uint8_t alarm_active;    /* the ALARM menu entry is shown */

static uint8_t tmp_hh, tmp_mm, tmp_days;
static uint8_t ring_sec;
static uint8_t ringing;

static note alarm_notes[4] = {0x3234, 0x1900, 0x3234, 0x000F};

/* alarms in info flash segment C, so they survive a reset and radio
   flashing (segment D: spirit level calibration). Layout "A3": p[1..3]
   hh << 8 | mm, p[4] on bits | days << 8. Layout "AL" of the single alarm
   before: p[1] hh << 8 | mm, p[2] on in bit 0, taken over as alarm 1. */
#define SAVE_ADDR   ((volatile uint16_t *)0x1880)
#define SAVE_MAGIC  0x4133      /* "A3" */
#define OLD_MAGIC   0x414C      /* "AL" */

static void alarm_save(void)
{
    volatile uint16_t *p = SAVE_ADDR;
    uint8_t i;

    __disable_interrupt();
    FCTL3 = FWKEY;
    FCTL4 = FWKEY;
    FCTL1 = FWKEY | ERASE;
    *p = 0;                         /* dummy write erases the segment */
    FCTL1 = FWKEY | WRT;
    for (i = 0; i < ALARMS; i++)
        p[1 + i] = (al[i].hh << 8) | al[i].mm;
    p[4] = al_on | (al_days << 8);
    p[0] = SAVE_MAGIC;              /* last: valid only when complete */
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    __enable_interrupt();
}

static void alarm_load(void)
{
    volatile uint16_t *p = SAVE_ADDR;
    uint8_t i;

    for (i = 0; i < ALARMS; i++) {
        al[i].hh = 7;
        al[i].mm = 0;
    }
    al_days = 0x1F;                 /* Monday to Friday */

    if (p[0] == SAVE_MAGIC) {
        for (i = 0; i < ALARMS; i++) {
            al[i].hh = p[1 + i] >> 8;
            al[i].mm = p[1 + i] & 0xff;
        }
        al_on = p[4] & 0x07;
        al_days = (p[4] >> 8) & 0x7F;
    } else if (p[0] == OLD_MAGIC) {
        al[0].hh = p[1] >> 8;
        al[0].mm = p[1] & 0xff;
        al_on = p[2] & 1;
    }
}

/***************************** display ************************************/

static void print_mm(void)
{
    _printf(0, LCD_SEG_L1_1_0, "%02u", tmp_mm);
}

static void print_hh(void)
{
    if (display_am_pm)
    {
        uint8_t hh = tmp_hh;
        if (hh > 12)
        { //PM
            hh -= 12;
            display_symbol (0, LCD_SYMB_PM, SEG_SET);
        }
        else
        {
            if (hh == 12)
            { // PM
                display_symbol (0, LCD_SYMB_PM, SEG_SET);
            }
            else
            { // AM
                display_symbol (0, LCD_SYMB_PM, SEG_OFF);
            }
            if (hh == 0)
                hh = 12;
        }
        _printf(0, LCD_SEG_L1_3_2, "%2u", hh);
    }
    else
    {
        _printf(0, LCD_SEG_L1_3_2, "%02u", tmp_hh);
        display_symbol (0, LCD_SYMB_PM, SEG_OFF);
    }
}

static void show_bell(uint8_t on)
{
    display_symbol(0, LCD_ICON_ALARM, (on ? SEG_ON : SEG_OFF) | BLINK_OFF);
}

/* week day d (0 Monday ... 6 Sunday) of alarm 3 in line 2: Monday to
   Saturday as the digits 1-6 (1 on the half digit), Sunday as kcal, km
   and mi. The day under the edit cursor blinks, shown even when off. */
static void show_day(uint8_t d, uint8_t on, uint8_t cursor)
{
    enum display_segstate blink = cursor ? BLINK_ON : BLINK_OFF;
    enum display_segstate seg = (on || cursor) ? SEG_ON : SEG_OFF;
    char c = '1' + d;

    if (d < 6) {
        display_char(0, LCD_SEG_L2_5 + d, c, blink);
        display_char(0, LCD_SEG_L2_5 + d, (on || cursor) ? c : ' ', SEG_SET);
    } else {
        display_symbol(0, LCD_UNIT_L2_KCAL, seg | blink);
        display_symbol(0, LCD_UNIT_L2_KM, seg | blink);
        display_symbol(0, LCD_UNIT_L2_MI, seg | blink);
    }
}

static void refresh_screen(void)
{
    char name[] = "AL 1";
    uint8_t d;

    tmp_hh = al[cur].hh;
    tmp_mm = al[cur].mm;
    tmp_days = al_days;
    print_hh();
    print_mm();

    display_clear(0, 2);
    if (cur == WEEKLY) {
        for (d = 0; d < 7; d++)
            show_day(d, al_days & (1 << d), 0);
    } else {
        show_day(6, 0, 0);
        name[3] += cur;
        display_chars(0, LCD_SEG_L2_3_0, name, SEG_SET);
    }
    show_bell(al_on & (1 << cur));
}

/* the bell on the clock screen is drawn by the clock module */
void clock_icons_changed(void);
#ifdef CONFIG_MOD_BACKLIGHT
void backlight_off(void);
#endif

uint8_t alarm_is_set(void)
{
    return al_on;
}

/* for the clock screens: the bell blinks on all of them while ringing */
uint8_t alarm_is_ringing(void)
{
    return ringing;
}

/***************************** ringing ************************************/

static void alarm_ring(enum sys_message msg)
{
    if ((msg & SYS_MSG_BUTTON) || ring_sec >= RING_SEC) {
        /* the press only stops the alarm: no screen change, no menu, no
           long press action (silent mode) for it */
        ports_buttons_swallow();
        sys_messagebus_unregister_all(&alarm_ring);
        ringing = 0;
        /* bell back to normal: alarm state in ALARM, clock screens as
           drawn by the clock, off elsewhere */
        show_bell(alarm_active && (al_on & (1 << cur)));
        clock_icons_changed();
        return;
    }

    ring_sec++;
    /* beeps with the backlight on, in silent mode only the backlight */
    buzzer_play_light(alarm_notes);
}

static void alarm_minute(enum sys_message msg)
{
    uint8_t day = (rtca_time.dow + 6) % 7;     /* dow 0 is Sunday */
    uint8_t i;

    for (i = 0; i < ALARMS; i++) {
        if (!(al_on & (1 << i))
            || al[i].hh != rtca_time.hour || al[i].mm != rtca_time.min)
            continue;
        if (i == WEEKLY && !(al_days & (1 << day)))
            continue;

        /* several alarms at the same time ring once */
        ring_sec = 0;
#ifdef CONFIG_MOD_BACKLIGHT
        /* the alarm blinks the backlight itself, even if it was on */
        backlight_off();
#endif
        /* blinking bell on any screen while it rings (the clock draws it
           on all its screens) */
        ringing = 1;
        display_symbol(0, LCD_ICON_ALARM, SEG_ON | BLINK_ON);
        clock_icons_changed();
        sys_messagebus_unregister_all(&alarm_ring);
        sys_messagebus_register(&alarm_ring,
                                SYS_MSG_BUTTON | SYS_MSG_RTC_SECOND);
        return;
    }
}

/* check every minute only while an alarm is on */
static void alarm_apply(void)
{
    sys_messagebus_unregister_all(&alarm_minute);
    if (al_on)
        sys_messagebus_register(&alarm_minute, SYS_MSG_RTC_MINUTE);
}

/*************************** edit mode callbacks **************************/

/* Hour */
static void edit_hh_sel(void)
{
    display_chars(0, LCD_SEG_L1_3_2, NULL, BLINK_ON);
}

static void edit_hh_dsel(void)
{
    display_chars(0, LCD_SEG_L1_3_2, NULL, BLINK_OFF);
}

static void edit_hh_set(int8_t step)
{
    helpers_loop(&tmp_hh, 0, 23, step);
    print_hh();
}

/* Minute */
static void edit_mm_sel(void)
{
    display_chars(0, LCD_SEG_L1_1_0, NULL, BLINK_ON);
}

static void edit_mm_dsel(void)
{
    display_chars(0, LCD_SEG_L1_1_0, NULL, BLINK_OFF);
}

static void edit_mm_set(int8_t step)
{
    helpers_loop(&tmp_mm, 0, 59, step);
    print_mm();
}

/* Week days of alarm 3: items 2-8 of edit_items_weekly */
static uint8_t edit_day(void)
{
    return menu_editmode_pos() - 2;
}

static void edit_day_sel(void)
{
    uint8_t d = edit_day();

    show_day(d, tmp_days & (1 << d), 1);
}

static void edit_day_dsel(void)
{
    uint8_t d = edit_day();

    show_day(d, tmp_days & (1 << d), 0);
}

/* UP: day on, DOWN: off, then straight on to the next day */
static void edit_day_set(int8_t step)
{
    uint8_t bit = 1 << edit_day();

    if (step > 0)
        tmp_days |= bit;
    else
        tmp_days &= ~bit;
    menu_editmode_next();
}

/* Save */
static void edit_save(void)
{
    al[cur].hh = tmp_hh;
    al[cur].mm = tmp_mm;
    if (cur == WEEKLY)
        al_days = tmp_days;
    alarm_save();
    refresh_screen();
    menu_arrows(1);
}

/* edit mode timeout: keep the old values */
static void edit_cancel(void)
{
    refresh_screen();
    menu_arrows(1);
}

/* edit mode item tables */
static struct menu_editmode_item edit_items[] = {
    {&edit_hh_sel, &edit_hh_dsel, &edit_hh_set},
    {&edit_mm_sel, &edit_mm_dsel, &edit_mm_set},
    { NULL },
};

static struct menu_editmode_item edit_items_weekly[] = {
    {&edit_hh_sel, &edit_hh_dsel, &edit_hh_set},
    {&edit_mm_sel, &edit_mm_dsel, &edit_mm_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    {&edit_day_sel, &edit_day_dsel, &edit_day_set},
    { NULL },
};

/******************** menu callbacks **************************************/

static void alarm_activated(void)
{
    cur = 0;
    alarm_active = 1;
    display_symbol(0, LCD_SEG_L1_COL, SEG_ON);
    refresh_screen();
    menu_arrows(1);
}

static void alarm_deactivated(void)
{
    alarm_active = 0;
    display_clear(0, 1);
    display_clear(0, 2);
    show_day(6, 0, 0);
    menu_arrows(0);
    show_bell(0);
}

/* DOWN: alarm 1 -> 2 -> 3 -> 1 (next, like down a list), UP back */
static void down_pressed(void)
{
    cur = cur < ALARMS - 1 ? cur + 1 : 0;
    refresh_screen();
}

static void up_pressed(void)
{
    cur = cur ? cur - 1 : ALARMS - 1;
    refresh_screen();
}

/* NUM: the alarm shown on/off */
static void num_pressed(void)
{
    al_on ^= 1 << cur;
    alarm_apply();
    alarm_save();
    show_bell(al_on & (1 << cur));
}

/* long NUM: edit the alarm shown */
static void num_long_pressed(void)
{
    refresh_screen();
    menu_editmode_start(&edit_save, &edit_cancel,
                        cur == WEEKLY ? edit_items_weekly : edit_items);
}

void mod_alarm_init(void)
{
    /* restore the alarms saved before a reset or flashing */
    alarm_load();
    alarm_apply();
    clock_icons_changed();

    menu_add_entry("ALARM",
                   &up_pressed,
                   &down_pressed,
                   &num_pressed,
                   NULL,
                   &num_long_pressed,
                   NULL,
                   &alarm_activated,
                   &alarm_deactivated);
}
