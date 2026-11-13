/**
    modules/clock.c: clock module for openchronos-ng

    Copyright (C) 2012 Angelo Arrifano <miknix@gmail.com>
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

#include <string.h>

#include "messagebus.h"
#include "menu.h"

/* drivers */
#include "drivers/rtca.h"
#include "drivers/display.h"
#include "drivers/battery.h"
#include "drivers/buzzer.h"
#include "modules/radio.h"

#ifdef CONFIG_MOD_CLOCK_MONTH_FIRST
    #define MONTH_SEGMENT   (LCD_SEG_L2_4_3)
    #define DAY_SEGMENT     (LCD_SEG_L2_1_0)
#else
    #define MONTH_SEGMENT   (LCD_SEG_L2_1_0)
    #define DAY_SEGMENT     (LCD_SEG_L2_4_3)
#endif

#define SECONDS_SEGMENT (LCD_SEG_L2_1_0)

/* virtual screens, # switches between the first three */
#define SCREEN_YEAR     1   /* year + day of week */
#define SCREEN_NEWYEAR  2   /* next year + days until it */
#define SCREEN_SETUP    3   /* temporary for settings (12/24h) */

static struct DATETIME *datetime = &rtca_time;

static uint8_t display_seconds = 0;

/* edit mode: something was changed (saving without changes keeps the
   running seconds) */
static uint8_t edit_changed;
/* edit mode was opened from the SET:DT menu entry */
static uint8_t edit_from_set;

#ifdef CONFIG_BATTERY_MONITOR
static void clock_battery_symbol(void);
#endif

#ifdef RADIO_PAGE
/* pager (user's design): while the background check is on the arcs grow
   one per second, the largest first, the others staying on, then all off
   and again; a message not read: all three blink */
#define ARC_BIG     LCD_ICON_BEEPER3
#define ARC_MID     LCD_ICON_BEEPER2
#define ARC_SMALL   LCD_ICON_BEEPER1
static uint8_t arc_step;

static void page_arcs(void)
{
    uint8_t p = edit_from_set ? 0 : radio_page_icon(), scr, n = 0;
    enum display_segstate blink = BLINK_OFF;

    if (p == 2) {
        n = 3;
        blink = BLINK_ON;
    } else if (p == 1) {
        n = arc_step;               /* 0, 1, 2, 3 */
    }
    for (scr = 0; scr < SCREEN_SETUP; scr++) {
        display_symbol(scr, ARC_BIG, (n >= 1 ? SEG_ON : SEG_OFF) | blink);
        display_symbol(scr, ARC_MID, (n >= 2 ? SEG_ON : SEG_OFF) | blink);
        display_symbol(scr, ARC_SMALL, (n >= 3 ? SEG_ON : SEG_OFF) | blink);
    }
}
#endif

#ifdef CONFIG_MOD_EVENT
/* heart before an event: blinking by software, slower than the LCD's
   own blinking */
static uint8_t heart_slow, heart_phase;
#endif

static void clock_event(enum sys_message msg)
{
#ifdef CONFIG_MOD_EVENT
    if ((msg & SYS_MSG_RTC_SECOND) && heart_slow && !edit_from_set) {
        heart_phase = !heart_phase;
        display_symbol(0, LCD_ICON_HEART,
                       (heart_phase ? SEG_ON : SEG_OFF) | BLINK_OFF);
    }
#endif
#ifdef RADIO_PAGE
    if (msg & SYS_MSG_RTC_SECOND) {
        arc_step = (arc_step + 1) & 3;
        if (radio_page_icon() == 1)
            page_arcs();
    }
#endif
#ifdef CONFIG_BATTERY_MONITOR
    /* the battery is measured every minute */
    if (msg & SYS_MSG_RTC_MINUTE)
        clock_battery_symbol();
#endif
#ifdef CONFIG_MOD_CLOCK_BLINKCOL
    if (msg & SYS_MSG_RTC_SECOND) {
        display_symbol(0, LCD_SEG_L1_COL, ((datetime->sec & 0x01) ? SEG_ON : SEG_OFF));
    }
#endif
    if (display_seconds) {
        if (msg & SYS_MSG_RTC_SECOND) {
            _printf(0, SECONDS_SEGMENT, "%02u", datetime->sec);
        }
    } else {
        if ((msg & SYS_MSG_RTC_DAY) || (msg & SYS_MSG_RTC_MONTH)) // Collapsed to simplify code path
        {
            _printf(0, MONTH_SEGMENT, "%02u", datetime->mon);
            _printf(0, DAY_SEGMENT, "%02u", datetime->day);
            display_char (0, LCD_SEG_L2_2, '-', SEG_SET);
        }
    }

    if (msg & SYS_MSG_RTC_DAY)
        _printf(1, LCD_SEG_L2_2_0, rtca_dow_str[datetime->dow], SEG_SET);

    if (msg & SYS_MSG_RTC_YEAR)
        _printf(1, LCD_SEG_L1_3_0, "%04u", datetime->year);

    if (msg & SYS_MSG_RTC_DAY) {
        /* days until the new year: 1 on 31 December, 365/366 on 1 January */
        uint16_t days = 0;
        uint8_t m;

        /* rest of this month, then the following months */
        for (m = datetime->mon; m <= 12; m++)
            days += rtca_get_max_days(m, datetime->year);
        days -= datetime->day - 1;
        _printf(SCREEN_NEWYEAR, LCD_SEG_L1_3_0, "%04u", datetime->year + 1);
        _printf(SCREEN_NEWYEAR, LCD_SEG_L2_3_1, "%3u", days);
        display_char(SCREEN_NEWYEAR, LCD_SEG_L2_0, 'D', SEG_SET);
    }

    if (msg & SYS_MSG_RTC_HOUR) {
        if (display_am_pm) {
            uint8_t tmp_hh = datetime->hour;
            if (tmp_hh > 12) { //PM
                tmp_hh -= 12;
                display_symbol(0, LCD_SYMB_PM, SEG_SET);
            } else {
                if (tmp_hh == 12) { // PM
                    display_symbol(0, LCD_SYMB_PM, SEG_SET);
                } else { // AM
                    display_symbol(0, LCD_SYMB_PM, SEG_OFF);
                }
                if (tmp_hh == 0)
                    tmp_hh = 12;
            }
            _printf(0, LCD_SEG_L1_3_2, "%2u", tmp_hh);
        } else {
            _printf(0, LCD_SEG_L1_3_2, "%02u", datetime->hour);
            display_symbol(0, LCD_SYMB_PM, SEG_OFF);
        }
    }
    if (msg & SYS_MSG_RTC_MINUTE)
        _printf(0, LCD_SEG_L1_1_0, "%02u", datetime->min);
}

/* update screens with fake event */
static inline void update_screen()
{
    clock_event(SYS_MSG_RTC_YEAR | SYS_MSG_RTC_MONTH | SYS_MSG_RTC_DAY |
                SYS_MSG_RTC_HOUR | SYS_MSG_RTC_MINUTE | SYS_MSG_RTC_SECOND);
}

/* In effect when adjusting from one month to another month with less days and the day needs to be adjusted,
   This effect can also be seen when changing from leap year to non leap year and the date is 02-29 */
static void auto_adjust_dd()
{
    uint8_t min_day = rtca_get_max_days(datetime->mon, datetime->year);
    if (min_day < datetime->day) {
        datetime->day = min_day;
        update_screen();
    }
}

static void register_events() {
    sys_messagebus_register(&clock_event,
                            SYS_MSG_RTC_YEAR | SYS_MSG_RTC_MONTH | SYS_MSG_RTC_DAY |
                            SYS_MSG_RTC_HOUR | SYS_MSG_RTC_MINUTE | SYS_MSG_RTC_SECOND
    );
}

static void unregister_events()
{
    sys_messagebus_unregister_all(&clock_event);
}

/********************* edit mode callbacks ********************************/

/* Year */
static void edit_yy_sel(void)
{
    lcd_screen_activate(1);
    display_chars(1, LCD_SEG_L1_3_0, NULL, BLINK_ON);
}

static void edit_yy_dsel(void)
{
    display_chars(1, LCD_SEG_L1_3_0, NULL, BLINK_OFF);
}

static void edit_yy_set(int8_t step)
{
    edit_changed = 1;
    /* this allows setting years between 2012 and 2047 */
    // 0x07DC = 2012 and 0x07FF = 2047
    // The helpers_loop will only handle the low byte
    *((uint8_t *)&datetime->year + 1) = 0x07;
    helpers_loop((uint8_t *)&datetime->year, 0xDC, 0xFF, step);

    auto_adjust_dd();
    rtca_update_dow(datetime);
    update_screen();
}

/* Month */
static void edit_mo_sel(void)
{
    lcd_screen_activate(0);
    display_chars(0, MONTH_SEGMENT, NULL, BLINK_ON);
}

static void edit_mo_dsel(void)
{
    display_chars(0, MONTH_SEGMENT, NULL, BLINK_OFF);
}

static void edit_mo_set(int8_t step)
{
    edit_changed = 1;
    helpers_loop(&datetime->mon, 1, 12, step);

    auto_adjust_dd();
    rtca_update_dow(datetime);
    update_screen();
}

/* Day */
static void edit_dd_sel(void)
{
    lcd_screen_activate(0);
    display_chars(0, DAY_SEGMENT, NULL, BLINK_ON);
}

static void edit_dd_dsel(void)
{
    display_chars(0, DAY_SEGMENT, NULL, BLINK_OFF);
}

static void edit_dd_set(int8_t step)
{
    edit_changed = 1;
    helpers_loop(&datetime->day, 1, rtca_get_max_days(datetime->mon,
                        datetime->year), step);
    rtca_update_dow(datetime);
    update_screen();
}

/* Hour */
static void edit_hh_sel(void)
{
    lcd_screen_activate(0);
    display_chars(0, LCD_SEG_L1_3_2, NULL, BLINK_ON);
}
static void edit_hh_dsel(void)
{
    display_chars(0, LCD_SEG_L1_3_2, NULL, BLINK_OFF);
}
static void edit_hh_set(int8_t step)
{
    edit_changed = 1;
    helpers_loop(&datetime->hour, 0, 23, step);
    update_screen();
}


/* Minute */
static void edit_mm_sel(void)
{
    lcd_screen_activate(0);
    display_chars(0, LCD_SEG_L1_1_0, NULL, BLINK_ON);
}

static void edit_mm_dsel(void)
{
    display_chars(0, LCD_SEG_L1_1_0, NULL, BLINK_OFF);
}

static void edit_mm_set(int8_t step)
{
    edit_changed = 1;
    helpers_loop(&datetime->min, 0, 59, step);
    update_screen();
}

/* 12h/24h */
static void edit_12_24_display(void)
{
    display_chars(SCREEN_SETUP, LCD_SEG_L1_3_0 , display_am_pm ? " 12H" : " 24H", SEG_SET);
}

static void edit_12_24_sel(void)
{
    lcd_screen_activate(SCREEN_SETUP);
    edit_12_24_display();
    display_chars(SCREEN_SETUP, LCD_SEG_L1_3_0, NULL, BLINK_ON);
}

static void edit_12_24_dsel(void)
{
    display_chars(SCREEN_SETUP, LCD_SEG_L1_3_0, NULL, BLINK_OFF);
}

static void edit_12_24_set(int8_t step)
{
    display_am_pm ^= 1;
    edit_12_24_display();
    update_screen();
}

static void edit_end() {/* turn off only SOME blinking segments */
    display_chars(0, LCD_SEG_L1_3_0, NULL, BLINK_OFF);
    display_chars(0, LCD_SEG_L2_4_0, NULL, BLINK_OFF);
    display_chars(1, LCD_SEG_L1_3_0, NULL, BLINK_OFF);
    display_chars(SCREEN_SETUP, LCD_SEG_L1_3_0, NULL, BLINK_OFF);

    /* return to main screen */
    lcd_screen_activate(0);

    /* update screens with fake event */
    update_screen();

    register_events();

    rtca_start();

    /* opened from the menu entry: back to the clock screen */
    if (edit_from_set) {
        edit_from_set = 0;
        menu_go_home();
    }
}

static void edit_cancel()
{
    rtca_stop(); // Countered in edit_end

    free(datetime);
    datetime = &rtca_time; // Restore current time
    edit_end();
}

/* Save YMDHMS */
static void edit_save()
{
    if (!edit_changed) {
        /* nothing changed: keep the running time, also the seconds */
        edit_cancel();
        return;
    }

    rtca_stop(); // Countered in rtca_set_time and rtca_set_date and edit_end

    /* Here we return from the edit mode, fill in the new values! */
    uint32_t sys_clocks = rtca_time.sys;
    memcpy(&rtca_time, datetime, sizeof(struct DATETIME));
    rtca_time.sys = sys_clocks;
    free(datetime);
    datetime = &rtca_time;

    datetime->sec = 0;
    rtca_set_time();
    rtca_set_date();
    edit_end();
}

/* edit mode item table */
static struct menu_editmode_item edit_items[] = {
    {&edit_hh_sel, &edit_hh_dsel, &edit_hh_set},
    {&edit_mm_sel, &edit_mm_dsel, &edit_mm_set},
    {&edit_yy_sel, &edit_yy_dsel, &edit_yy_set},
    {&edit_mo_sel, &edit_mo_dsel, &edit_mo_set},
    {&edit_dd_sel, &edit_dd_dsel, &edit_dd_set},
    {&edit_12_24_sel, &edit_12_24_dsel, &edit_12_24_set},
    { NULL },
};

static void edit_activate()
{
    rtca_stop();

    unregister_events();

    struct DATETIME *edit_rtca = (struct DATETIME *) malloc(sizeof(struct DATETIME));
    memcpy(edit_rtca, datetime, sizeof(struct DATETIME));
    datetime = edit_rtca;

    rtca_start();

    edit_changed = 0;
    display_seconds = 0;
    update_screen();
    display_symbol(0, LCD_SEG_L1_COL, SEG_ON);
    menu_editmode_start(&edit_save, &edit_cancel, edit_items);
}

/************************ menu callbacks **********************************/
static uint8_t clock_active;

/* used by other modules to show status icons only on the clock screen */
uint8_t clock_is_active(void)
{
    return clock_active;
}

#ifdef CONFIG_BATTERY_MONITOR
/* battery warning on the clock screens: on = replace soon,
   blinking = so low that readings are unreliable */
static void clock_battery_symbol(void)
{
    uint8_t level = battery_level();
    uint8_t scr;

    for (scr = 0; scr < SCREEN_SETUP; scr++) {
        if (level == BATTERY_LEVEL_OK)
            display_symbol(scr, LCD_SYMB_BATTERY, SEG_OFF | BLINK_OFF);
        else if (level == BATTERY_LEVEL_LOW)
            display_symbol(scr, LCD_SYMB_BATTERY, SEG_ON | BLINK_OFF);
        else
            display_symbol(scr, LCD_SYMB_BATTERY, SEG_ON | BLINK_ON);
    }
}
#endif

#ifdef CONFIG_MOD_ALARM
uint8_t alarm_is_set(void);
uint8_t alarm_is_ringing(void);
#endif

#ifdef CONFIG_MOD_EVENT
uint8_t event_heart(void);
#endif

/* icons only on the clock screens (not in SET:DT). Bell: blinking while
   silent or while an alarm rings, otherwise on while any alarm is on. Heart: on while an event of
   today is open, blinking a few days before an event. */
static void clock_icons(void)
{
    enum display_segstate st = SEG_OFF | BLINK_OFF;
    uint8_t scr;

    if (!edit_from_set) {
        if (buzzer_is_silent())
            st = SEG_ON | BLINK_ON;
#ifdef CONFIG_MOD_ALARM
        else if (alarm_is_ringing())
            st = SEG_ON | BLINK_ON;
#endif
#ifdef CONFIG_MOD_ALARM
        else if (alarm_is_set())
            st = SEG_ON | BLINK_OFF;
#endif
    }
    for (scr = 0; scr < SCREEN_SETUP; scr++)
        display_symbol(scr, LCD_ICON_ALARM, st);

#ifdef CONFIG_MOD_EVENT
    st = SEG_OFF | BLINK_OFF;
    if (!edit_from_set) {
        uint8_t h = event_heart();

        if (h == 1)
            st = SEG_ON | BLINK_OFF;
        else if (h == 2)            /* slow: 1 s on, 1 s off (user) */
            st = (heart_phase ? SEG_ON : SEG_OFF) | BLINK_OFF;
        heart_slow = h == 2;
    }
    for (scr = 0; scr < SCREEN_SETUP; scr++)
        display_symbol(scr, LCD_ICON_HEART, st);
#endif

#ifdef RADIO_PAGE
    page_arcs();
#endif
}

/* alarm or event module: an icon has changed */
void clock_icons_changed(void)
{
    if (clock_active)
        clock_icons();
}

/* long STAR on the clock screen: sound off/on for all modules, a short
   beep when it is on again */
static note sound_on_beep[2] = {0x1931, 0x000F};

static void lstar_pressed(void)
{
    buzzer_set_silent(!buzzer_is_silent());
    buzzer_play(sound_on_beep);
    clock_icons();
}

static void clock_activated()
{
    clock_active = 1;
    register_events();

    /* create three screens, the first is always the active one */
    lcd_screens_create(4); // 0:time + date, 1: year + day of week, 2: days until new year, 3:temp for settings (ex 12/24h setup)

    display_symbol(0, LCD_SEG_L1_COL, SEG_ON);

    /* update screens with fake event */
    update_screen();

#ifdef CONFIG_BATTERY_MONITOR
    clock_battery_symbol();
#endif
    clock_icons();
}

static void clock_deactivated()
{
    clock_active = 0;
    unregister_events();

    /* destroy virtual screens */
    lcd_screens_destroy();

    /* clean up screen */
    display_symbol(0, LCD_SEG_L1_COL, SEG_OFF);
    display_symbol(0, LCD_SYMB_PM, SEG_OFF);
    display_symbol(0, LCD_ICON_ALARM, SEG_OFF | BLINK_OFF);
#ifdef CONFIG_MOD_EVENT
    display_symbol(0, LCD_ICON_HEART, SEG_OFF | BLINK_OFF);
#endif
#ifdef RADIO_PAGE
    display_symbol(0, LCD_ICON_BEEPER1, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER2, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_ICON_BEEPER3, SEG_OFF | BLINK_OFF);
#endif
#ifdef CONFIG_BATTERY_MONITOR
    display_symbol(0, LCD_SYMB_BATTERY, SEG_OFF | BLINK_OFF);
#endif

    display_clear(0, 1);
    display_clear(0, 2);
}

/* Num button press callback */
/* long #: nothing. Having it makes # switch the screen on release, so
   # held with DOWN (the remote's quick access) switches nothing */
static void lnum_pressed(void)
{
}

static void num_pressed()
{
    uint8_t index = get_active_lcd_screen_nr();
    if (++index >= SCREEN_SETUP) {
        index = 0; // Skip setup screen
    }

    lcd_screen_activate(index);
}

/* SET:DT menu entry: shows the clock screens and starts the edit mode
   right away (long STAR on the clock screen does nothing, so the time
   cannot be changed by accident) */
static void clock_set_activated(void)
{
    edit_from_set = 1;
    clock_activated();
    edit_activate();
}

static void clock_set_deactivated(void)
{
    edit_from_set = 0;
    clock_deactivated();
}

static void up_down_pressed()
{
    display_seconds ^= 1;
    display_clear(0, 2);

    update_screen();
}

void mod_clock_init()
{
    menu_add_entry("CLOCK",
                   &up_down_pressed,
                   &up_down_pressed,
                   &num_pressed,
                   &lstar_pressed,  /* sound off/on (time: SET:DT) */
                   &lnum_pressed,   /* nothing: # switches on release */
                   NULL,
                   &clock_activated,
                   &clock_deactivated);
}

/* called after all modules (openchronos.c): SET:DT is the last menu entry */
void mod_clock_set_init(void)
{
    menu_add_entry("SET:DT",
                   NULL,
                   NULL,
                   NULL,
                   NULL,
                   NULL,
                   NULL,
                   &clock_set_activated,
                   &clock_set_deactivated);
}
