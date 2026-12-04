/*
 * flash.c
 *
 *  Created on: Dec 3, 2026
 *      Author: USER
 */


/* ============================================================
 * flash.c
 * Flash controller driver (RM0090, section 3).
 * ============================================================ */

#include "stm32f407xx.h"   /* FLASH registers */
#include "flash.h"
#include "stm32f407xx.h"   /* FLASH registers                          */
#include "bl_config.h"     /* FLASH_FIRST_APP_SECTOR, FLASH_LAST_SECTOR */
#include "flash.h"

/* ---- Unlock keys (RM0090, FLASH_KEYR) ---- */
#define FLASH_KEY1          0x45670123U
#define FLASH_KEY2          0xCDEF89ABU

/* ---- FLASH_CR bits ---- */
#define FLASH_CR_LOCK_BIT   (1U << 31)    /* 1 = locked */
#define FLASH_CR_SER        (1U << 1)     /* 1 = sector erase mode    */
#define FLASH_CR_SNB_POS    3U            /* sector number: bits 6:3  */
#define FLASH_CR_SNB_MASK   (0xFU << 3)
#define FLASH_CR_PSIZE_MASK (3U << 8)     /* bits 9:8                 */
#define FLASH_CR_PSIZE_X32  (2U << 8)     /* 10 = 32 bits (2.7-3.6 V) */
#define FLASH_CR_STRT       (1U << 16)    /* 1 = start the erase      */
#define FLASH_CR_PG         (1U << 0)     /* 1 = program mode         */

/* ---- FLASH_SR bits ---- */
#define FLASH_SR_BSY        (1U << 16)    /* 1 = busy                 */
#define FLASH_SR_ERRORS     ((1U << 7) | (1U << 6) | (1U << 5) | \
                             (1U << 4) | (1U << 1))
                            /* PGSERR, PGPERR, PGAERR, WRPERR, OPERR  */


/* Wait until the flash controller is not busy (BSY = 0) */
static void flash_wait_not_busy(void)
{
    while ((FLASH->SR & FLASH_SR_BSY) != 0U)
    {
    }
}

uint8_t flash_is_locked(void)
{
    return ((FLASH->CR & FLASH_CR_LOCK_BIT) != 0U) ? 1U : 0U;
}

void flash_unlock(void)
{
    /* Write the keys ONLY if it is locked.
     * Writing the keys while already unlocked is a wrong sequence:
     * the chip then blocks FLASH_CR until the next reset. */
    if (flash_is_locked() == 1U)
    {
        FLASH->KEYR = FLASH_KEY1;   /* 1st key */
        FLASH->KEYR = FLASH_KEY2;   /* 2nd key, right after */
    }
}

void flash_lock(void)
{
    /* Writing 1 to LOCK locks it again (until the next 2 keys) */
    FLASH->CR |= FLASH_CR_LOCK_BIT;
}
uint8_t flash_erase_sector(uint8_t sector)
{
    /* 0. Safety: never erase the bootloader (sectors 0-1),
     *    and nothing past the last sector */
    if ((sector < FLASH_FIRST_APP_SECTOR) || (sector > FLASH_LAST_SECTOR))
    {
        return 0U;
    }

    /* The controller must be unlocked (by the caller) */
    if (flash_is_locked() == 1U)
    {
        return 0U;
    }

    /* 1. Wait until no other operation is running */
    flash_wait_not_busy();

    /* 2. Clear old error flags (write 1 to clear) */
    FLASH->SR = FLASH_SR_ERRORS;

    /* 3. Choose: 32-bit size, sector erase mode, which sector */
    FLASH->CR &= ~(FLASH_CR_PSIZE_MASK | FLASH_CR_SNB_MASK);
    FLASH->CR |= FLASH_CR_PSIZE_X32
               | FLASH_CR_SER
               | ((uint32_t)sector << FLASH_CR_SNB_POS);

    /* 4. Start the erase */
    FLASH->CR |= FLASH_CR_STRT;

    /* 5. Wait until it is finished (the CPU pauses meanwhile) */
    flash_wait_not_busy();

    /* 7. Leave sector erase mode (and clear the sector number) */
    FLASH->CR &= ~(FLASH_CR_SER | FLASH_CR_SNB_MASK);

    /* 6. Any error flag set? -> failed */
    return ((FLASH->SR & FLASH_SR_ERRORS) == 0U) ? 1U : 0U;
}
uint8_t flash_program_word(uint32_t address, uint32_t value)
{
    /* 0. Safety checks (defense in depth):
     *    - only in the application zone, never the bootloader
     *    - the 4 bytes must fit before the end of flash
     *    - address must be a multiple of 4 */
    if ((address < APP_START_ADDRESS) ||
        (address > (FLASH_END_ADDR - 4U)) ||
        ((address & 0x3U) != 0U))
    {
        return 0U;
    }

    /* The controller must be unlocked (by the caller) */
    if (flash_is_locked() == 1U)
    {
        return 0U;
    }

    /* 1. Wait until no other operation is running */
    flash_wait_not_busy();

    /* 2. Clear old error flags (write 1 to clear) */
    FLASH->SR = FLASH_SR_ERRORS;

    /* 3. Program mode, 32 bits at a time */
    FLASH->CR &= ~FLASH_CR_PSIZE_MASK;
    FLASH->CR |= FLASH_CR_PSIZE_X32 | FLASH_CR_PG;

    /* 4. Write the word: the controller programs it into flash */
    *(volatile uint32_t *)address = value;

    /* 5. Wait until it is finished (about 16 us) */
    flash_wait_not_busy();

    /* 6. Leave program mode */
    FLASH->CR &= ~FLASH_CR_PG;

    /* 7. Any error flag set? -> failed */
    if ((FLASH->SR & FLASH_SR_ERRORS) != 0U)
    {
        return 0U;
    }

    /* 8. Read the word back and compare */
    if (*(volatile uint32_t *)address != value)
    {
        return 0U;
    }

    return 1U;
}
