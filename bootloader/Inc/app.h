/*
 * app.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef APP_H
#define APP_H

#include <stdint.h>

/* ============================================================
 * app.h
 * The user application stored at APP_START_ADDRESS (0x08008000).
 * ============================================================ */

/* Check the first 2 entries of the app's vector table:
 * stack value in RAM, Reset_Handler in the app's flash zone.
 * Returns 1 if they look like a real app, 0 otherwise. */
uint8_t app_is_valid(void);

/* Start the application: load its stack pointer and jump to its
 * Reset_Handler. Never returns. */
void jump_to_app(void);

#endif /* APP_H */
