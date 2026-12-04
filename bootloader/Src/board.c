/*
 * board.c
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

/* ============================================================
 * board.c
 * STM32F407G-DISC1 board: LEDs on port D, blue button on PA0.
 * ============================================================ */

#include "stm32f407xx.h"   /* registers: RCC, GPIOA, GPIOD */
#include "board.h"         /* our own menu                 */

void board_init(void)
{
    /* 1. Clocks: GPIOA (bit 0) for the button, GPIOD (bit 3) for LEDs */
    RCC->AHB1ENR |= (1U << 0) | (1U << 3);

    /* 2. PA0 (blue button) as input: MODER0 = 00 (bits 1:0) */
    GPIOA->MODER &= ~(3U << 0);

    /* 3. PD13, PD14, PD15 as outputs: MODERx = 01
     *    PD13 -> bits 27:26, PD14 -> bits 29:28, PD15 -> bits 31:30 */
    GPIOD->MODER &= ~((3U << 26) | (3U << 28) | (3U << 30));
    GPIOD->MODER |=   (1U << 26) | (1U << 28) | (1U << 30);
}

uint8_t board_button_pressed(void)
{
    /* Discovery board: pressed = 1, released = 0 (IDR bit 0) */
    return ((GPIOA->IDR & (1U << 0)) != 0U) ? 1U : 0U;
}

void board_led_on(uint8_t led)
{
    /* Set the ODR bit of that pin -> LED on */
    GPIOD->ODR |= (1U << led);
}
/* board.c */
/* BSRR: bits 0-15 set a pin to 1, bits 16-31 reset it to 0 */
void board_led_off(uint8_t led)
{
    GPIOD->BSRR = (1U << (led + 16U));
}
