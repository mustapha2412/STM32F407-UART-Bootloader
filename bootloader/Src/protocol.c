/* ============================================================
 * protocol.c
 * Read requests, check them, run commands, send replies.
 * ============================================================ */

#include <stdint.h>
#include <stddef.h>        /* NULL */
#include "bl_config.h"     /* command codes, ACK/NACK, error codes, sizes */
#include "crc32.h"         /* crc32_compute()                              */
#include "uart.h"          /* uart2_send_byte(), uart2_receive_byte...()   */
#include "protocol.h"      /* our own menu                                 */
#include "chip.h"          /* chip_get_idcode()                            */
#include "flash.h"         /* flash_unlock(), flash_erase_sector()...      */
#include "app.h"
#include "systick.h"
#include "board.h"
/* ---------------- Private buffers ---------------- */

/* One request: 1 LEN byte + up to 255 bytes */
static uint8_t rx_buffer[256];

/* One reply: STATUS + LEN + up to 250 data + 4 CRC */
static uint8_t tx_buffer[256];

/* NEW: commands this bootloader understands, sent by GET_HELP.
 * Add each new command code here when it is implemented. */
static const uint8_t supported_commands[] =
{
    CMD_GET_VER,
    CMD_GET_HELP,
	CMD_GET_CID,
    CMD_GET_RDP_STATUS,
    CMD_FLASH_ERASE,
    CMD_MEM_WRITE,
	CMD_VERIFY_APP,
	CMD_JUMP_APP
};

/* ---------------- Private helpers ---------------- */

/* Rebuild a 32-bit number from 4 bytes, low byte first */
static uint32_t read_le32(const uint8_t *bytes)
{
    return  (uint32_t)bytes[0]
         | ((uint32_t)bytes[1] << 8)
         | ((uint32_t)bytes[2] << 16)
         | ((uint32_t)bytes[3] << 24);
}

/* Split a 32-bit number into 4 bytes, low byte first */
static void write_le32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)(value);
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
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

/* NEW: GET_HELP: no data in, the list of supported command codes out */
static void handle_get_help(uint8_t length)
{
    if (length != MIN_REQUEST_LEN)   /* no data: LEN must be 5 */
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    /* sizeof = size of the array in bytes = number of commands */
    send_ack(supported_commands, (uint8_t)sizeof(supported_commands));
}

/* GET_CID: no data in, 4 bytes out (DBGMCU_IDCODE, low byte first) */
static void handle_get_cid(uint8_t length)
{
    if (length != MIN_REQUEST_LEN)   /* no data: LEN must be 5 */
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    uint8_t reply[4];
    write_le32(reply, chip_get_idcode());
    send_ack(reply, 4U);
}
/* GET_RDP_STATUS: no data in, 1 byte out (the RDP option byte) */
static void handle_get_rdp_status(uint8_t length)
{
    if (length != MIN_REQUEST_LEN)   /* no data: LEN must be 5 */
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    uint8_t rdp = chip_get_rdp();
    send_ack(&rdp, 1U);
}
/* FLASH_ERASE: 2 bytes in (first sector, count), nothing out.
 * Only application sectors (2 to 11) can be erased. */
static void handle_flash_erase(uint8_t length)
{
    /* 1. LEN = 1 command + 2 data + 4 CRC = 7 */
    if (length != (MIN_REQUEST_LEN + 2U))
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    uint8_t first = rx_buffer[2];    /* first sector to erase */
    uint8_t count = rx_buffer[3];    /* how many sectors      */

    /* 2. Check the range BEFORE erasing anything:
     *    - at least 1 sector
     *    - never the bootloader (sectors 0-1)
     *    - not past the last sector */
    if ((count == 0U) ||
        (first < FLASH_FIRST_APP_SECTOR) ||
        (first > FLASH_LAST_SECTOR) ||
        (count > (FLASH_LAST_SECTOR - first + 1U)))
    {
        send_nack(ERR_ADDR_NOT_ALLOWED);
        return;
    }

    /* 3. Erase the sectors one by one */
    uint8_t ok = 1U;

    flash_unlock();
    for (uint8_t i = 0U; i < count; i++)
    {
        if (flash_erase_sector(first + i) == 0U)
        {
            ok = 0U;      /* stop at the first failure */
            break;
        }
    }
    flash_lock();         /* always lock again, even after a failure */

    /* 4. Answer */
    if (ok == 1U)
    {
        send_ack(NULL, 0U);          /* ACK with no data */
    }
    else
    {
        send_nack(ERR_FLASH_ERROR);
    }
}
/* MEM_WRITE: in = address (4 bytes, LE) + 4 to 128 data bytes, out = nothing.
 * Writes into the application zone only. The zone must be erased first. */
static void handle_mem_write(uint8_t length)
{
    /* 1. Length: LEN = 1 cmd + 4 address + N data + 4 CRC
     *    -> N = LEN - 9. At least 4 data bytes -> LEN >= 13 */
    if (length < 13U)
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    uint32_t data_length = (uint32_t)length - 9U;

    /* N must be at most 128 and a multiple of 4 (whole 32-bit words) */
    if ((data_length > MAX_WRITE_DATA) || ((data_length & 0x3U) != 0U))
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    /* 2. Address (bytes 2..5, low byte first) */
    uint32_t address = read_le32(&rx_buffer[2]);

    /* 3. Check the address BEFORE writing anything:
     *    - not in the bootloader zone
     *    - a multiple of 4
     *    - all the data fits before the end of flash */
    if ((address < APP_START_ADDRESS) ||
        ((address & 0x3U) != 0U) ||
        (address > (FLASH_END_ADDR - data_length)))
    {
        send_nack(ERR_ADDR_NOT_ALLOWED);
        return;
    }

    /* 4. Write the data, one 32-bit word at a time.
     *    The data starts at rx_buffer[6]. */
    const uint8_t *data = &rx_buffer[6];
    uint8_t ok = 1U;

    flash_unlock();
    for (uint32_t i = 0U; i < data_length; i += 4U)
    {
        uint32_t word = read_le32(&data[i]);

        if (flash_program_word(address + i, word) == 0U)
        {
            ok = 0U;      /* stop at the first failure */
            break;
        }
    }
    flash_lock();         /* always lock again */

    /* 5. Answer */
    if (ok == 1U)
    {
        send_ack(NULL, 0U);
    }
    else
    {
        send_nack(ERR_FLASH_ERROR);
    }
}

/* VERIFY_APP: compute the CRC-32 of the first 'size' bytes of the app zone.
   Request data : size (4 bytes, little-endian)
   Reply data   : CRC-32 (4 bytes, little-endian)                         */
static void handle_verify_app(uint8_t length)
{
    uint32_t size;
    uint32_t crc;
    uint8_t  reply[4];

    /* LEN = CMD(1) + size(4) + CRC(4) = 9 */
    if (length != 9U)
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    /* rx_buffer[0]=LEN, [1]=CMD, [2..5]=size */
    size = read_le32(&rx_buffer[2]);

    /* Never read outside the application zone (0x08008000 .. 0x080FFFFF) */
    if ((size == 0U) || (size > (FLASH_END_ADDR - APP_START_ADDRESS)))
    {
        send_nack(ERR_ADDR_NOT_ALLOWED);
        return;
    }

    /* Flash is memory-mapped: read it directly like an array */
    crc = crc32_compute((const uint8_t *)APP_START_ADDRESS, size);

    write_le32(reply, crc);          /* CRC -> 4 bytes, little-endian */
    send_reply(ACK, reply, 4U);
}
/* JUMP_APP: start the application, if it is valid.
   Request: no data.  Reply: ACK (then the bootloader is gone) or NACK. */
static void handle_jump_app(uint8_t length)
{
    if (length != 5U)
    {
        send_nack(ERR_BAD_LENGTH);
        return;
    }

    /* Never jump into empty or broken flash */
    if (app_is_valid() == 0U)
    {
        send_nack(ERR_NO_VALID_APP);
        return;
    }

    send_reply(ACK, NULL, 0U);   /* tell the PC: jump accepted   */
    uart2_wait_tx_done();        /* let the ACK fully leave      */

    /* Give the chip back to the app as if just after reset */
    systick_stop();
    uart2_deinit();
    board_led_off(LED_ORANGE);
    board_led_off(LED_RED);
    board_led_off(LED_BLUE);

    jump_to_app();               /* never returns */
}
/* ---------------- Public functions ---------------- */

uint8_t protocol_read_message(void)
{
    /* 1. First byte = LEN. Wait as long as needed. */
    rx_buffer[0] = uart2_receive_byte();
    uint8_t length = rx_buffer[0];

    /* 2. The rest: max RX_TIMEOUT_MS between two bytes */
    for (uint32_t i = 1U; i <= length; i++)
    {
        if (uart2_receive_byte_timeout(&rx_buffer[i], RX_TIMEOUT_MS) == 0U)
        {
            return 0U;   /* timeout: drop the partial request */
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

        case CMD_GET_HELP:              /* NEW */
            handle_get_help(length);
            break;

        case CMD_GET_CID:
            handle_get_cid(length);
            break;

        case CMD_GET_RDP_STATUS:
            handle_get_rdp_status(length);
            break;

        case CMD_FLASH_ERASE:
            handle_flash_erase(length);
            break;

        case CMD_MEM_WRITE:
            handle_mem_write(length);
            break;

        case CMD_VERIFY_APP:
            handle_verify_app(length);
            break;

        case CMD_JUMP_APP:
            handle_jump_app(length);
            break;

        default:
            send_nack(ERR_UNKNOWN_CMD);
            break;
    }
}
