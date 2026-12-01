/*
 * systick.c
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

/* ============================================================
 * systick.c
 * SysTick as a simple 1 ms tick, read by polling (no interrupt).
 * Registers: PM0214, section "SysTick timer".
 * ============================================================ */

#include "stm32f407xx.h"   /* SysTick registers */
#include "bl_config.h"     /* SYSCLK_HZ         */
#include "systick.h"       /* our own menu      */
#include "systick.h"

/* CTRL bits (private to this file) */
#define SYSTICK_CTRL_ENABLE     (1U << 0)    /* 1 = timer runs              */
#define SYSTICK_CTRL_CLKSOURCE  (1U << 2)    /* 1 = count at the CPU clock  */
#define SYSTICK_CTRL_COUNTFLAG  (1U << 16)   /* 1 = reached 0 since last read */

void systick_init(void)
{
    /* 1. Stop it while we configure it */
    SysTick->CTRL = 0U;

    /* 2. 1 ms = 16 000 counts at 16 MHz.
     *    It counts LOAD, LOAD-1, ..., 0: that's LOAD + 1 steps,
     *    so LOAD = 16 000 - 1 = 15 999 */
    SysTick->LOAD = (SYSCLK_HZ / 1000U) - 1U;

    /* 3. Writing any value to VAL resets the count to 0
     *    (and clears COUNTFLAG) */
    SysTick->VAL = 0U;

    /* 4. Start: CPU clock as source, NO interrupt (TICKINT = 0) */
    SysTick->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_ENABLE;
}

uint8_t systick_ms_passed(void)
{
    /* COUNTFLAG = 1 means the counter reached 0 at least once
     * since the last time CTRL was read -> 1 ms passed.
     * Reading CTRL clears COUNTFLAG automatically. */
    return ((SysTick->CTRL & SYSTICK_CTRL_COUNTFLAG) != 0U) ? 1U : 0U;
}

void systick_stop(void)
{
    /* Back to reset values: stopped, LOAD = 0, VAL = 0 */
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;
}
