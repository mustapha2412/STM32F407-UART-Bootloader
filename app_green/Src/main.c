#include "stm32f407xx.h"

/* Start address of this application in flash (sector 2).
 * Must match ORIGIN in this project's linker script. */
#define APP_START_ADDRESS   0x08008000U

/* Simple delay: just counts, not precise */
static void delay(volatile uint32_t count)
{
    while (count--);
}

int main(void)
{
    /* 0. Tell the CPU that this app's vector table is at 0x08008000,
     *    not at 0x08000000 (that one belongs to the bootloader).
     *    Must be done BEFORE using any interrupt. */
    SCB->VTOR = APP_START_ADDRESS;

    /* 1. Enable the clock for GPIOD (bit 3 of AHB1ENR) */
    RCC->AHB1ENR |= (1U << 3);

    /* 2. Set PD12 as output: MODER12 = 01 (bits 25:24) */
    GPIOD->MODER &= ~(3U << 24);   /* clear the 2 bits */
    GPIOD->MODER |=  (1U << 24);   /* set to 01 = output */

    while (1)
    {
        /* 3. Toggle PD12 (green LED) */
        GPIOD->ODR ^= (1U << 12);
        delay(500000);
    }
}
