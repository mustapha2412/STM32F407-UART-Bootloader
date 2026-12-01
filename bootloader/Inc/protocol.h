/*
 * protocol.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

/* ============================================================
 * protocol.h
 * Bootloader protocol over USART2 (see the protocol doc):
 *   request:  [LEN] [CMD] [DATA...] [CRC x4]
 *   reply:    [STATUS] [LEN] [DATA...] [CRC x4]
 * ============================================================ */

/* Wait for one full request: LEN, then LEN more bytes. */
uint8_t  protocol_read_message(void);

/* Check LEN and CRC of the last request, run its command,
 * and send the reply (ACK or NACK). */
void protocol_handle_message(void);

#endif /* PROTOCOL_H */
