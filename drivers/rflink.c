/**
    drivers/rflink.c: link to the kit's USB dongle over SimpliciTI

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

/* Shared by the radio modules (SYNC, RADIO): TI's SimpliciTI stack
   (simpliciti/, end device, one connection) linked to the access point
   firmware of the kit's USB dongle. The radio is on only between
   rflink_open() and rflink_close(). */

#include "rflink.h"

#ifdef USE_SIMPLICITI

#include <msp430.h>

#include "radio.h"
#include "wdt.h"

#include "bsp.h"
#include "mrfi.h"
#include "nwk_types.h"
#include "nwk_api.h"
#include "simpliciti.h"

/* used by the SimpliciTI stack and the radio ISR */
unsigned char simpliciti_data[SIMPLICITI_MAX_PAYLOAD_LENGTH];
unsigned char simpliciti_ed_address[4] = {0x79, 0x56, 0x34, 0x12};
unsigned char simpliciti_flag;
uint8_t radio_simpliciti;           /* drivers/radio.c forwards the ISR */
unsigned char rf_frequoffset;      /* radio frequency offset, 0 */
extern uint8_t sInit_done;

uint8_t rflink_id;

uint8_t rflink_open(uint8_t tries)
{
    addr_t addr;
    uint8_t i, pwr, phase = 0;
    linkID_t lid;

    radio_simpliciti = 1;
    BSP_InitBoard();
    for (i = 0; i < NET_ADDR_SIZE; i++)
        addr.addr[i] = simpliciti_ed_address[i];
    SMPL_Ioctl(IOCTL_OBJ_ADDR, IOCTL_ACT_SET, &addr);

    for (i = 0; i < tries; i++) {
        if (phase == 0) {
            if (SMPL_Init(0) == SMPL_SUCCESS) {
                phase = 1;
                pwr = IOCTL_LEVEL_2;
                SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_SETPWR, &pwr);
            }
        } else if (SMPL_Link(&lid) == SMPL_SUCCESS) {
            rflink_id = lid;
            return 1;
        }
        NWK_DELAY(1000);
        wdt_poll();
        radio_anim_step();          /* the arcs while linking */
    }
    rflink_close();
    return 0;
}

void rflink_close(void)
{
    /* the driver's close_radio() is not used: after the stack's sleep
       (SXOFF) its radio_reset() hangs (watchdog reset). The stack wakes
       the radio its own way, then it is powered down as at boot. */
    if (!radio_simpliciti)
        return;
    SMPL_Ioctl(IOCTL_OBJ_RADIO, IOCTL_ACT_RADIO_AWAKE, 0);
    RF1AIE = 0;
    RF1AIFG = 0;
    sInit_done = 0;
    radio_simpliciti = 0;
    radio_powerdown();
    /* the stack's delay used Timer1, give it back to the buzzer */
    TA1CTL = TACLR | TASSEL__SMCLK | MC__STOP;
    TA1CCTL0 = OUTMOD_4;
}

#endif /* USE_SIMPLICITI */
