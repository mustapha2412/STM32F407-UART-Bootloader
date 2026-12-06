// storage.cpp - LittleFS files (the "how" of storage.h)

#include <Arduino.h>
#include <LittleFS.h>
#include "storage.h"
#include "crc32.h"
#include "term.h"

#define CHUNK_SIZE  128     // bytes read at a time (RAM-friendly)

static File current;        // the file opened by storage_open() (private)

bool storage_init(void)
{
    return LittleFS.begin(true);    // true = format if never used
}

uint32_t storage_file_crc(const char *path, size_t *padded_size)
{
    *padded_size = 0;                           // "missing" until proven otherwise

    File f = LittleFS.open(path, "r");
    if (!f)
        return 0;

    uint8_t  buf[CHUNK_SIZE];
    uint32_t crc  = 0xFFFFFFFF;                 // init
    size_t   size = f.size();

    while (f.available())
    {
        size_t n = f.read(buf, sizeof(buf));    // up to 128 bytes
        crc = crc32_update(crc, buf, n);
    }
    f.close();

    uint8_t ff = 0xFF;                          // padding to a multiple of 4
    while (size % 4 != 0)
    {
        crc = crc32_update(crc, &ff, 1);
        size++;
    }

    *padded_size = size;
    return ~crc;                                // final XOR
}

void storage_list(void)
{
    term_printf("LittleFS: %u / %u bytes used\n",
                  LittleFS.usedBytes(), LittleFS.totalBytes());

    File root = LittleFS.open("/");
    File f    = root.openNextFile();
    if (!f)
        term_println("  (no files)");

    while (f)
    {
        String path = f.path();                 // e.g. "/app_red.bin"
        size_t size = f.size();
        f.close();

        size_t padded;
        uint32_t crc = storage_file_crc(path.c_str(), &padded);
        term_printf("  %-16s %7u bytes   CRC %08X\n", path.c_str(), size, crc);

        f = root.openNextFile();
    }
}

bool storage_open(const char *path)
{
    current = LittleFS.open(path, "r");
    return (bool)current;                       // false if the file is missing
}

size_t storage_size(void)
{
    return current ? current.size() : 0;
}

size_t storage_read(uint8_t *buf, size_t max)
{
    return current ? current.read(buf, max) : 0;
}

void storage_close(void)
{
    if (current)
        current.close();
}