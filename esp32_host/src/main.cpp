// main.cpp - ESP32 bootloader host
// Keys in the Serial Monitor:  'v' = GET_VER   'l' = list files

#include <Arduino.h>
#include "crc32.h"
#include "bl_link.h"
#include "storage.h"

// ---------------- Commands ----------------
void get_ver(void)
{
    uint8_t reply[256];
    uint8_t reply_len = 0;

    int status = bl_send_command(CMD_GET_VER, NULL, 0, reply, &reply_len);

    if (status == ACK)
        Serial.printf("Bootloader version %d.%d (0x%02X)\n",
                      reply[0] >> 4, reply[0] & 0x0F, reply[0]);
    else if (status == NACK)
        Serial.printf("NACK 0x%02X\n", reply[0]);
    else if (status == LINK_TIMEOUT)
        Serial.println("TIMEOUT: no answer (wiring? bootloader mode?)");
    else
        Serial.println("BAD CRC: reply damaged");
}

// ---------------- Arduino ----------------
void setup()
{
    Serial.begin(115200);                       // USB -> PC
    bl_link_init();                             // UART2 -> STM32

    delay(500);
    Serial.println("\nESP32 bootloader host");

    const uint8_t test[] = "123456789";
    Serial.printf("CRC self-test: %08X (expected CBF43926)\n",
                  crc32_compute(test, 9));

    if (storage_init())
        Serial.println("LittleFS mounted");
    else
        Serial.println("LittleFS mount FAILED");

    Serial.println("Keys: 'v' = GET_VER, 'l' = list files");
}

void loop()
{
    if (Serial.available())
    {
        char c = Serial.read();
        if (c == 'v')
            get_ver();
        else if (c == 'l')
            storage_list();
    }
}