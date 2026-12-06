// storage.h - STM32 app files (.bin) stored in the ESP32 flash (LittleFS).

#ifndef STORAGE_H
#define STORAGE_H

#include <stdint.h>
#include <stddef.h>

// Mount LittleFS (formats it the first time). Returns true if OK.
bool storage_init(void);

// Print every file: name, size, CRC
void storage_list(void);

// CRC-32 of a file, read 128 bytes at a time, padded with 0xFF to a
// multiple of 4 (like bl_host.py), so it matches VERIFY_APP.
// 'padded_size' receives the size after padding (0 if the file is missing).
uint32_t storage_file_crc(const char *path, size_t *padded_size);

// Read one file piece by piece (one file open at a time)
bool   storage_open(const char *path);          // true if the file exists
size_t storage_size(void);                      // size of the open file
size_t storage_read(uint8_t *buf, size_t max);  // next bytes (0 = end of file)
void   storage_close(void);

#endif