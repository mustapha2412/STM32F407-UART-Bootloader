// storage.h - STM32 app files (.bin) stored in the ESP32 flash (LittleFS).

#ifndef STORAGE_H
#define STORAGE_H

#include <stdint.h>
#include <stddef.h>
#include <Arduino.h>   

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
void   storage_close(void);                         // String

// List of the .bin files as JSON: [{"name":..,"size":..,"crc":".."}, ...]
String storage_list_json(void);

bool storage_exists(const char *path);          // true if the file is there
bool storage_remove(const char *path);          // delete a file, true if OK
// ---- Receiving a file in pieces (upload) ----
// Written to a temporary file, renamed only when complete and checked:
// a failed upload never destroys an existing app.
#define STORAGE_UPLOAD_TMP  "/upload.tmp"

bool storage_upload_begin(void);                            // create the temp file
bool storage_upload_write(const uint8_t *data, size_t len); // add a piece
void storage_upload_close(void);                            // all pieces received
bool storage_upload_commit(const char *path);               // temp -> final name
void storage_upload_cancel(void);                           // delete the temp file

// Read the first 'len' bytes of a file (e.g. the vector table). true if OK.
bool storage_read_header(const char *path, uint8_t *buf, size_t len);
#endif