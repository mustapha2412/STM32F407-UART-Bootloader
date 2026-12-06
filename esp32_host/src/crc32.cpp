// crc32.cpp - CRC-32 implementation (bitwise, reflected, like crc32.c on the STM32)

#include "crc32.h"

// Private constants (only this file needs them)
#define CRC32_POLY   0xEDB88320U    // reflected polynomial
#define CRC32_INIT   0xFFFFFFFFU    // initial value

uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t length)
{
    for (size_t i = 0; i < length; i++)
    {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
        {
            if (crc & 1U)
                crc = (crc >> 1) ^ CRC32_POLY;
            else
                crc = crc >> 1;
        }
    }
    return crc;
}

uint32_t crc32_compute(const uint8_t *data, size_t length)
{
    return ~crc32_update(CRC32_INIT, data, length);   // init + final XOR
}