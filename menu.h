/**
    menu.h: openchronos-ng menu system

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

/*!
    \file menu.h
    \brief Menu include file
*/

#ifndef __MENU_H__
#define __MENU_H__

#include <msp430.h>

#include <stdlib.h>

#include <stdint.h>

/*!
    \brief Adds an entry to the main menu.
    \details This function is to be used by modules, so that they can be visible in the main menu. A good place to call this function is from the corresponding module's _init function.
    \note This function is NULL safe. You can set all of its parameters to NULL (except name) if you don't need their functionality.
    \note The <i>name</i> string cannot be longer than 5 characters due to the LCD screen size.
*/
struct menu * menu_add_entry(
    char const * name,          /*!< item name to be displayed in the menu */
    void (*up_btn_fn)(void),    /*!< callback for up button presses. */
    void (*down_btn_fn)(void),  /*!< callback for down button presses. */
    void (*num_btn_fn)(void),   /*!< callback for num button presses. */
    void (*lstar_btn_fn)(void), /*!< callback for long star button presses. */
    void (*lnum_btn_fn)(void),  /*!< callback for long num button presses. */
    void (*updown_btn_fn)(void),/*!< callback for up&down button presses. */
    void (*activate_fn)(void),  /*!< callback for when the user switches into this entry in the menu. */
    void (*deactivate_fn)(void) /*!< callback for when the user switches out from this entry in the menu. */
);

/*!
    \brief A item structure for menu_editmode_start.
*/
struct menu_editmode_item {
    void (* select)(void);     /*!< item selected callback */
    void (* deselect)(void);   /*!< item deselected callback */
    void (* set)(int8_t step); /*!< set value of item callback */
};

/*!
    \brief Enters edit mode.
    \details The edit mode is a mechanism that allows the user to change values being displayed in the screen. For example, if a clock alarm is being displayed, then edit mode can be used to increase/decrease the values of hours and minutes. A good place to call this function is from the module's lstar_btn_fn function (see menu_add_entry()).<br />
    See modules/alarm.c for an example how to use this.
*/
void menu_editmode_start(
    /*! callback for when the user exits from the edit mode.*/
    void (* complete_fn)(void),
    /*! callback for when the idle count canceles the edit mode.*/
    void (* cancel_fn)(void),
    /*! A vector of #menu_editmode_item, it must be NULL terminated! */
    struct menu_editmode_item *items
);

/*!
    \brief Edit mode: go to the next item, as with the NUM button (e.g. from
    an item's set function, to move on right after a change).
*/
void menu_editmode_next(void);

/*!
    \brief Edit mode: index of the selected item in the items vector.
*/
uint8_t menu_editmode_pos(void);

/*!
    \brief The module shown now.
*/
struct menu *menu_current(void);

/*!
    \brief Show another module from code (e.g. a reminder); only when
    menu_is_active() is 0.
*/
void menu_switch_to(struct menu *item);

/*!
    \brief Icon that blinks in the menu while this entry is selected:
    \b count symbols from \b icon on (enum display_segment, e.g.
    LCD_ICON_BEEPER1 and 3 for the broadcast arcs).
*/
void menu_set_icon(struct menu *item, uint8_t icon, uint8_t count);

/*!
    \brief Long UP / long DOWN for an entry (NULL: none, UP and DOWN act
    on press again).
*/
void menu_set_long_updown(struct menu *item, void (*lup)(void),
                          void (*ldown)(void));

/*!
    \brief Adds a debug module: like menu_add_entry(), but into the list
    behind the menu entry DEBUG (created with the first one) instead of the
    menu itself.
*/
struct menu * menu_add_debug_entry(
    char const * name,
    void (*up_btn_fn)(void),
    void (*down_btn_fn)(void),
    void (*num_btn_fn)(void),
    void (*lstar_btn_fn)(void),
    void (*lnum_btn_fn)(void),
    void (*updown_btn_fn)(void),
    void (*activate_fn)(void),
    void (*deactivate_fn)(void)
);

/* Menu definitions and declarations */
struct menu {
    /* menu item name */
    char const * name;
    /* Pointer to up button handler */
    void (*up_btn_fn)(void);
    /* Pointer to down button handler */
    void (*down_btn_fn)(void);
    /* Pointer to function button (NUM) */
    void (*num_btn_fn)(void);
    /* Pointer to settings button (long STAR) */
    void (*lstar_btn_fn)(void);
    /* Pointer to function button (long NUM) */
    void (*lnum_btn_fn)(void);
    /* Pointer to simultaneous up&down press */
    void (*updown_btn_fn)(void);
    /* Pointer to activate function */
    void (*activate_fn)(void);
    /* Pointer to deactivate function */
    void (*deactivate_fn)(void);
    /* long UP / long DOWN (menu_set_long_updown); with them UP and DOWN
       act on release, as # and ✱ with their long presses */
    void (*lup_btn_fn)(void);
    void (*ldown_btn_fn)(void);
    /* icon blinking in the menu: first symbol and number of symbols */
    uint8_t icon;
    uint8_t icon_n;
    /* pointer to next menu item */
    struct menu *next;
    struct menu *prev;
};

void menu_check_buttons(void);
void menu_timeout_poll(void);

/*!
    \brief Returns non-zero while the menu or edit mode is active.
*/
uint8_t menu_is_active(void);

/*!
    \brief Both arrows on while UP/DOWN change or scroll something on the
    screen; turn them off in the deactivate function.
*/
void menu_arrows(uint8_t on);

/*!
    \brief Leave the current module and go back to the clock screen (as a
    short STAR in a module does).
*/
void menu_go_home(void);

#endif /* __MENU_H__ */
