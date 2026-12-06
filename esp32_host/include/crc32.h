// crc32.h - CRC-32 (zlib / IEEE 802.3), identical to the STM32 bootloader.
// What the module offers (the "how" is in crc32.cpp).

#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>
#include <stddef.h>     // size_t

// Update a running CRC with more bytes (no init, no final XOR).
// Use: crc = 0xFFFFFFFF; crc = crc32_update(crc, ...); ... ; result = ~crc;
uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t length);

// CRC of a whole buffer in one call (init + update + final XOR).
uint32_t crc32_compute(const uint8_t *data, size_t length);

#endif