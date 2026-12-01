/*
 * app.c
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */


/* ============================================================
 * app.c
 * Check and start the user application at 0x08008000.
 * ============================================================ */

#include "stm32f407xx.h"   /* __set_MSP() (from the CMSIS core headers) */
#include "bl_config.h"     /* APP_START_ADDRESS, RAM_START, RAM_END,
                              FLASH_END_ADDR                             */
#include "app.h"           /* our own menu                               */

/* Type: address of a function that takes nothing and returns nothing
 * (the shape of the app's Reset_Handler). Only this file needs it. */
typedef void (*app_reset_handler_t)(void);

uint8_t app_is_valid(void)
{
    uint32_t app_msp   = *(volatile uint32_t *)(APP_START_ADDRESS);
    uint32_t app_reset = *(volatile uint32_t *)(APP_START_ADDRESS + 4U);

    /* Check 1: the stack value must be inside RAM */
    if ((app_msp < RAM_START) || (app_msp > RAM_END))
    {
        return 0U;
    }

    /* Check 2: Reset_Handler must be inside the app's flash zone */
    if ((app_reset < APP_START_ADDRESS) || (app_reset >= FLASH_END_ADDR))
    {
        return 0U;
    }

    return 1U;   /* both checks passed */
}

void jump_to_app(void)
{
    /* 1. Read the first 2 entries of the APP's vector table */
    uint32_t app_msp   = *(volatile uint32_t *)(APP_START_ADDRESS);
    uint32_t app_reset = *(volatile uint32_t *)(APP_START_ADDRESS + 4U);

    /* 2. Store the Reset_Handler address in a function pointer variable */
    app_reset_handler_t app_reset_handler = (app_reset_handler_t)app_reset;

    /* 3. Load the app's stack pointer into the CPU's MSP register */
    __set_MSP(app_msp);

    /* 4. Jump: PC = app's Reset_Handler. We never come back. */
    app_reset_handler();
}
