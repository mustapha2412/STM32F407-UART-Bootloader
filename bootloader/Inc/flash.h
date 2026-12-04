/*
 * flash.h
 *
 *  Created on: Dec 3, 2026
 *      Author: USER
 */

#ifndef FLASH_H
#define FLASH_H

#include <stdint.h>

/* ============================================================
 * flash.h
 * Flash controller driver (RM0090, section 3).
 * ============================================================ */

/* Unlock the flash controller (write the 2 keys in FLASH_KEYR).
 * Does nothing if it is already unlocked. */
void flash_unlock(void);

/* Lock the flash controller again (LOCK = 1 in FLASH_CR). */
void flash_lock(void);

/* Returns 1 if the flash controller is locked, 0 if unlocked. */
uint8_t flash_is_locked(void);

/* Erase one sector (FLASH_FIRST_APP_SECTOR to FLASH_LAST_SECTOR only).
 * The controller must be unlocked first (flash_unlock).
 * Returns 1 if the erase succeeded, 0 if it was refused or failed. */
uint8_t flash_erase_sector(uint8_t sector);

/* Program one 32-bit word at 'address' (application zone only,
 * multiple of 4, already erased). The controller must be unlocked.
 * Reads the word back to check it.
 * Returns 1 if the word was written correctly, 0 otherwise. */
uint8_t flash_program_word(uint32_t address, uint32_t value);

#endif /* FLASH_H */
