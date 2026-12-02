/*
 * chip.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef CHIP_H
#define CHIP_H

#include <stdint.h>

/* ============================================================
 * chip.h
 * Information about the STM32 chip itself.
 * ============================================================ */

/* Read the chip's ID register (DBGMCU_IDCODE):
 * bits 11:0 = DEV_ID (0x413 on the F407), bits 31:16 = REV_ID. */
uint32_t chip_get_idcode(void);
/* Read the RDP (read protection) option byte, FLASH_OPTCR bits 15:8:
 * 0xAA = level 0, 0xCC = level 2, any other value = level 1. */
uint8_t chip_get_rdp(void);

#endif /* CHIP_H */
