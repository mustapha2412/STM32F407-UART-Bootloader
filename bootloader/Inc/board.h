/*
 * board.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

/* ============================================================
 * board.h
 * STM32F407G-DISC1 board: LEDs on port D, blue button on PA0.
 * ============================================================ */

/* LED pin numbers on port D (see UM1472) */
#define LED_ORANGE   13U   /* PD13: bootloader mode        */
#define LED_RED      14U   /* PD14: no valid application   */
#define LED_BLUE     15U   /* PD15: CRC self-test passed   */

/* Turn on the clocks and configure the button and LED pins. */
void board_init(void);

/* Returns 1 if the blue button is pressed, 0 otherwise. */
uint8_t board_button_pressed(void);

/* Turn one LED on. 'led' = LED_ORANGE, LED_RED or LED_BLUE. */
void board_led_on(uint8_t led);

/* board.h */
void board_led_off(uint8_t led);

#endif /* BOARD_H */
