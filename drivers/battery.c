/**
    battery.c: battery voltage measurement driver

    Copyright (C) 2012 Matthew Excell <matt@excellclan.com>
    Copyright (C) 2012 Angelo Arrifano <miknix@gmail.com>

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

/***************************************************************************

    Copyright (C) 2009 Texas Instruments Incorporated - http://www.ti.com/


      Redistribution and use in source and binary forms, with or without
      modification, are permitted provided that the following conditions
      are met:

        Redistributions of source code must retain the above copyright
        notice, this list of conditions and the following disclaimer.

        Redistributions in binary form must reproduce the above copyright
        notice, this list of conditions and the following disclaimer in the
        documentation and/or other materials provided with the
        distribution.

        Neither the name of Texas Instruments Incorporated nor the names of
        its contributors may be used to endorse or promote products derived
        from this software without specific prior written permission.

      THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
      "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
      LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
      A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
      OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
      SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
      LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
      DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
      THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
      (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
      OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

****************************************************************************/
#include "openchronos.h"

#include "display.h"
#include "battery.h"

#include "ports.h"
#include "adc12.h"

struct _battery_info battery_info;

/* warning level, see battery_level() */
static uint8_t battery_lvl;

/* thresholds in 10 mV, with 50 mV hysteresis when the voltage recovers */
#ifndef CONFIG_BATTERY_WARN_VOLTAGE
#define CONFIG_BATTERY_WARN_VOLTAGE 260
#endif
#ifndef CONFIG_BATTERY_CRITICAL_VOLTAGE
#define CONFIG_BATTERY_CRITICAL_VOLTAGE 230
#endif
#define BATTERY_HYSTERESIS 5

/* Remaining capacity of a CR2032 over its voltage at a light load (as in
   the watch), approximated from typical manufacturer discharge curves: the
   voltage stays at 2.9-2.8 V for most of the life and drops quickly at the
   end. Voltage in 10 mV, percent; linear interpolation in between. Only an
   estimate: the curve also depends on temperature, load and brand. */
static const struct {
    uint16_t voltage;
    uint8_t percent;
} battery_curve[] = {
    { 300, 100 },
    { 290,  80 },
    { 285,  50 },
    { 280,  30 },
    { 275,  20 },
    { 260,  10 },
    { 240,   5 },
    { 200,   0 },
};

uint8_t battery_percent(uint16_t voltage)
{
    uint8_t i;

    if (voltage >= battery_curve[0].voltage)
        return 100;

    for (i = 1; i < sizeof(battery_curve) / sizeof(battery_curve[0]); i++) {
        if (voltage >= battery_curve[i].voltage) {
            uint16_t v_hi = battery_curve[i - 1].voltage;
            uint16_t v_lo = battery_curve[i].voltage;
            uint8_t p_hi = battery_curve[i - 1].percent;
            uint8_t p_lo = battery_curve[i].percent;

            return p_lo + (uint16_t)(p_hi - p_lo) * (voltage - v_lo) / (v_hi - v_lo);
        }
    }
    return 0;
}

uint8_t battery_level(void)
{
    return battery_lvl;
}

void battery_init(void)
{
    /* Start with battery voltage estimate of full and avoid low
      battery warnings until the first measurement. */
    battery_info.voltage = BATTERY_FULL_THRESHOLD;
}

/* single measurement of the battery voltage in 10 mV */
static uint16_t battery_read(void)
{
    uint16_t voltage = adc12_single_conversion(REFVSEL_1,
            ADC12SHT0_10, ADC12INCH_11);

    /* Convert ADC value to "x.xx V"
     Ideally we have A11=0->AVCC=0V ... A11=4095(2^12-1)->AVCC=4V
     --> (A11/4095)*4V=AVCC --> AVCC=(A11*4)/4095 */
    voltage = (voltage << 2) / 41;

    /* Correct measured voltage with calibration value */
    return voltage + battery_info.offset;
}

/* warning level with hysteresis, so it goes back if the voltage recovers
   (e.g. after cold); shown by the clock module */
static void battery_update_level(uint16_t voltage)
{
    if (voltage < CONFIG_BATTERY_CRITICAL_VOLTAGE)
        battery_lvl = BATTERY_LEVEL_CRITICAL;
    else if (voltage < CONFIG_BATTERY_WARN_VOLTAGE) {
        if (battery_lvl != BATTERY_LEVEL_CRITICAL ||
            voltage >= CONFIG_BATTERY_CRITICAL_VOLTAGE + BATTERY_HYSTERESIS)
            battery_lvl = BATTERY_LEVEL_LOW;
    } else if (battery_lvl == BATTERY_LEVEL_OK ||
               voltage >= CONFIG_BATTERY_WARN_VOLTAGE + BATTERY_HYSTERESIS) {
        battery_lvl = BATTERY_LEVEL_OK;
    }
}

/* Voltage under load: the backlight LED (a few mA) is switched on during
   the measurement (about 0.25 s). A weak or old cell drops much more under
   load than at rest, so the remaining capacity and the warning are based
   on this value. */
void battery_load_measurement(void)
{
    uint8_t was_on = P2DIR & PORTS_BTN_BL_PIN;
    uint16_t voltage;

    P2OUT |= PORTS_BTN_BL_PIN;
    P2DIR |= PORTS_BTN_BL_PIN;

    voltage = battery_read();

    /* leave the backlight as it was (it may be on for the user) */
    if (!was_on) {
        P2OUT &= ~PORTS_BTN_BL_PIN;
        P2DIR &= ~PORTS_BTN_BL_PIN;
    }

    /* Discard values that are clearly outside the measurement range */
    if (voltage > BATTERY_HIGH_THRESHOLD)
        return;

    battery_info.load_voltage = voltage;
    battery_update_level(voltage);
}

/* Voltage at rest (no extra load): average of 4 measurements (about 1 s)
   to reduce the noise of +-10 mV of a single one */
void battery_measurement(void)
{
    uint16_t voltage = 0;
    uint8_t i;

    for (i = 0; i < 4; i++) {
        uint16_t v = battery_read();

        /* Discard values that are clearly outside the measurement range */
        if (v > BATTERY_HIGH_THRESHOLD)
            return;
        voltage += v;
    }
    voltage = (voltage + 2) / 4;

    battery_info.voltage = voltage;

    /* no load measurement available (load test disabled): use this one */
    if (!battery_info.load_voltage)
        battery_update_level(voltage);
}

/* voltage the remaining capacity is based on */
uint16_t battery_capacity_voltage(void)
{
    return battery_info.load_voltage ? battery_info.load_voltage
                                     : battery_info.voltage;
}
