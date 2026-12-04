/*
 * uart.c
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

/* ============================================================
 * uart.c
 * USART2 driver: PA2 = TX, PA3 = RX, 115200 baud, 8N1.
 * ============================================================ */

#include "stm32f407xx.h"   /* registers: RCC, GPIOA, USART2 */
#include "bl_config.h"     /* UART_CLOCK_HZ, UART_BAUD      */
#include "uart.h"          /* our own menu                  */
#include "systick.h"       /* systick_ms_passed() for the timeout */

void uart2_init(void)
{
    /* 1. Clocks: GPIOA (AHB1 bit 0) and USART2 (APB1 bit 17) */
    RCC->AHB1ENR |= (1U << 0);
    RCC->APB1ENR |= (1U << 17);

    /* 2. PA2 and PA3 in alternate function mode: MODER = 10
     *    PA2 -> bits 5:4, PA3 -> bits 7:6 */
    GPIOA->MODER &= ~((3U << 4) | (3U << 6));
    GPIOA->MODER |=  ((2U << 4) | (2U << 6));

    /* 3. AF7 (USART2) for PA2 and PA3 in AFR[0]
     *    PA2 -> bits 11:8, PA3 -> bits 15:12 */
    GPIOA->AFR[0] &= ~((0xFU << 8) | (0xFU << 12));
    GPIOA->AFR[0] |=  ((7U << 8)   | (7U << 12));

    /* 4. Baud rate: 16 000 000 / 115 200 = 138.9 -> 139 */
    USART2->BRR = (UART_CLOCK_HZ + (UART_BAUD / 2U)) / UART_BAUD;

    /* 5. Enable TX (bit 3), RX (bit 2), then the USART (bit 13) */
    USART2->CR1 = (1U << 3) | (1U << 2);
    USART2->CR1 |= (1U << 13);
}

void uart2_send_byte(uint8_t data)
{
    /* Wait until TXE (bit 7 of SR) = 1: ready for a new byte */
    while ((USART2->SR & (1U << 7)) == 0U)
    {
    }
    USART2->DR = data;
}

uint8_t uart2_receive_byte(void)
{
    /* Wait until RXNE (bit 5 of SR) = 1: a byte has arrived */
    while ((USART2->SR & (1U << 5)) == 0U)
    {
    }
    /* Reading DR gives the byte and clears RXNE */
    return (uint8_t)USART2->DR;
}

uint8_t uart2_receive_byte_timeout(uint8_t *data, uint32_t timeout_ms)
{
    uint32_t ms = 0U;

    /* Clear an old tick, so we count only the time of THIS wait */
    (void)systick_ms_passed();

    while (1)
    {
        /* 1. A byte has arrived (RXNE = bit 5 of SR)? */
        if ((USART2->SR & (1U << 5)) != 0U)
        {
            *data = (uint8_t)USART2->DR;   /* read it (clears RXNE) */
            return 1U;
        }

        /* 2. One more millisecond passed? */
        if (systick_ms_passed() == 1U)
        {
            ms++;

            /* 3. Waited long enough: give up */
            if (ms >= timeout_ms)
            {
                return 0U;
            }
        }
    }
}
/* uart.c */

/* Wait until the last byte has completely left the TX pin.
   TC (SR bit 6) = 1 when the shift register is empty. */
void uart2_wait_tx_done(void)
{
    while ((USART2->SR & (1U << 6)) == 0U)
    {
    }
}

/* Put USART2 back in its reset state, so the app finds it untouched. */
void uart2_deinit(void)
{
    RCC->APB1RSTR |=  (1U << 17);   /* USART2RST = 1: reset all its registers */
    RCC->APB1RSTR &= ~(1U << 17);   /* USART2RST = 0: release the reset       */
    RCC->APB1ENR  &= ~(1U << 17);   /* USART2EN  = 0: stop its clock          */
}
