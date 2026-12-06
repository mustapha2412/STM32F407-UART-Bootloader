// main.cpp - ESP32 bootloader host: startup + commands from keyboard or web page

#include <Arduino.h>
#include "crc32.h"
#include "bl_link.h"
#include "storage.h"
#include "bl_commands.h"
#include "net.h"
#include "web.h"
#include "target.h"

static void print_menu(void)
{
    Serial.println();
    Serial.println("======= ESP32 bootloader host =======");
    Serial.println(" 1 GET_VER         3 GET_CID");
    Serial.println(" 2 GET_HELP        4 GET_RDP_STATUS");
    Serial.println(" g install GREEN   r install RED");
    Serial.println(" j JUMP_APP        l list files");
    Serial.println(" b enter bootloader   x reset -> app");
    Serial.println(" m this menu");
    Serial.println("=====================================");
}

// One command, whether it came from the keyboard or from the web page
static void run_command(char c)
{
    switch (c)
    {
        case '1': bl_cmd_get_ver();                 break;
        case '2': bl_cmd_get_help();                break;
        case '3': bl_cmd_get_cid();                 break;
        case '4': bl_cmd_get_rdp();                 break;
        case 'g': bl_cmd_install("/app_green.bin"); break;
        case 'r': bl_cmd_install("/app_red.bin");   break;
        case 'j': bl_cmd_jump();                    break;
        case 'l': storage_list();                   break;
        case 'm': print_menu();  
        case 'i': bl_cmd_install(web_command_file().c_str()); break;   // install from the web list                   break;
        case 'b': bl_cmd_enter_bootloader();        break;
        case 'x': bl_cmd_reset_app();               break;
        default:  break;                            // ignore Enter, spaces...
    }
}

void setup()
{
    Serial.begin(115200);                       // USB -> PC
    bl_link_init();                             // UART2 -> STM32
    target_init();                              // NRST + PA0 released
    delay(500);
    const uint8_t test[] = "123456789";
    Serial.printf("\nCRC self-test: %08X (expected CBF43926)\n",
                  crc32_compute(test, 9));

    Serial.println(storage_init() ? "LittleFS mounted" : "LittleFS mount FAILED");

    if (net_init())                             // WiFi OK?
        web_init();                             //   -> start the web server

    print_menu();
}

void loop()
{
    web_handle();                               // answer the browser

    char c = web_take_command();                // a button clicked?
    if (c == 0 && Serial.available())           // otherwise a key typed?
        c = Serial.read();

    if (c != 0)
        run_command(c);
}