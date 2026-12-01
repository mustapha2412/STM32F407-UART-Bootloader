/*
 * systick.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

/* ============================================================
 * systick.h
 * SysTick as a simple 1 ms tick, read by polling (no interrupt).
 * ============================================================ */

/* Start SysTick: one tick every 1 ms, no interrupt. */
void systick_init(void);

/* Returns 1 if one more millisecond has passed since the last call,
 * 0 otherwise. Call it often (in a waiting loop). */
uint8_t systick_ms_passed(void);

/* Stop SysTick and put its registers back to their reset values. */
void systick_stop(void);

#endif /* SYSTICK_H */
