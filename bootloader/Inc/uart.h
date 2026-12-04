/*
 * uart.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef UART_H
#define UART_H

#include <stdint.h>   /* gives uint8_t */

/* ============================================================
 * uart.h
 * USART2 driver: PA2 = TX, PA3 = RX, 115200 baud, 8N1.
 * ============================================================ */

/* Configure USART2 and its pins. Call once before using it. */
void uart2_init(void);

/* Send one byte (waits until the UART is ready). */
void uart2_send_byte(uint8_t data);

/* Wait for one byte to arrive, then return it. */
uint8_t uart2_receive_byte(void);

uint8_t uart2_receive_byte_timeout(uint8_t *data, uint32_t timeout_ms);

/* uart.h */
void uart2_wait_tx_done(void);
void uart2_deinit(void);

#endif /* UART_H */
