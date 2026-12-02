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
uint8_t chip_get_rdp(void)
{
    /* FLASH_OPTCR bits 15:8 = RDP byte (copied from the option bytes
     * at reset). We only READ it: never change it here. */
    return (uint8_t)((FLASH->OPTCR >> 8) & 0xFFU);
}
