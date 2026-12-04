/*
 * bl_config.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef BL_CONFIG_H_
#define BL_CONFIG_H_

/* ============================================================
 * bl_config.h
 * All the fixed numbers of the bootloader, in one place.
 * ============================================================ */

/* ---------------- Memory map ---------------- */
#define APP_START_ADDRESS   0x08008000U   /* app starts at sector 2        */
#define FLASH_END_ADDR      0x08100000U   /* first address after flash     */
#define RAM_START           0x20000000U   /* start of RAM (128 KB)         */
#define RAM_END             0x20020000U   /* first address after RAM       */
/* ---------------- Flash sectors ---------------- */
#define FLASH_FIRST_APP_SECTOR  2U        /* sectors 0-1 = bootloader      */
#define FLASH_LAST_SECTOR       11U       /* last sector of the 1 MB flash */

/* ---------------- UART ---------------- */
#define UART_CLOCK_HZ       16000000U     /* HSI 16 MHz = APB1 at reset    */
#define UART_BAUD           115200U

/* ---------------- Protocol: version ---------------- */
#define BL_VERSION          0x10U         /* version 1.0                   */

/* ---------------- Protocol: command codes ---------------- */
#define CMD_GET_VER         0x51U
#define CMD_GET_HELP        0x52U
#define CMD_GET_CID         0x53U
#define CMD_GET_RDP_STATUS  0x54U
#define CMD_FLASH_ERASE     0x56U
#define CMD_MEM_WRITE       0x57U
#define CMD_VERIFY_APP      0x58U
#define CMD_JUMP_APP        0x55U


/* ---------------- Protocol: reply status ---------------- */
#define ACK                 0xA5U         /* "OK, done"                    */
#define NACK                0x7FU         /* "refused"                     */

/* ---------------- Protocol: error codes (NACK data) ---------------- */
#define ERR_BAD_CRC         0x01U
#define ERR_UNKNOWN_CMD     0x02U
#define ERR_BAD_LENGTH      0x03U
#define ERR_ADDR_NOT_ALLOWED 0x04U
#define ERR_FLASH_ERROR     0x05U
#define ERR_NO_VALID_APP    0x06U

/* ---------------- Protocol: sizes ---------------- */
#define CRC_SIZE            4U            /* a CRC-32 is 4 bytes           */
#define MIN_REQUEST_LEN     5U            /* smallest LEN: 1 cmd + 4 CRC   */
#define MAX_WRITE_DATA      128U          /* max data bytes per MEM_WRITE  */

/* ---------------- System clock and timing ---------------- */
#define SYSCLK_HZ           16000000U     /* HSI 16 MHz: CPU clock at reset   */
#define RX_TIMEOUT_MS       100U          /* max gap between 2 bytes of 1 msg */



#endif /* BL_CONFIG_H */


