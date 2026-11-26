/**
    drivers/wbsl.h: the radio flashing protocol (WBSL) of the kit's dongle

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

#ifndef __WBSL_H__
#define __WBSL_H__

#include <stdint.h>
#include "config.h"
#include "modules/radio.h"

/* built in for the WBSL set of radio functions and the WBSL debug module */
#if defined(RADIO_SET_WBSL) || defined(CONFIG_MOD_WBSLTEST) \
    || defined(RADIO_JAM)
#define USE_WBSL
#endif

#define WBSL_BUF_MAX    64          /* whole packets in the RX FIFO */

/* the last packet: [0] length, [1] destination (the watch), [2] source,
   ..., [length + 1] RSSI, [length + 2] LQI | CRC_OK */
extern uint8_t wbsl_buf[WBSL_BUF_MAX];
extern uint8_t wbsl_dongle;         /* the dongle's address */

/* radio on with the settings of RFBSL, idle: 1 = ok; 0 = it did not get
   idle, off again. Draws nothing: the background check of INFO opens
   it on the clock screen (the start stages shown here until 2026-10-27
   wrote over the time) */
uint8_t wbsl_open(void);
/* radio off (powered down as at boot), no listening; nothing when off */
void wbsl_close(void);

/* transmit power: a PATABLE value (radio on) */
void wbsl_power(uint8_t pa);

/* send a packet (first byte its length) from IDLE, then listen */
void wbsl_send(const uint8_t *p, uint8_t n);
/* broadcast discovery; the dongle in WBSL mode answers once per session */
void wbsl_discover(void);
/* acknowledge packet `num` to the dongle (0x7FFF: the header) */
void wbsl_ack(uint8_t ok, uint16_t num);

/* read the packet after the end of packet flag into wbsl_buf: 1 = CRC
   good, 2 = CRC bad, 0 = nothing for the watch */
uint8_t wbsl_read(void);
/* wait up to ms for a packet, polling: as wbsl_read() */
uint8_t wbsl_receive(uint16_t ms);
/* the discovery answer in wbsl_buf (good CRC): takes the dongle's address */
uint8_t wbsl_is_answer(void);

/* RSSI of the packet in wbsl_buf in dBm */
int8_t wbsl_rssi(void);

/* listening by interrupt: fn is called from the radio interrupt for
   every packet (result of wbsl_read()); NULL: polling again */
void wbsl_listen(void (*fn)(uint8_t result));

/* the radio interrupt, from drivers/radio.c; 1 = it was WBSL's */
uint8_t wbsl_isr(void);

#endif
