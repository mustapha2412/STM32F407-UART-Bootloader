// bl_commands.h - bootloader commands, with readable output on the Serial Monitor.

#ifndef BL_COMMANDS_H
#define BL_COMMANDS_H

#include <stdint.h>

void bl_cmd_get_ver(void);                      // 0x51
void bl_cmd_get_help(void);                     // 0x52
void bl_cmd_get_cid(void);                      // 0x53
void bl_cmd_get_rdp(void);                      // 0x54

bool bl_cmd_jump(void);                         // 0x55
bool bl_cmd_erase(uint8_t first, uint8_t count);// 0x56
bool bl_cmd_write_file(const char *path);       // 0x57, chunk by chunk
bool bl_cmd_verify_file(const char *path);      // 0x58, compare with the file
// Reset the STM32 into its bootloader and check that it answers (GET_VER)
bool bl_cmd_enter_bootloader(void);

// Normal reset: the bootloader starts the installed app
void bl_cmd_reset_app(void);
// ERASE -> WRITE -> VERIFY -> JUMP (stops at the first failure)
void bl_cmd_install(const char *path);
// Check the vector table of a file (same rules as app_is_valid() on the STM32):
// MSP in RAM, Reset_Handler in the app zone. Prints the result.
bool bl_image_check(const char *path);
#endif