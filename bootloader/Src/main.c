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
