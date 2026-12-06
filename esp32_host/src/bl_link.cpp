// bl_link.cpp - frames over UART2 (the "how" of bl_link.h)

#include <Arduino.h>
#include "bl_link.h"
#include "crc32.h"
#include "term.h"

// ---------------- Private settings ----------------
#define STM32_RX_PIN          16      // ESP32 receives here  <- STM32 PA2 (TX)
#define STM32_TX_PIN          17      // ESP32 sends here     -> STM32 PA3 (RX)
#define STM32_BAUD            115200
#define DEFAULT_TIMEOUT_MS    2000    // max wait between two reply bytes
static bool verbose = true;     // print TX/RX frames in hex?
// Print bytes in hex: "TX: 05 51 D8 87 C2 20" (private: only used here)
static void print_hex(const char *label, const uint8_t *buf, size_t len)
{
    term_printf("%s:", label);
    for (size_t i = 0; i < len; i++)
        term_printf(" %02X", buf[i]);
    term_println();
}

void bl_link_init(void)
{
    Serial2.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
    Serial2.setTimeout(DEFAULT_TIMEOUT_MS);
}

void bl_link_set_timeout(uint32_t timeout_ms)
{
    Serial2.setTimeout(timeout_ms);
}

void put_le32(uint8_t *dst, uint32_t value)
{
    dst[0] = value & 0xFF;
    dst[1] = (value >> 8) & 0xFF;
    dst[2] = (value >> 16) & 0xFF;
    dst[3] = (value >> 24) & 0xFF;
}

uint32_t get_le32(const uint8_t *src)
{
    return  (uint32_t)src[0]        | ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

int bl_send_command(uint8_t cmd, const uint8_t *data, uint8_t data_len,
                    uint8_t *reply, uint8_t *reply_len)
{
    uint8_t frame[256];

    // 1. Build the request: [LEN][CMD][DATA][CRC x4]
    uint8_t len = 1 + data_len + 4;             // bytes after LEN
    frame[0] = len;
    frame[1] = cmd;
    if (data_len > 0)
        memcpy(&frame[2], data, data_len);
    put_le32(&frame[2 + data_len], crc32_compute(frame, 2 + data_len));

    // 2. Throw away old bytes, then send
    while (Serial2.available())
        Serial2.read();
    Serial2.write(frame, 1 + len);
    if (verbose)                                // hidden during an install
        print_hex("TX", frame, 1 + len);

    // 3. Read [STATUS][LEN]
    uint8_t rx[260];
    if (Serial2.readBytes(rx, 2) != 2)
        return LINK_TIMEOUT;

    uint8_t rlen = rx[1];                       // data + 4 CRC bytes
    if (rlen < 4)
        return LINK_BAD_CRC;

    // 4. Read the rest: DATA + CRC
    if (Serial2.readBytes(&rx[2], rlen) != rlen)
        return LINK_TIMEOUT;
    if (verbose)                                // hidden during an install
        print_hex("RX", rx, 2 + rlen);

    // 5. Check the reply CRC (computed over STATUS + LEN + DATA)
    uint8_t dlen = rlen - 4;
    if (crc32_compute(rx, 2 + dlen) != get_le32(&rx[2 + dlen]))
        return LINK_BAD_CRC;

    memcpy(reply, &rx[2], dlen);
    *reply_len = dlen;
    return rx[0];                               // ACK or NACK
}
void bl_link_set_verbose(bool on)
{
    verbose = on;
}