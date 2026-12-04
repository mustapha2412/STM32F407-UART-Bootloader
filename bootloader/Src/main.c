/* ============================================================
 * main.c
 * Bootloader entry: decide between the application and
 * bootloader mode, then serve requests forever.
 * ============================================================ */

#include <stdint.h>
#include "board.h"      /* LEDs and blue button     */
#include "app.h"        /* app check and jump       */
#include "crc32.h"      /* CRC self-test            */
#include "uart.h"       /* USART2                   */
#include "protocol.h"   /* requests and replies     */
#include "systick.h"    /* 1 ms tick for the receive timeout */
#include "flash.h"

int main(void)
{
    /* TEMPORARY TEST of flash_program_word(), in sector 4 (empty) */
    volatile uint8_t r1, r2, r3, r4, r5;

    flash_unlock();
    flash_erase_sector(4U);                            /* start clean        */
    r1 = flash_program_word(0x08010000U, 0x12345678U); /* normal write  -> 1 */
    r2 = flash_program_word(0x08010004U, 0xCAFEBABEU); /* next word     -> 1 */
    r3 = flash_program_word(0x08010002U, 0x11111111U); /* not aligned   -> 0 */
    r4 = flash_program_word(0x08000000U, 0x11111111U); /* bootloader!   -> 0 */
    r5 = flash_program_word(0x08010000U, 0xFFFF0000U); /* not erased    -> 0 */
    flash_lock();

    /* 1. Set up the LEDs and the blue button */
    board_init();

    /* 2. Read the button and check the app */
    uint8_t button_pressed = board_button_pressed();
    uint8_t app_ok         = app_is_valid();

    /* 3. Normal case: no button AND a valid app -> start the app */
    if ((button_pressed == 0U) && (app_ok == 1U))
    {
        jump_to_app();
    }

    /* ---------------- BOOTLOADER MODE ---------------- */
    board_led_on(LED_ORANGE);           /* bootloader mode      */

    if (app_ok == 0U)
    {
        board_led_on(LED_RED);          /* no valid application */
    }

    if (crc32_self_test() == 1U)
    {
        board_led_on(LED_BLUE);         /* CRC function correct */
    }

    uart2_init();
    systick_init();     /* 1 ms tick, needed for the receive timeout */

    /* Serve requests forever */
    while (1)
    {
        /* Handle a request only if it arrived complete.
         * A timed-out request is dropped silently. */
        if (protocol_read_message() == 1U)
        {
            protocol_handle_message();
        }
    }
}
