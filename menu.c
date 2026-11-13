/**
    menu.c: openchronos-ng menu system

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

// *************************************************************************************************
// Initialization and control of application.
// *************************************************************************************************

// *************************************************************************************************
// Include section

#include "menu.h"

#include "drivers/ports.h"
#include "drivers/display.h"
#include "drivers/buzzer.h"
#include "modules/radio.h"

#define MENUMODE_IDLE_MAX_COUNT 10
#define MENU_EDITMODE_IDLE_MAX_COUNT 10

/* The head of the linked list holding menu items; with the modules
   sorted by menu_order this is the clock */
static struct menu *menu_head;

/* last module left with STAR, the menu opens there from the clock */
static struct menu *menu_last_item;

/* debug modules, in a ring of their own behind the menu entry DEBUG */
static struct menu *debug_head;     /* ring of the debug modules */
static struct menu *debug_entry;    /* DEBUG in the menu */
static struct menu *debug_sel;      /* debug module shown */
static uint8_t is_debug(struct menu *item);

/* Menu mode stuff */
static struct {
    uint8_t enabled:1;       /* is menu mode enabled? */
    struct menu *item;       /* the currently active menu item */
    struct menu *start_item; /* the original menu item */
    uint8_t idle_count;      /* number of idle polls counts */
} menumode;

/* Menu edit mode stuff */
static struct {
    uint8_t enabled:1;          /* is edit mode enabled? */
    uint8_t pos:7;              /* the position for selected item */
    void (* complete_fn)(void); /* call this fn when editmode exits */
    void (* cancel_fn)(void);   /* call this fn when editmode is canceled */
    struct menu_editmode_item *items;  /* vector of editmode items */
    uint8_t idle_count;         /* number of idle polls counts */
    uint8_t repeat;             /* 20 Hz ticks while UP/DOWN is held */
} menu_editmode;

/***************************************************************************
 ************************ USER INPUT / MAIN MENU ***************************
 **************************************************************************/

/***************************************************/
/******************** Edit mode ********************/
/***************************************************/

void menu_editmode_next(void)
{
    /* deselect current item */
    menu_editmode.items[menu_editmode.pos].deselect();

    /* select next item */
    menu_editmode.pos++;
    if (! menu_editmode.items[menu_editmode.pos].set)
        menu_editmode.pos = 0;
    menu_editmode.items[menu_editmode.pos].select();
    menu_editmode.idle_count = 0;
}

uint8_t menu_editmode_pos(void)
{
    return menu_editmode.pos;
}

/* end of the edit mode: save (long NUM) or keep the old values (STAR,
   timeout) */
static note editmode_saved[2] = {0x1931, 0x000F};

static void editmode_end(uint8_t save)
{
    /* deselect item */
    menu_editmode.items[menu_editmode.pos].deselect();
    menu_arrows(0);

    menu_editmode.enabled = 0;
    menu_editmode.idle_count = 0;

    if (save) {
        menu_editmode.complete_fn();
        buzzer_play(editmode_saved);
    } else if (menu_editmode.cancel_fn) {
        menu_editmode.cancel_fn();
    }
}

/* Edit mode: # next field, UP/DOWN change, long # saves, STAR leaves to
   the clock without saving, 10 s idle keeps the old values */
static void editmode_handler(void)
{
    if (ports_button_pressed(PORTS_BTN_LNUM, 1)) {
        editmode_end(1);

    } else if (ports_button_pressed(PORTS_BTN_STAR, 0)) {
        editmode_end(0);
        /* the cancel function may have gone home already (SET:DT) */
        if (menumode.item != menu_head)
            menu_go_home();

    } else if (ports_button_pressed(PORTS_BTN_NUM, 1)) {
        /* on release, so a long press can be told apart */
        menu_editmode_next();

    } else if (ports_button_pressed(PORTS_BTN_UP, 0)) {
        menu_editmode.items[menu_editmode.pos].set(1);
        menu_editmode.idle_count = 0;

    } else if (ports_button_pressed(PORTS_BTN_DOWN, 0)) {
        menu_editmode.items[menu_editmode.pos].set(-1);
        menu_editmode.idle_count = 0;

    } else if (ports_button_repeat(PORTS_BTN_UP | PORTS_BTN_DOWN)) {
        /* UP/DOWN held longer than a long press: repeat flag on every
           20 Hz tick, step on every second one (10 per s) */
        if (++menu_editmode.repeat & 1)
            menu_editmode.items[menu_editmode.pos].set(
                ports_button_repeat(PORTS_BTN_UP) ? 1 : -1);
        menu_editmode.idle_count = 0;

    } else if (menu_editmode.cancel_fn && menu_editmode.idle_count >= MENU_EDITMODE_IDLE_MAX_COUNT) {
        editmode_end(0);
    }
}

/***************************************************/
/******************** Menu mode ********************/
/***************************************************/

/* the icon of the selected entry blinks while the menu is open */
static void menumode_icon(enum display_segstate state)
{
    uint8_t i;

    for (i = 0; i < menumode.item->icon_n; i++)
        display_symbol(0, menumode.item->icon + i, state);
}

static void menumode_select(void)
{
    /* exit menu mode */
    menumode.enabled = 0;
    menumode.start_item = NULL;
    menumode.idle_count = 0;

    /* clear both lines but keep symbols! */
    display_clear(0, 1);
    display_clear(0, 2);

    /* turn off up/down symbols */
    display_symbol(0, LCD_SYMB_ARROW_UP, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_OFF | BLINK_OFF);

#ifdef CONFIG_UI_UKRAINIAN
    /* turn off the % and degree symbols used by the menu title */
    display_symbol(0, LCD_SYMB_PERCENT, SEG_OFF);
    display_symbol(0, LCD_UNIT_L1_DEGREE, SEG_OFF);
#endif

    /* stop blinking name and icon of current selected module */
    display_chars(0, LCD_SEG_L2_4_0, NULL, BLINK_OFF);
    menumode_icon(SEG_OFF | BLINK_OFF);

    /* activate item */
    if (menumode.item->activate_fn)
        menumode.item->activate_fn();
}

void menumode_cancel(void)
{
    /* menu left open without choosing: always back to the clock */
    menumode_icon(SEG_OFF | BLINK_OFF);
    menumode.item = menu_head;
    menumode_select();
}

/* menu entry name in line 2; a ':' in the name lights the colon at that
   place (after the 1st or 3rd letter), e.g. "SET:DT" */
static void menumode_show_name(void)
{
    char buf[6];
    const char *n = menumode.item->name;
    uint8_t i = 0;

    for (; *n && i < 5; n++) {
        if (*n == ':') {
            display_symbol(0, i == 1 ? LCD_SEG_L2_COL1 : LCD_SEG_L2_COL0,
                           SEG_ON);
            continue;
        }
        buf[i++] = *n;
    }
    buf[i] = '\0';
    display_chars(0, LCD_SEG_L2_4_0, buf, SEG_SET);
    menumode_icon(SEG_ON | BLINK_ON);
}

static void menumode_start(void)
{
    menumode.start_item = menumode.item;
    menumode.idle_count = 0;

    /* deactivate current menu item */
    if (menumode.item->deactivate_fn)
        menumode.item->deactivate_fn();

    /* from the clock: start at the module used last (a timeout still
       returns to the clock, see menumode_cancel) */
    if (menumode.item == menu_head && menu_last_item)
        menumode.item = menu_last_item;

    /* the clock itself is not in the menu: ✱ in a module, the 10 s
       timeout and long ✱ in the menu lead back to it */
    if (menumode.item == menu_head && menu_head->next != menu_head)
        menumode.item = menu_head->next;

    /* enable edit mode */
    menumode.enabled = 1;

#ifdef CONFIG_UI_UKRAINIAN
    /* show "ОПЦІЇ" in the first line, drawn segment by segment:
       О П Ц(comma as tail) ||(І and Ї), degree symbol = dot of І,
       % = dots of Ї (the % is one segment, its slash cannot be left out) */
    display_bits(0, LCD_SEG_L1_3, 0xF5, SEG_SET);   /* О: A B C D E F */
    display_bits(0, LCD_SEG_L1_2, 0x75, SEG_SET);   /* П: A B C E F */
    display_bits(0, LCD_SEG_L1_1, 0xE5, SEG_SET);   /* Ц: B C D E F */
    display_symbol(0, LCD_SEG_L1_DP0, SEG_ON);      /*    + tail */
    display_bits(0, LCD_SEG_L1_0, 0x65, SEG_SET);   /* ІЇ: B C E F */
    display_symbol(0, LCD_SYMB_PERCENT, SEG_ON);    /* dots of Ї */
    display_symbol(0, LCD_UNIT_L1_DEGREE, SEG_ON);  /* dot of І */
#else
    /* show MENU in the first line */
    display_chars(0, LCD_SEG_L1_3_0, "MENU", SEG_SET);
#endif

    /* turn on up/down symbols */
    display_symbol(0, LCD_SYMB_ARROW_UP, SEG_ON | BLINK_OFF);
    display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_ON | BLINK_OFF);

    /* show up blinking name of current selected item */
    display_chars(0, LCD_SEG_L2_4_0, NULL, BLINK_ON);
    menumode_show_name();
}

static void menumode_next(void) {
    menumode.idle_count = 0;
    menumode_icon(SEG_OFF | BLINK_OFF);
    menumode.item = menumode.item->next;
    if (menumode.item == menu_head)
        menumode.item = menu_head->next;    /* skip the clock */
    display_clear(0, 2);
    menumode_show_name();
}

static void menumode_prev(void) {
    menumode.idle_count = 0;
    menumode_icon(SEG_OFF | BLINK_OFF);
    menumode.item = menumode.item->prev;
    if (menumode.item == menu_head)
        menumode.item = menu_head->prev;    /* skip the clock */
    display_clear(0, 2);
    menumode_show_name();
}

static void menumode_handler(void)
{
    if (ports_button_pressed(PORTS_BTN_LSTAR, 1)) {
        /* long STAR: leave the menu, back to the clock */
        menumode_cancel();
    } else if (ports_button_pressed(PORTS_BTN_STAR, 1)) {
        /* STAR (on release, so a long press can be told apart): open */
        menumode_select();
    } else if (ports_button_pressed(PORTS_BTN_DOWN, 0)) {
        /* DOWN = next, like down a list */
        menumode_next();
    } else if (ports_button_pressed(PORTS_BTN_UP, 0)) {
        menumode_prev();
    } else if (menumode.idle_count >= MENUMODE_IDLE_MAX_COUNT) {
        menumode_cancel();
    }
}

/* leave the current module and go straight back to the clock */
void menu_go_home(void)
{
    if (menumode.item->deactivate_fn)
        menumode.item->deactivate_fn();

    /* a debug module: the menu opens at DEBUG next time */
    menu_last_item = is_debug(menumode.item) ? debug_entry : menumode.item;
    menumode.item = menu_head;

    display_clear(0, 1);
    display_clear(0, 2);
    display_symbol(0, LCD_SYMB_ARROW_UP, SEG_OFF | BLINK_OFF);
    display_symbol(0, LCD_SYMB_ARROW_DOWN, SEG_OFF | BLINK_OFF);

    if (menumode.item->activate_fn)
        menumode.item->activate_fn();
}

struct menu *menu_current(void)
{
    return menumode.item;
}

/* show another module from code (e.g. a reminder), not while the menu or
   an edit mode is open */
void menu_switch_to(struct menu *item)
{
    if (item == menumode.item)
        return;

    if (menumode.item->deactivate_fn)
        menumode.item->deactivate_fn();

    menumode.item = item;

    display_clear(0, 1);
    display_clear(0, 2);
    menu_arrows(0);

    if (item->activate_fn)
        item->activate_fn();
}

static void menuitem_handler(void) {
    if (ports_button_pressed(PORTS_BTN_LSTAR, 1)) {
        if (menumode.item->lstar_btn_fn)
            menumode.item->lstar_btn_fn();

    } else if (ports_button_pressed(PORTS_BTN_STAR, !!(menumode.item->lstar_btn_fn))) {
        /* in a module: STAR goes back to the clock, on the clock: menu */
        if (menumode.item != menu_head)
            menu_go_home();
        else
            menumode_start();

    } else if (ports_button_pressed(PORTS_BTN_LNUM, 1)) {
        if (menumode.item->lnum_btn_fn)
            menumode.item->lnum_btn_fn();

    } else if (ports_button_pressed(PORTS_BTN_NUM, !!(menumode.item->lnum_btn_fn))) {
        if (menumode.item->num_btn_fn)
            menumode.item->num_btn_fn();

    } else if (ports_button_pressed(PORTS_BTN_UP | PORTS_BTN_DOWN, 0)) {
        if (menumode.item->updown_btn_fn)
            menumode.item->updown_btn_fn();

    } else if (menumode.item->lup_btn_fn
               && ports_button_pressed(PORTS_BTN_LUP, 1)) {
        menumode.item->lup_btn_fn();

    } else if (menumode.item->ldown_btn_fn
               && ports_button_pressed(PORTS_BTN_LDOWN, 1)) {
        menumode.item->ldown_btn_fn();

    } else if (ports_button_pressed(PORTS_BTN_UP,
                                    !!(menumode.item->lup_btn_fn))) {
        if (menumode.item->up_btn_fn)
            menumode.item->up_btn_fn();

    } else if (ports_button_pressed(PORTS_BTN_DOWN,
                                    !!(menumode.item->ldown_btn_fn))) {
        if (menumode.item->down_btn_fn)
            menumode.item->down_btn_fn();
    }
}

/**********************************************************/
/******************** Public functions ********************/
/**********************************************************/

void menu_timeout_poll(void) {
    if (menumode.enabled) {
        menumode.idle_count++;
    } else if (menu_editmode.enabled) {
        menu_editmode.idle_count++;
    }
}

void menu_arrows(uint8_t on)
{
    display_symbol(0, LCD_SYMB_ARROW_UP, (on ? SEG_ON : SEG_OFF) | BLINK_OFF);
    display_symbol(0, LCD_SYMB_ARROW_DOWN, (on ? SEG_ON : SEG_OFF) | BLINK_OFF);
}

uint8_t menu_is_active(void)
{
    return menumode.enabled || menu_editmode.enabled;
}

void menu_check_buttons(void)
{
#ifdef RADIO_CTRL
    /* the remote's quick access (✱ + UP, # + DOWN held), on the clock
       screen only (user) */
    if (!menu_editmode.enabled && !menumode.enabled
        && menumode.item == menu_head && radio_quick_poll()) {
        ports_buttons_clear();
        return;
    }
#endif
    if (menu_editmode.enabled) {
        editmode_handler();
    } else if (menumode.enabled) {
        menumode_handler();
    } else {
        menuitem_handler();
    }

    ports_buttons_clear();
}

/* new item at the end of the ring at *hd; the first one of the main
   menu (the clock) is activated */
static struct menu *ring_add(struct menu **hd, char const *name,
                             void (*up_btn_fn)(void),
                             void (*down_btn_fn)(void),
                             void (*num_btn_fn)(void),
                             void (*lstar_btn_fn)(void),
                             void (*lnum_btn_fn)(void),
                             void (*updown_btn_fn)(void),
                             void (*activate_fn)(void),
                             void (*deactivate_fn)(void))
{
    struct menu *menu_p = (struct menu *) malloc(sizeof(struct menu));

    if (!*hd) {
        /* Head is empty, the new item is linked to itself */
        menu_p->next = menu_p;
        menu_p->prev = menu_p;
        *hd = menu_p;
    } else {
        /* insert new item before head */
        menu_p->next = *hd;
        menu_p->prev = (*hd)->prev;
        (*hd)->prev = menu_p;
        menu_p->prev->next = menu_p;
    }

    menu_p->name = name;
    menu_p->up_btn_fn = up_btn_fn;
    menu_p->down_btn_fn = down_btn_fn;
    menu_p->num_btn_fn = num_btn_fn;
    menu_p->lstar_btn_fn = lstar_btn_fn;
    menu_p->lnum_btn_fn = lnum_btn_fn;
    menu_p->updown_btn_fn = updown_btn_fn;
    menu_p->activate_fn = activate_fn;
    menu_p->deactivate_fn = deactivate_fn;
    menu_p->icon_n = 0;
    menu_p->lup_btn_fn = NULL;
    menu_p->ldown_btn_fn = NULL;

    if (hd == &menu_head && menu_p->next == menu_p) {
        /* There wasnt any menu active, so we activate this one */
        menumode.item = menu_p;
        activate_fn();
    }
    return menu_p;
}

struct menu* menu_add_entry(char const *name,
                             void (*up_btn_fn)(void),
                             void (*down_btn_fn)(void),
                             void (*num_btn_fn)(void),
                             void (*lstar_btn_fn)(void),
                             void (*lnum_btn_fn)(void),
                             void (*updown_btn_fn)(void),
                             void (*activate_fn)(void),
                             void (*deactivate_fn)(void))
{
    return ring_add(&menu_head, name, up_btn_fn, down_btn_fn, num_btn_fn,
                    lstar_btn_fn, lnum_btn_fn, updown_btn_fn, activate_fn,
                    deactivate_fn);
}

/* ------------------------------ DEBUG ------------------------------ */

/* Debug modules are not in the menu itself but in a list of their own
   behind one menu entry DEBUG (added with the first debug module): line 1
   "DBG", line 2 the debug module, UP/DOWN choose it (DOWN = next), #
   opens it. In the module everything is as usual, ✱ goes back to the
   clock; the menu then opens at DEBUG. */

static uint8_t is_debug(struct menu *item)
{
    struct menu *p = debug_head;

    if (!p)
        return 0;
    do {
        if (p == item)
            return 1;
        p = p->next;
    } while (p != debug_head);
    return 0;
}

static void debug_show(void)
{
    display_chars(0, LCD_SEG_L1_3_0, "DBG ", SEG_SET);
    display_clear(0, 2);
    display_chars(0, LCD_SEG_L2_4_0, debug_sel->name, SEG_SET);
}

static void debug_down(void)
{
    debug_sel = debug_sel->next;
    debug_show();
}

static void debug_up(void)
{
    debug_sel = debug_sel->prev;
    debug_show();
}

static void debug_num(void)
{
    menu_switch_to(debug_sel);
}

static void debug_activate(void)
{
    if (!debug_sel)
        debug_sel = debug_head;
    menu_arrows(debug_head->next != debug_head);
    debug_show();
}

static void debug_deactivate(void)
{
    menu_arrows(0);
    display_clear(0, 1);
    display_clear(0, 2);
}

struct menu* menu_add_debug_entry(char const *name,
                                  void (*up_btn_fn)(void),
                                  void (*down_btn_fn)(void),
                                  void (*num_btn_fn)(void),
                                  void (*lstar_btn_fn)(void),
                                  void (*lnum_btn_fn)(void),
                                  void (*updown_btn_fn)(void),
                                  void (*activate_fn)(void),
                                  void (*deactivate_fn)(void))
{
    if (!debug_entry)
        debug_entry = menu_add_entry("DEBUG", &debug_up, &debug_down,
                                     &debug_num, NULL, NULL, NULL,
                                     &debug_activate, &debug_deactivate);
    return ring_add(&debug_head, name, up_btn_fn, down_btn_fn, num_btn_fn,
                    lstar_btn_fn, lnum_btn_fn, updown_btn_fn, activate_fn,
                    deactivate_fn);
}

void menu_set_long_updown(struct menu *item, void (*lup)(void),
                          void (*ldown)(void))
{
    item->lup_btn_fn = lup;
    item->ldown_btn_fn = ldown;
}

void menu_set_icon(struct menu *item, uint8_t icon, uint8_t count)
{
    item->icon = icon;
    item->icon_n = count;
}

void menu_editmode_start(void (* complete_fn)(void),
                         void (* cancel_fn)(void),
                         struct menu_editmode_item *items)
{
    menu_editmode.pos = 0;
    menu_editmode.items = items;
    menu_editmode.complete_fn = complete_fn;
    menu_editmode.cancel_fn = cancel_fn;

    menu_editmode.enabled = 1;
    menu_editmode.idle_count = 0;

    /* select the first item */
    menu_editmode.items[0].select();

    /* arrows on while UP/DOWN change the value; turned off again before
       the module's complete/cancel function, which may redraw its own
       symbols */
    menu_arrows(1);
}
