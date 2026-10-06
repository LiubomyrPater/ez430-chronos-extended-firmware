/**
    modules/level.c: spirit level with the BMA250 accelerometer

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

/* The watch lies on its back. Line 1: tilt along the 12-6 o'clock axis
   (sensor Y), line 2: along the 9-3 o'clock axis (sensor X), in mm/m
   (1 mm/m = 0.057 degrees), with sign.

   Calibration (long NUM), on any flat surface, as often as needed (e.g.
   after the back cover was off): CAL1 measures, then CAL2 asks to turn the
   watch by 180 degrees on the same spot and press NUM; the mean of both
   readings is the offset of the sensor, the tilt of the surface cancels
   out. Each step waits 2 s for the button press to calm down and averages
   2 s. The offset is kept in info flash segment D. */

#include "messagebus.h"
#include "menu.h"

#include "drivers/display.h"
#include "drivers/timer.h"
#include "drivers/buzzer.h"
#include "drivers/bmp_as.h"

#ifdef CONFIG_MOD_ACCELEROMETER
/* the fork's ACC module drives the same SPI and power pins with the
   CMA3000 driver of the black PCB */
#error "LEVEL and the Accelerometer module cannot be enabled together"
#endif

#define SAMPLE_MS       125     /* 8 samples per second */
#define FILTER_SHIFT    3       /* moving average over ~8 samples (1 s) */
#define SETTLE          16      /* samples to wait after a button press */
#define AVERAGE         16      /* samples averaged for calibration */
#define BEEP_AXIS       1       /* beep only for sensor Y: 12-6 o'clock */
#define LEVEL_MM        3       /* beep when the axis is within this */
#define UNLEVEL_MM      6       /* ... and again after leaving this */
#define MIN_Z           (180 * 16)  /* about 0.7 g: lying on its back */

/* info flash segment D: magic, X and Y offset (counts * 16) */
#define CAL_ADDR        ((volatile int16_t *)0x1800)
#define CAL_MAGIC       0x4C56  /* "LV" */

enum level_state { MEASURE, CAL1, CAL1_DONE, CAL2 };

static enum level_state state;
static uint8_t level_ok;
static uint8_t level_beeped;
static uint8_t count;           /* samples in the current calibration step */
static int16_t f[3];            /* filtered values, counts * 16 */
static int32_t sum[2];          /* calibration sums, counts * 16 */
static int16_t cal1[2];
static int16_t offset[2];       /* sensor offset, counts * 16 */

static note level_beep[2] = {0x1931, 0x000F};

static void cal_load(void)
{
    if (CAL_ADDR[0] == CAL_MAGIC) {
        offset[0] = CAL_ADDR[1];
        offset[1] = CAL_ADDR[2];
    } else {
        offset[0] = offset[1] = 0;
    }
}

static void cal_save(void)
{
    volatile int16_t *p = CAL_ADDR;

    __disable_interrupt();
    FCTL3 = FWKEY;                  /* unlock */
    FCTL4 = FWKEY;                  /* info memory not locked */
    FCTL1 = FWKEY | ERASE;
    *p = 0;                         /* dummy write erases the segment */
    FCTL1 = FWKEY | WRT;
    p[1] = offset[0];
    p[2] = offset[1];
    p[0] = CAL_MAGIC;               /* last: valid only when complete */
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    __enable_interrupt();
}

/* tilt in mm/m of axis i, small angle: 1000 * a / g */
static int16_t tilt(uint8_t i, int16_t z)
{
    int32_t t = (int32_t)(f[i] - offset[i]) * 1000 / z;

    if (t > 999)
        t = 999;
    else if (t < -999)
        t = -999;
    return t;
}

static void level_display(void)
{
    int16_t z = f[2] < 0 ? -f[2] : f[2];
    int16_t t[2], a;

    if (!level_ok) {
        display_chars(0, LCD_SEG_L1_3_0, " ERR", SEG_SET);
        display_clear(0, 2);
        return;
    }

    switch (state) {
    case CAL1:
    case CAL2:
        display_chars(0, LCD_SEG_L1_3_0, state == CAL1 ? "CAL1" : "CAL2",
                      SEG_SET);
        display_chars(0, LCD_SEG_L2_3_0, "----", SEG_SET);
        return;
    case CAL1_DONE:
        /* turn by 180 degrees, then NUM */
        display_chars(0, LCD_SEG_L1_3_0, "CAL2", SEG_SET);
        display_chars(0, LCD_SEG_L2_3_0, " 180", SEG_SET);
        return;
    default:
        break;
    }

    if (z < MIN_Z) {
        /* not lying on its back */
        display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
        display_chars(0, LCD_SEG_L2_3_0, "----", SEG_SET);
        level_beeped = 0;
        return;
    }

    t[0] = tilt(0, z);
    t[1] = tilt(1, z);
    _printf(0, LCD_SEG_L1_3_0, "%3s", t[1]);    /* 12-6 o'clock */
    _printf(0, LCD_SEG_L2_3_0, "%3s", t[0]);    /* 9-3 o'clock */

    /* beep when level along the 12-6 o'clock axis only */
    a = t[BEEP_AXIS] < 0 ? -t[BEEP_AXIS] : t[BEEP_AXIS];
    if (a <= LEVEL_MM) {
        if (!level_beeped) {
            level_beeped = 1;
            buzzer_play(level_beep);
        }
    } else if (a > UNLEVEL_MM) {
        level_beeped = 0;
    }
}

/* start a calibration step: wait for the watch to calm down, then sum */
static void cal_step(enum level_state s)
{
    state = s;
    count = 0;
    sum[0] = sum[1] = 0;
    level_display();
}

static void level_sample(enum sys_message msg)
{
    int16_t v[3];
    uint8_t i;

    if (!level_ok || !bmp_as_read(&v[0], &v[1], &v[2])) {
        level_ok = 0;
        level_display();
        return;
    }

    for (i = 0; i < 3; i++)
        f[i] += ((v[i] << 4) - f[i]) >> FILTER_SHIFT;

    if (state == CAL1 || state == CAL2) {
        if (++count > SETTLE) {
            sum[0] += v[0] << 4;
            sum[1] += v[1] << 4;
        }
        if (count < SETTLE + AVERAGE)
            return;

        sum[0] /= AVERAGE;
        sum[1] /= AVERAGE;
        if (state == CAL1) {
            cal1[0] = sum[0];
            cal1[1] = sum[1];
            state = CAL1_DONE;
        } else {
            /* reading = offset + tilt, turned: offset - tilt */
            offset[0] = (cal1[0] + sum[0]) / 2;
            offset[1] = (cal1[1] + sum[1]) / 2;
            cal_save();
            state = MEASURE;
            level_beeped = 1;   /* no second beep right away */
        }
        buzzer_play(level_beep);
    }

    level_display();
}

/* long NUM: start (or restart) the calibration */
static void level_num_long(void)
{
    if (level_ok)
        cal_step(CAL1);
}

/* NUM: second calibration step after turning the watch */
static void level_num(void)
{
    if (state == CAL1_DONE)
        cal_step(CAL2);
}

static void level_activate(void)
{
    int16_t v[3] = {0, 0, 0};
    uint8_t i;

    display_chars(0, LCD_SEG_L1_3_0, "----", SEG_SET);
    display_chars(0, LCD_SEG_L2_3_0, "----", SEG_SET);

    cal_load();
    state = MEASURE;
    level_beeped = 0;
    level_ok = bmp_as_start(BMP_AS_RANGE_2G, BMP_AS_BW_8HZ)
               && bmp_as_read(&v[0], &v[1], &v[2]);
    for (i = 0; i < 3; i++)
        f[i] = v[i] << 4;

    sys_messagebus_register(&level_sample, SYS_MSG_TIMER_PROG);
    timer0_create_prog_timer(SAMPLE_MS);
    level_display();
}

static void level_deactivate(void)
{
    timer0_destroy_prog_timer();
    sys_messagebus_unregister_all(&level_sample);
    bmp_as_stop();
    display_clear(0, 1);
    display_clear(0, 2);
}

void mod_level_init(void)
{
    menu_add_entry("LEVEL",
                   NULL,
                   NULL,
                   &level_num,
                   NULL,
                   &level_num_long,
                   NULL,
                   &level_activate,
                   &level_deactivate);
}
