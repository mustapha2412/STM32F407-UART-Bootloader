/*
 * chip.c
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */


/* ============================================================
 * chip.c
 * Information about the STM32 chip itself.
 * ============================================================ */

#include "stm32f407xx.h"   /* DBGMCU registers */
#include "chip.h"

uint32_t chip_get_idcode(void)
{
    /* DBGMCU_IDCODE at 0xE0042000, read-only, set by ST */
    return DBGMCU->IDCODE;
}
