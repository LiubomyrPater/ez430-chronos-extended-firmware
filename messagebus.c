/**
    messagebus.c: openchronos-ng messaging system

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

#include "messagebus.h"

/* the message bus */
static struct sys_messagebus *messagebus;

/***************************************************************************
 ************************* THE SYSTEM MESSAGE BUS **************************
 **************************************************************************/
void sys_messagebus_register(void (*callback)(enum sys_message),
                             enum sys_message listens)
{
    struct sys_messagebus **p = &messagebus;

    while (*p) {
        /* Set p to address of next pointer */
        p = &(*p)->next;
    }

    *p = malloc(sizeof(struct sys_messagebus));
    (*p)->next = NULL;
    (*p)->fn = callback;
    (*p)->listens = listens;
}

void sys_messagebus_unregister_all(void (*callback)(enum sys_message))
{
        sys_messagebus_unregister(callback, 0);
}

/* Listeners may unregister themselves or others while send_events() walks
   the list (e.g. the alarm after ringing, SYNC after DONE): freeing the
   nodes then would make the walk continue through freed memory. During a
   walk the nodes are only disabled (fn = NULL) and freed after it. */
static uint8_t dispatching;
static uint8_t disabled;

static void free_disabled(void)
{
    struct sys_messagebus **pp = &messagebus, *p;

    while ((p = *pp)) {
        if (!p->fn) {
            *pp = p->next;
            free(p);
        } else {
            pp = &p->next;
        }
    }
    disabled = 0;
}

void sys_messagebus_unregister(void (*callback)(enum sys_message),
                               enum sys_message listens)
{
    struct sys_messagebus *p;

    for (p = messagebus; p; p = p->next) {
        if (p->fn == callback && (listens == 0 || p->listens == listens)) {
            p->fn = NULL;
            disabled = 1;
        }
    }
    if (!dispatching && disabled)
        free_disabled();
}

void send_events(enum sys_message msg)
{
    struct sys_messagebus *p;

    dispatching = 1;
    for (p = messagebus; p; p = p->next) {
        /* notify listener if he registered for any of these messages */
        enum sys_message filtered_msg = msg & p->listens;
        if (filtered_msg && p->fn) {
            p->fn(filtered_msg);
        }
    }
    dispatching = 0;
    if (disabled)
        free_disabled();
}
