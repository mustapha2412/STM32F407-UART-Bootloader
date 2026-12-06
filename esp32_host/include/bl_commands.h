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

// ERASE -> WRITE -> VERIFY -> JUMP (stops at the first failure)
void bl_cmd_install(const char *path);

#endif