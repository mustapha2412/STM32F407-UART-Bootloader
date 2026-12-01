/* ============================================================
 * crc32.c
 * Standard CRC-32, computed in software, bit by bit.
 * ============================================================ */

#include "crc32.h"

/* CRC-32 settings: only this file needs them */
#define CRC32_INIT          0xFFFFFFFFU   /* initial value                 */
#define CRC32_POLY_REFLECT  0xEDB88320U   /* 0x04C11DB7 with bits reversed */
#define CRC32_FINAL_XOR     0xFFFFFFFFU   /* flip all bits at the end      */
#define CRC32_CHECK_VALUE   0xCBF43926U   /* CRC-32 of "123456789"         */

uint32_t crc32_compute(const uint8_t *data, uint32_t length)
{
    /* 1. Start value */
    uint32_t crc = CRC32_INIT;

    /* 2. Process each byte */
    for (uint32_t i = 0U; i < length; i++)
    {
        /* a. Mix the byte into the lowest 8 bits */
        crc ^= data[i];

        /* b. Process its 8 bits, one at a time */
        for (uint32_t bit = 0U; bit < 8U; bit++)
        {
            if ((crc & 1U) != 0U)
            {
                crc = (crc >> 1) ^ CRC32_POLY_REFLECT;
            }
            else
            {
                crc = crc >> 1;
            }
        }
    }

    /* 3. Final XOR */
    return crc ^ CRC32_FINAL_XOR;
}

uint8_t crc32_self_test(void)
{
    const uint8_t test_data[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    uint32_t result = crc32_compute(test_data, 9U);
    return (result == CRC32_CHECK_VALUE) ? 1U : 0U;
}
