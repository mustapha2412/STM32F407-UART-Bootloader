/*
 * protocol.c
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */


/* ============================================================
 * protocol.c
 * Read requests, check them, run commands, send replies.
 * ============================================================ */

#include <stdint.h>
#include "bl_config.h"     /* command codes, ACK/NACK, error codes, sizes */
#include "crc32.h"         /* crc32_compute()                              */
#include "uart.h"          /* uart2_send_byte(), uart2_receive_byte()      */
#include "protocol.h"      /* our own menu                                 */

/* ---------------- Private buffers ---------------- */

/* One request: 1 LEN byte + up to 255 bytes */
static uint8_t rx_buffer[256];

/* One reply: STATUS + LEN + up to 250 data + 4 CRC */
static uint8_t tx_buffer[256];

/* ---------------- Private helpers ---------------- */

/* Rebuild a 32-bit number from 4 bytes, low byte first */
static uint32_t read_le32(const uint8_t *bytes)
{
    return  (uint32_t)bytes[0]
         | ((uint32_t)bytes[1] << 8)
         | ((uint32_t)bytes[2] << 16)
         | ((uint32_t)bytes[3] << 24);
}

/* Build and send one reply: [STATUS] [LEN] [DATA...] [CRC x4]
 * LEN = data_length + 4. CRC covers STATUS + LEN + DATA. */
static void send_reply(uint8_t status, const uint8_t *data, uint8_t data_length)
{
    /* 1. Header */
    tx_buffer[0] = status;
    tx_buffer[1] = (uint8_t)(data_length + CRC_SIZE);

    /* 2. Data */
    for (uint32_t i = 0U; i < data_length; i++)
    {
        tx_buffer[2U + i] = data[i];
    }

    /* 3. CRC of the 2 header bytes + the data */
    uint32_t count = 2U + data_length;
    uint32_t crc   = crc32_compute(tx_buffer, count);

    /* 4. Append the CRC, low byte first */
    tx_buffer[count + 0U] = (uint8_t)(crc);
    tx_buffer[count + 1U] = (uint8_t)(crc >> 8);
    tx_buffer[count + 2U] = (uint8_t)(crc >> 16);
    tx_buffer[count + 3U] = (uint8_t)(crc >> 24);

    /* 5. Send all bytes */
    for (uint32_t i = 0U; i < count + CRC_SIZE; i++)
    {
        uart2_send_byte(tx_buffer[i]);
    }
}

/* ACK with some reply data */
static void send_ack(const uint8_t *data, uint8_t data_length)
{
    send_reply(ACK, data, data_length);
}

/* NACK with one error code as its data */
static void send_nack(uint8_t error_code)
{
    send_reply(NACK, &error_code, 1U);
}

/* ---------------- Private command handlers ---------------- */

/* GET_VER: no data in, 1 byte out (the version) */
static void handle_get_ver(uint8_t length)
{
    if (length != MIN_REQUEST_LEN)   /* no data: LEN must be 5 */
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    uint8_t version = BL_VERSION;
    send_ack(&version, 1U);
}

/* ---------------- Public functions ---------------- */

uint8_t protocol_read_message(void)
{
    /* 1. First byte = LEN. Wait as long as needed:
     *    the PC sends a request whenever it wants. */
    rx_buffer[0] = uart2_receive_byte();
    uint8_t length = rx_buffer[0];

    /* 2. The rest of the request: the bytes come back to back,
     *    so a gap longer than RX_TIMEOUT_MS means a byte was lost. */
    for (uint32_t i = 1U; i <= length; i++)
    {
        if (uart2_receive_byte_timeout(&rx_buffer[i], RX_TIMEOUT_MS) == 0U)
        {
            /* Timeout: drop this partial request.
             * Send nothing; the PC will retry. */
            return 0U;
        }
    }

    /* 3. All LEN bytes arrived */
    return 1U;
}

void protocol_handle_message(void)
{
    uint8_t length = rx_buffer[0];

    /* 1. LEN must be at least 5 (1 command + 4 CRC bytes) */
    if (length < MIN_REQUEST_LEN)
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    /* 2. CRC check: it covers the first (length - 3) bytes,
     *    and the 4 CRC bytes start right after them */
    uint32_t covered_bytes = (uint32_t)length - 3U;
    uint32_t computed_crc  = crc32_compute(rx_buffer, covered_bytes);
    uint32_t received_crc  = read_le32(&rx_buffer[covered_bytes]);

    if (computed_crc != received_crc)
    {
        send_nack(ERR_BAD_CRC);
        return;
    }

    /* 3. The message is intact: run the command */
    switch (rx_buffer[1])
    {
        case CMD_GET_VER:
            handle_get_ver(length);
            break;

        default:
            send_nack(ERR_UNKNOWN_CMD);
            break;
    }
}
