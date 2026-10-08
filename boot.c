/**
    boot.c: Openchronos-ng on boot wireless updater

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

/*
   Developer note: I thought about using SYSRIVECT, to override the
    interrupt handler of PORT2 (buttons). This would allow temporarily
    replacing the interrupt vector in RAM at boot, providing button
    interrupts needed to wake up the system from low power.
    Unfortunately this would require to modify the linker script to
    reserve 128 bytes at the TOP of the RAM for the new interrupt vector.
    Since we are not handling watchdog timer interrupts in the main program,
    I thought we could use it as a source of external events to wakeup the
    CPU from low power mode and check buttons state.
*/


#include "openchronos.h"
#include "boot.h"
#include "drivers/pmm.h"
#include "drivers/wdt.h"
#include "drivers/rtca.h"

/* kept in RAM over a reset (.noinit, not cleared at start) */
#define BOOT_MAGIC      0x4254  /* "BT" */
#define BOOT_MAX_SKIPS  3       /* crashes in a row before BOOT waits */

static volatile struct {
    uint16_t magic;
    uint8_t wait;               /* RESET entry asked for the BOOT screen */
    uint8_t skips;              /* resets without BOOT, not yet running */
} boot_state __attribute__((section(".noinit")));

#ifdef CONFIG_MOD_RESETLOG
#define RESET_LOG_MAGIC 0x524C  /* "RL" */

volatile struct reset_log reset_log __attribute__((section(".noinit")));

void reset_log_clear(void)
{
    reset_log.next = 0;
    reset_log.count = 0;
    reset_log.magic = RESET_LOG_MAGIC;
}

/* the cause of this reset (highest priority one, reading SYSRSTIV clears
   it) with the time, after the RTC has been restored */
static void reset_log_record(uint8_t time_ok)
{
    volatile struct reset_entry *e;
    uint16_t cause = SYSRSTIV;

    while (SYSRSTIV)
        ;                           /* clear the other pending causes */

    if (reset_log.magic != RESET_LOG_MAGIC
        || reset_log.next >= RESET_LOG_LEN)
        reset_log_clear();

    e = &reset_log.entries[reset_log.next];
    e->cause = cause;
    if (time_ok) {
        e->day = RTCDAY;
        e->hour = RTCHOUR;
        e->min = RTCMIN;
    } else {
        e->day = e->hour = e->min = 0xff;
    }
    reset_log.next = (reset_log.next + 1) % RESET_LOG_LEN;
    if (reset_log.count < 255)
        reset_log.count++;
}
#endif

void boot_request_wait(void)
{
    boot_state.magic = BOOT_MAGIC;
    boot_state.wait = 1;
}

void boot_running(void)
{
    boot_state.magic = BOOT_MAGIC;
    boot_state.wait = 0;
    boot_state.skips = 0;
}

/* Entry point of of the Flash Updater in BSL memory */
#define CALL_RFSBL()   ((void (*)())0x1000)()

#define ALL_BUTTONS         0x1F
#define PORTS_BTN_DOWN_PIN (BIT0)

/* Date and time of flashing. contrib/ChronosTool.py finds this structure by
   its magic and fills in the time right before sending it. It is placed in
   its own section at the top of flash (see CMakeLists.txt), so it is sent
   after all code, just before the interrupt vectors. When flashed by other
   means the fields stay 0xff. */
struct flash_time {
    char magic[8];
    uint16_t year;
    uint8_t mon;
    uint8_t day;
    uint8_t dow;
    uint8_t hour;
    uint8_t min;
    uint8_t sec;
    uint16_t applied;   /* 0xffff until the time has been applied once */
};

static const struct flash_time flash_time
    __attribute__((used, aligned(2), section(".flash_time"))) = {
    .magic = { 'O', 'C', 'R', 'F', 'T', 'I', 'M', 'E' },
    .year = 0xffff,
    .mon = 0xff,
    .day = 0xff,
    .dow = 0xff,
    .hour = 0xff,
    .min = 0xff,
    .sec = 0xff,
    .applied = 0xffff,
};

/* Start the RTC with the time of flashing, only on the first boot after
   flashing. rtca_init() keeps the RTC running if it was started here. */
static uint8_t apply_flash_time(void)
{
    /* volatile: the contents are patched after compilation */
    volatile struct flash_time *ft = (volatile struct flash_time *)&flash_time;

    if (ft->year == 0xffff || ft->applied != 0xffff)
        return 0;

    /* calendar mode (resets the time registers), hold */
    RTCCTL01 = RTCMODE | RTCHOLD;

    RTCSEC = ft->sec;
    RTCMIN = ft->min;
    RTCHOUR = ft->hour;
    RTCDAY = ft->day;
    RTCDOW = ft->dow;
    RTCMON = ft->mon;
    RTCYEARL = ft->year & 0xff;
    RTCYEARH = ft->year >> 8;

    RTCCTL01 &= ~RTCHOLD;

    /* mark as applied, flash bits can be cleared without erasing */
    FCTL3 = FWKEY;
    FCTL1 = FWKEY | WRT;
    ft->applied = 0;
    FCTL1 = FWKEY;
    FCTL3 = FWKEY | LOCK;
    return 1;
}

/* wait on the BOOT screen? Not after an unexpected reset with the time
   kept: start the firmware right away so the alarms still ring */
static uint8_t boot_must_wait(uint8_t flashed)
{
    uint8_t time_ok = rtca_restore_saved();

#ifdef CONFIG_MOD_RESETLOG
    reset_log_record(time_ok);
#endif

    if (boot_state.magic != BOOT_MAGIC) {
        /* battery change or first start: RAM is new */
        boot_state.magic = BOOT_MAGIC;
        boot_state.wait = 0;
        boot_state.skips = 0;
        return 1;
    }
    if (flashed || !time_ok || boot_state.wait
        || boot_state.skips >= BOOT_MAX_SKIPS) {
        boot_state.wait = 0;
        boot_state.skips = 0;
        return 1;
    }
    boot_state.skips++;
    return 0;
}


void initialize_aclk()
{
    /* Select XIN, XOUT on P5.0 and P5.1 */
    P5SEL |= 0x03;

    /* XT1 On, Highest drive strength */
    UCSCTL6 &= ~XT1OFF;

    /* Internal load cap */
    UCSCTL6 |= XCAP_3;

    /* Select XT1 as FLL reference */
    UCSCTL3 = SELA__XT1CLK;

    /* Set ACLK source to XT1CLK, set SMCLK to DCOCLKDIV, set MCLK to DCOCLKDIV, Enable the FLL control loop */
    UCSCTL4 = SELA__XT1CLK | SELS__DCOCLKDIV | SELM__DCOCLKDIV;
}

void initialize_cpu_12mhz()
{
    /* Disable the FLL control loop */
    _BIS_SR(SCG0);

    /* Set lowest possible DCOx, MODx */
    UCSCTL0 = 0x0000;

    /* Select suitable range */
    UCSCTL1 = DCORSEL_5;

    /* Set DCO Multiplier */
    UCSCTL2 = FLLD_1 + 0x16E; // (32768 * 0x16e) almost 12 mhz
    _BIC_SR(SCG0);

    /* Worst-case settling time for the DCO when the DCO range bits have been
    changed is n x 32 x 32 x f_MCLK / f_FLL_reference. See UCS chapter in 5xx
    UG for optimization.
    32 x 32 x 12 MHz / 32,768 Hz = 250000 = MCLK cycles for DCO to settle */
    __delay_cycles(375000);

    /* Loop until XT1 & DCO stabilizes, use do-while to insure that
    body is executed at least once */
    do {
        UCSCTL7 &= ~(XT2OFFG + XT1LFOFFG + XT1HFOFFG + DCOFFG);

        /* Clear fault flags */
        SFRIFG1 &= ~OFIFG;
    } while ((SFRIFG1 & OFIFG));
}

void initialize_buttons()
{
    /* Set button ports to input */
    P2DIR &= ~ALL_BUTTONS;

    /* Enable internal pull-downs */
    P2OUT &= ~ALL_BUTTONS;
    P2REN |= ALL_BUTTONS;
}

void initialize_lcd()
{
    /* clear entire display memory */
    LCDBMEMCTL |= LCDCLRBM + LCDCLRM;

    /* flickers in the sun */
    /* LCD_FREQ = ACLK/12/8 = 341.3Hz */

    /* still flickers in the sun, when watch is moving */
    /* LCD_FREQ = ACLK/10/8 = 409.6Hz */

    /* no flickering */
    /* LCD_FREQ = ACLK/8/8 = 512Hz */
    /* Frame frequency = 512Hz/2/4 = 64Hz, LCD mux 4, LCD on */
    LCDBCTL0 = (LCDDIV0 + LCDDIV1 + LCDDIV2)
             | (LCDPRE0 + LCDPRE1) | LCD4MUX | LCDON;

    /* LCB_BLK_FREQ = ACLK/8/2048 = 2Hz */
    LCDBBLKCTL = LCDBLKPRE1 | LCDBLKDIV0 | LCDBLKDIV1
               | LCDBLKDIV2 | LCDBLKMOD0;

    /* I/O to COM outputs */
    P5SEL |= (BIT5 | BIT6 | BIT7);
    P5DIR |= (BIT5 | BIT6 | BIT7);

    /* Activate LCD output */
    /* Select LCD segments S0-S15 */
    LCDBPCTL0 = 0xFFFF;
    /* Select LCD segments int16_t-S22 */
    LCDBPCTL1 = 0x00FF;

#ifdef USE_LCD_CHARGE_PUMP
    /* Charge pump voltage generated internally,
       internal bias (V2-V4) generation */
    LCDBVCTL = LCDCPEN | VLCD_2_72;
#endif
}

void jump_to_rfbsl()
{
    /* clear display memory (useful to know if rfbsl failed) */
    LCDBMEMCTL |= LCDCLRBM + LCDCLRM;

    /* finally jump to the BSL memory address */
    CALL_RFSBL();
}


/* the BOOT screen; a normal function (crt_0042 is naked, no locals and
   no return there) */
static void __attribute__((noinline)) boot_menu(void)
{
    /* Set time of flashing (RTC runs from ACLK, which is stable now) */
    uint8_t flashed = apply_flash_time();

    if (!boot_must_wait(flashed)) {
        /* DOWN held during the reset still enters the radio updater */
        __delay_cycles(12000);      /* 1 ms for the pull-downs */
        if ((P2IN & ALL_BUTTONS) == PORTS_BTN_DOWN_PIN)
            jump_to_rfbsl();
        WDTCTL = WDTPW | WDTHOLD;
        SFRIE1 &= ~WDTIE;
        return;
    }

    /* Enable global interrupts */
    __enable_interrupt();

    /* loop if no button is pressed, enter RFBSL if down button is pressed */
    do {
        _BIS_SR(LPM3_bits | GIE);
        __no_operation();

        if ((P2IN & ALL_BUTTONS) == PORTS_BTN_DOWN_PIN)
            jump_to_rfbsl();

    } while ((P2IN & ALL_BUTTONS) == 0);

    /* Disable them again, they will be re-enabled later on in main() */
    __disable_interrupt();
}

/* put bootmenu in the crt_0042 section which is executed before main */
__attribute__((naked, section(".crt_0042"), used))
static void crt_0042(void)
{
    wdt_stop();

    /* Configure PMM */
    SetVCore(3);

    /* Set global high power request enable */
    {
        PMMCTL0_H  = 0xA5;
        PMMCTL0_L |= PMMHPMRE;
        PMMCTL0_H  = 0x00;
    }

    /* Enable 32kHz ACLK */
    initialize_aclk();

    /* Configure CPU clock for 12MHz */
    initialize_cpu_12mhz();

    /* Configure buttons for input */
    initialize_buttons();

    /* Initialize LCD */
    initialize_lcd();

    /* Write 'boot' to the screen without using display functions */
    LCDM2 = 199; /* 'b' */
    LCDM3 = 198; /* 'o' */
    LCDM4 = 198; /* 'o' */
    LCDM6 = 135; /* 't' */

    /* configure watchdog interrupt timer, used for polling buttons */
    {
        /* ACLK timer source, 250ms timer mode, resume watchdog */
        WDTCTL = WDT_ADLY_250;

        /* Enable watchdog timer interrupts */
        SFRIE1 |= WDTIE;
    }

    boot_menu();
}

__attribute__((interrupt(WDT_VECTOR)))
void WDT_ISR(void)
{
    /* exit from LPM3 after interrupt */
    _BIC_SR_IRQ(LPM3_bits);
}

