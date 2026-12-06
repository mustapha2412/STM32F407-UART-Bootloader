// bl_commands.cpp - one function per bootloader command (like bl_host.py)

#include <Arduino.h>
#include "bl_commands.h"
#include "bl_link.h"
#include "storage.h"

// ---------------- Application zone on the STM32 ----------------
#define APP_START           0x08008000UL   // first byte of sector 2
#define FIRST_APP_SECTOR    2
#define WRITE_CHUNK         128            // max data per MEM_WRITE

#define NORMAL_TIMEOUT_MS   2000
#define ERASE_TIMEOUT_MS    30000          // erasing many sectors takes seconds
#define VERIFY_TIMEOUT_MS   10000          // CRC of 992 KB takes a few seconds

// Size of sectors 2..11 in KB (RM0090, flash organization)
static const uint16_t APP_SECTORS_KB[10] = {16, 16, 64, 128, 128, 128, 128, 128, 128, 128};
// ---------------- Private helpers ----------------

// Name of a command code, for GET_HELP
static const char *command_name(uint8_t code)
{
    switch (code)
    {
        case CMD_GET_VER:        return "GET_VER";
        case CMD_GET_HELP:       return "GET_HELP";
        case CMD_GET_CID:        return "GET_CID";
        case CMD_GET_RDP_STATUS: return "GET_RDP_STATUS";
        case CMD_JUMP_APP:       return "JUMP_APP";
        case CMD_FLASH_ERASE:    return "FLASH_ERASE";
        case CMD_MEM_WRITE:      return "MEM_WRITE";
        case CMD_VERIFY_APP:     return "VERIFY_APP";
        default:                 return "?";
    }
}

// Name of a NACK error code
static const char *error_name(uint8_t code)
{
    switch (code)
    {
        case ERR_BAD_CRC:          return "BAD_CRC";
        case ERR_UNKNOWN_CMD:      return "UNKNOWN_CMD";
        case ERR_BAD_LENGTH:       return "BAD_LENGTH";
        case ERR_ADDR_NOT_ALLOWED: return "ADDR_NOT_ALLOWED";
        case ERR_FLASH_ERROR:      return "FLASH_ERROR";
        case ERR_NO_VALID_APP:     return "NO_VALID_APP";
        default:                   return "?";
    }
}

// Print why a command failed (NACK, timeout or bad CRC). Written once, used everywhere.
static void print_failure(int status, const uint8_t *reply)
{
    if (status == NACK)
        Serial.printf("  NACK 0x%02X (%s)\n", reply[0], error_name(reply[0]));
    else if (status == LINK_TIMEOUT)
        Serial.println("  TIMEOUT: no answer (wiring? bootloader mode?)");
    else
        Serial.println("  BAD CRC: reply damaged on the wire");
}

// ---------------- Commands ----------------

void bl_cmd_get_ver(void)
{
    uint8_t reply[256];
    uint8_t len = 0;
    int status = bl_send_command(CMD_GET_VER, NULL, 0, reply, &len);

    if (status != ACK) { print_failure(status, reply); return; }

    Serial.printf("  Bootloader version %d.%d (0x%02X)\n",
                  reply[0] >> 4, reply[0] & 0x0F, reply[0]);
}

void bl_cmd_get_help(void)
{
    uint8_t reply[256];
    uint8_t len = 0;
    int status = bl_send_command(CMD_GET_HELP, NULL, 0, reply, &len);

    if (status != ACK) { print_failure(status, reply); return; }

    Serial.printf("  %u supported commands:\n", len);
    for (uint8_t i = 0; i < len; i++)
        Serial.printf("    0x%02X  %s\n", reply[i], command_name(reply[i]));
}

void bl_cmd_get_cid(void)
{
    uint8_t reply[256];
    uint8_t len = 0;
    int status = bl_send_command(CMD_GET_CID, NULL, 0, reply, &len);

    if (status != ACK) { print_failure(status, reply); return; }

    uint32_t idcode = get_le32(reply);
    uint16_t dev_id = idcode & 0xFFF;           // bits 11:0  = device ID
    uint16_t rev_id = idcode >> 16;             // bits 31:16 = revision
    Serial.printf("  IDCODE 0x%08X -> DEV_ID 0x%03X (%s), REV_ID 0x%04X\n",
                  idcode, dev_id,
                  (dev_id == 0x413) ? "STM32F405/407" : "unknown", rev_id);
}

void bl_cmd_get_rdp(void)
{
    uint8_t reply[256];
    uint8_t len = 0;
    int status = bl_send_command(CMD_GET_RDP_STATUS, NULL, 0, reply, &len);

    if (status != ACK) { print_failure(status, reply); return; }

    const char *level;
    if (reply[0] == 0xAA)      level = "level 0 (no protection)";
    else if (reply[0] == 0xCC) level = "level 2 (chip locked FOREVER)";
    else                       level = "level 1 (read protected)";
    Serial.printf("  RDP 0x%02X -> %s\n", reply[0], level);
}
// ---------------- Install commands ----------------

// How many sectors, from sector 2, hold 'size' bytes (0 = too big)
static uint8_t sectors_needed(size_t size)
{
    size_t total = 0;
    for (uint8_t i = 0; i < 10; i++)
    {
        total += (size_t)APP_SECTORS_KB[i] * 1024;
        if (size <= total)
            return i + 1;
    }
    return 0;
}

bool bl_cmd_erase(uint8_t first, uint8_t count)
{
    uint8_t data[2] = {first, count};
    uint8_t reply[256];
    uint8_t len = 0;

    Serial.printf("  Erasing sectors %u to %u ... ", first, first + count - 1);
    unsigned long t0 = millis();

    bl_link_set_timeout(ERASE_TIMEOUT_MS);
    int status = bl_send_command(CMD_FLASH_ERASE, data, 2, reply, &len);
    bl_link_set_timeout(NORMAL_TIMEOUT_MS);

    if (status != ACK) { print_failure(status, reply); return false; }

    Serial.printf("OK (%lu ms)\n", millis() - t0);
    return true;
}

bool bl_cmd_write_file(const char *path)
{
    if (!storage_open(path))
    {
        Serial.printf("  File %s not found\n", path);
        return false;
    }

    size_t   size   = storage_size();
    uint32_t chunks = (size + WRITE_CHUNK - 1) / WRITE_CHUNK;   // rounded up
    uint8_t  payload[4 + WRITE_CHUNK];          // [address x4][data]
    uint8_t  reply[256];
    uint8_t  len = 0;
    unsigned long t0 = millis();

    for (uint32_t n = 0; n < chunks; n++)
    {
        uint32_t address = APP_START + n * WRITE_CHUNK;

        // Data straight from the file, after the 4 address bytes
        size_t got = storage_read(&payload[4], WRITE_CHUNK);
        while (got % 4 != 0)
            payload[4 + got++] = 0xFF;          // pad the last chunk to x4

        put_le32(payload, address);             // address, little-endian

        int status = bl_send_command(CMD_MEM_WRITE, payload, 4 + got, reply, &len);
        if (status != ACK)
        {
            Serial.printf("\n  Chunk %u at 0x%08X failed\n", n + 1, address);
            print_failure(status, reply);
            storage_close();
            return false;
        }

        Serial.printf("\r  Writing %u/%u chunks", n + 1, chunks);   // same line
    }

    storage_close();
    Serial.printf("\n  %u bytes written in %lu ms\n", size, millis() - t0);
    return true;
}

bool bl_cmd_verify_file(const char *path)
{
    size_t   padded;
    uint32_t expected = storage_file_crc(path, &padded);   // CRC of the file
    if (padded == 0)
    {
        Serial.printf("  File %s not found\n", path);
        return false;
    }

    uint8_t data[4];
    uint8_t reply[256];
    uint8_t len = 0;
    put_le32(data, padded);                     // size to check

    bl_link_set_timeout(VERIFY_TIMEOUT_MS);
    int status = bl_send_command(CMD_VERIFY_APP, data, 4, reply, &len);
    bl_link_set_timeout(NORMAL_TIMEOUT_MS);

    if (status != ACK) { print_failure(status, reply); return false; }

    uint32_t flash = get_le32(reply);           // CRC computed by the STM32
    bool match = (flash == expected);
    Serial.printf("  File %08X / Flash %08X -> %s\n",
                  expected, flash, match ? "MATCH" : "DIFFERENT");
    return match;
}

bool bl_cmd_jump(void)
{
    uint8_t reply[256];
    uint8_t len = 0;
    int status = bl_send_command(CMD_JUMP_APP, NULL, 0, reply, &len);

    if (status != ACK) { print_failure(status, reply); return false; }

    Serial.println("  ACK -> the app is running. The bootloader no longer answers.");
    return true;
}

// The 4 steps; returns at the first failure
static void install_steps(const char *path, uint8_t count)
{
    Serial.println("[1/4] ERASE");
    if (!bl_cmd_erase(FIRST_APP_SECTOR, count)) return;

    Serial.println("[2/4] WRITE");
    if (!bl_cmd_write_file(path)) return;

    Serial.println("[3/4] VERIFY");
    if (!bl_cmd_verify_file(path))
    {
        Serial.println("  App is NOT correct -> JUMP refused");
        return;
    }

    Serial.println("[4/4] JUMP");
    bl_cmd_jump();
}

void bl_cmd_install(const char *path)
{
    size_t padded;
    storage_file_crc(path, &padded);            // just to get the size
    if (padded == 0)
    {
        Serial.printf("File %s not found\n", path);
        return;
    }

    uint8_t count = sectors_needed(padded);
    if (count == 0)
    {
        Serial.println("App bigger than 992 KB");
        return;
    }

    Serial.printf("\nINSTALL %s (%u bytes)\n", path, padded);
    unsigned long t0 = millis();

    bl_link_set_verbose(false);                 // no TX/RX hex during the install
    install_steps(path, count);
    bl_link_set_verbose(true);

    Serial.printf("Total: %lu ms\n", millis() - t0);
}