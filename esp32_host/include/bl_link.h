// bl_link.h - link with the STM32 bootloader over UART2.
// Builds request frames, reads and checks reply frames.
// Same protocol as bl_link.py and the STM32 bootloader.

#ifndef BL_LINK_H
#define BL_LINK_H

#include <stdint.h>

// ---------------- Reply status ----------------
#define ACK                   0xA5
#define NACK                  0x7F

// ---------------- Commands (same codes as bl_config.h) ----------------
#define CMD_GET_VER           0x51
#define CMD_GET_HELP          0x52
#define CMD_GET_CID           0x53
#define CMD_GET_RDP_STATUS    0x54
#define CMD_JUMP_APP          0x55
#define CMD_FLASH_ERASE       0x56
#define CMD_MEM_WRITE         0x57
#define CMD_VERIFY_APP        0x58

// ---------------- NACK error codes ----------------
#define ERR_BAD_CRC           0x01
#define ERR_UNKNOWN_CMD       0x02
#define ERR_BAD_LENGTH        0x03
#define ERR_ADDR_NOT_ALLOWED  0x04
#define ERR_FLASH_ERROR       0x05
#define ERR_NO_VALID_APP      0x06

// ---------------- Link errors (negative: never confused with ACK/NACK) ----------------
#define LINK_TIMEOUT          (-1)    // the STM32 did not answer in time
#define LINK_BAD_CRC          (-2)    // reply damaged on the wire

// Start UART2 towards the STM32
void bl_link_init(void);

// Change the reply timeout (erasing many sectors takes seconds)
void bl_link_set_timeout(uint32_t timeout_ms);

// Send one command and read the reply.
// Returns ACK, NACK, LINK_TIMEOUT or LINK_BAD_CRC.
// 'reply' receives the reply data (no status, LEN or CRC): give 256 bytes.
int bl_send_command(uint8_t cmd, const uint8_t *data, uint8_t data_len,
                    uint8_t *reply, uint8_t *reply_len);

// Little-endian helpers (lowest address = least significant byte)
void     put_le32(uint8_t *dst, uint32_t value);
uint32_t get_le32(const uint8_t *src);
// Show or hide the TX/RX hex lines (hidden during an install: too long)
void bl_link_set_verbose(bool on);
#endif