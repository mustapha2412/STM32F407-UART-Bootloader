/*
 * crc32.h
 *
 *  Created on: Dec 1, 2026
 *      Author: USER
 */

#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>   /* gives the types uint8_t and uint32_t */

/* ============================================================
 * crc32.h
 * Standard CRC-32 (same result as Python's zlib.crc32).
 * ============================================================ */

/* Calculate the CRC-32 of 'length' bytes starting at 'data'.
 * Works on RAM or flash. */
uint32_t crc32_compute(const uint8_t *data, uint32_t length);

/* Check that crc32_compute() gives 0xCBF43926 for "123456789".
 * Returns 1 if correct, 0 otherwise. */
uint8_t crc32_self_test(void);

#endif /* CRC32_H */
