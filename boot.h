/**
    boot.h: what the boot code decides before the firmware starts

    This file is part of openchronos-ng.

    openchronos-ng is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.
**/

#ifndef __BOOT_H__
#define __BOOT_H__

#include <stdint.h>

/* The BOOT screen waits for a button only when it is useful: after a
   battery change (the time is lost), after flashing, after the RESET
   entry and after repeated crashes. After any other reset (a brownout
   when the buzzer or the backlight pull the battery down, a watchdog or
   key violation reset) the firmware starts right away with the time kept,
   so the alarms still ring. */

/* RESET entry: show the BOOT screen after the next reset */
void boot_request_wait(void);

/* the firmware has run for a while: reset the crash count */
void boot_running(void);

#ifdef CONFIG_MOD_RESETLOG
/* debug RLOG: the last resets with their cause (SYSRSTIV) and time, in
   RAM that survives resets (lost on a battery change) */
#define RESET_LOG_LEN   8

struct reset_entry {
    uint8_t cause;              /* SYSRSTIV value of the reset */
    uint8_t day, hour, min;     /* 0xff: time unknown */
};

struct reset_log {
    uint16_t magic;
    uint8_t next;               /* next slot in entries[] */
    uint8_t count;              /* resets logged (max 255) */
    struct reset_entry entries[RESET_LOG_LEN];
};

extern volatile struct reset_log reset_log;

void reset_log_clear(void);
#endif

#endif /* __BOOT_H__ */
