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
   (sensor Y), line 2: along the 9-3 o'clock axis (sensor X, + when 3 is
   higher), in mm/m (1 mm/m = 0.057 degrees), with sign.

   Calibration (long NUM), on any flat surface, as often as needed (e.g.
   after the back cover was off): CAL1 measures, then CAL2 asks to turn the
   watch by 180 degrees on the same spot and press NUM; the mean of both
   readings is the offset of the sensor, the tilt of the surface cancels
   out. Each step waits 4 s (line 2 fills with one dash per second, time to
   put the watch down) and then averages 4 s (the dashes blink). The
   offset is kept in info flash segment D. */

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

#define RATE            16      /* samples per second (8 until 2026-10-15:
                                   twice the samples, ~1.4x less noise) */
#define SAMPLE_MS       (1000 / RATE)
/* Two low pass filters per axis. A fast one (~8 samples, 0.5 s) only
   detects movements. The shown one starts fast after a movement and gets
   slower step by step while the watch lies still, up to ~128 samples (8 s).
   When the two differ by more than SNAP the watch was moved: the shown
   filter takes the fast value and starts over.
   The sensor runs with 31 Hz bandwidth, not its quietest 8 Hz: one count
   is 3.9 mm/m, and with too little noise every reading is the same count,
   so averaging cannot find the value between two counts (a fixed error
   of up to 2 mm/m per reading, seen on the watch 2026-10-15). The noise
   of 31 Hz spreads the readings over neighbouring counts and the long
   average finds the value between them. */
#define SHIFT_FAST      3       /* 8 samples, 0.5 s */
#define SHIFT_SLOW      7       /* 128 samples, 8 s */
#define CALM_STEP       RATE    /* one slower step per second lying still */
#define SNAP            (3 << 9)    /* 1.5 counts, filter units (counts << 10) */
#define SHOW_STEP       2       /* the shown value changes only when the
                                   new one is this many mm/m away (hides
                                   the last digit flickering) */
#define SETTLE          (4 * RATE)  /* samples to wait after a button press
                                   (4 s: time to put the watch down) */
#define AVERAGE         (8 * RATE)  /* samples averaged for calibration (8 s) */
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
static int32_t acc[3];          /* shown filter, counts * 1024 */
static int32_t accf[3];         /* fast filter, counts * 1024 */
static uint8_t shift = SHIFT_FAST;
static uint8_t calm;
static int16_t shown[2];        /* values on the display, mm/m */
static uint8_t shown_ok;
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

/* a / b rounded to the nearest, the same way for both signs (C division
   cuts towards zero and >> towards minus: both made the values
   asymmetric, positive ones up to ~0.7 mm/m smaller than the negative
   ones, found 2026-10-15) */
static int32_t div_round(int32_t a, int32_t b)
{
    return (a < 0 ? a - b / 2 : a + b / 2) / b;
}

/* low pass step: acc moves 1/2^sh of the way to target, rounded */
static int32_t lp(int32_t acc, int32_t target, uint8_t sh)
{
    return acc + div_round(target - acc, (int32_t)1 << sh);
}

/* tilt in mm/m of axis i, small angle: 1000 * a / g */
static int16_t tilt(uint8_t i, int16_t z)
{
    int32_t t = div_round((int32_t)(f[i] - offset[i]) * 1000, z);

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

    /* AVG blinks while the average still gets longer, steady when done */
    display_symbol(0, LCD_SYMB_AVERAGE, SEG_OFF | BLINK_OFF);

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
        if (count < SETTLE) {
            /* waiting: one more dash per second */
            display_chars(0, LCD_SEG_L2_3_0,
                          &"----    "[3 - count / RATE], SEG_SET);
            display_chars(0, LCD_SEG_L2_3_0, NULL, BLINK_OFF);
        } else {
            /* measuring: all dashes blink */
            display_chars(0, LCD_SEG_L2_3_0, "----", SEG_SET);
            display_chars(0, LCD_SEG_L2_3_0, NULL, BLINK_ON);
        }
        return;
    case CAL1_DONE:
        /* turn by 180 degrees, then NUM */
        display_chars(0, LCD_SEG_L2_3_0, NULL, BLINK_OFF);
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
        shown_ok = 0;
        return;
    }

    t[0] = tilt(0, z);
    t[1] = tilt(1, z);
    for (a = 0; a < 2; a++) {
        int16_t d = t[a] - shown[a];

        /* the step hides the flicker while it settles; once the filter is
           at its slowest the exact value is shown, so the last shown
           value does not lag behind on the side the watch came from */
        if (!shown_ok || d >= SHOW_STEP || d <= -SHOW_STEP
            || shift == SHIFT_SLOW)
            shown[a] = t[a];
        t[a] = shown[a];
    }
    shown_ok = 1;
    display_symbol(0, LCD_SYMB_AVERAGE,
                   SEG_ON | (shift < SHIFT_SLOW ? BLINK_ON : BLINK_OFF));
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
    uint8_t i, moved = 0;

    if (!level_ok || !bmp_as_read(&v[0], &v[1], &v[2])) {
        level_ok = 0;
        level_display();
        return;
    }

    for (i = 0; i < 3; i++) {
        int32_t d;

        accf[i] = lp(accf[i], (int32_t)v[i] << 10, SHIFT_FAST);
        d = accf[i] - acc[i];
        if (d > SNAP || d < -SNAP)
            moved = 1;
    }
    if (moved) {
        /* start over from the fast values */
        for (i = 0; i < 3; i++)
            acc[i] = accf[i];
        shift = SHIFT_FAST + 1;
        calm = 0;
    }
    if (shift < SHIFT_SLOW && ++calm >= CALM_STEP) {
        shift++;
        calm = 0;
    }
    for (i = 0; i < 3; i++) {
        acc[i] = lp(acc[i], (int32_t)v[i] << 10, shift);
        f[i] = div_round(acc[i], 64);
    }

    if (state == CAL1 || state == CAL2) {
        if (++count > SETTLE) {
            sum[0] += v[0] << 4;
            sum[1] += v[1] << 4;
        }
        if (count < SETTLE + AVERAGE) {
            if (count % RATE == 0)  /* next dash / start blinking */
                level_display();
            return;
        }
        display_chars(0, LCD_SEG_L2_3_0, NULL, BLINK_OFF);

        sum[0] = div_round(sum[0], AVERAGE);
        sum[1] = div_round(sum[1], AVERAGE);
        if (state == CAL1) {
            cal1[0] = sum[0];
            cal1[1] = sum[1];
            state = CAL1_DONE;
        } else {
            /* reading = offset + tilt, turned: offset - tilt */
            offset[0] = div_round(cal1[0] + sum[0], 2);
            offset[1] = div_round(cal1[1] + sum[1], 2);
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
    level_ok = bmp_as_start(BMP_AS_RANGE_2G, BMP_AS_BW_31HZ)
               && bmp_as_read(&v[0], &v[1], &v[2]);
    for (i = 0; i < 3; i++) {
        acc[i] = accf[i] = (int32_t)v[i] << 10;
        f[i] = v[i] << 4;
    }
    shift = SHIFT_FAST;
    calm = 0;
    shown_ok = 0;

    sys_messagebus_register(&level_sample, SYS_MSG_TIMER_PROG);
    timer0_create_prog_timer(SAMPLE_MS);
    level_display();
}

static void level_deactivate(void)
{
    timer0_destroy_prog_timer();
    sys_messagebus_unregister_all(&level_sample);
    bmp_as_stop();
    display_chars(0, LCD_SEG_L2_3_0, NULL, BLINK_OFF);
    display_symbol(0, LCD_SYMB_AVERAGE, SEG_OFF | BLINK_OFF);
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
