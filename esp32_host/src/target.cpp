// target.cpp - "press" the STM32 buttons from the ESP32.
// Rule: imitate the button exactly. A button only connects ONE side
// (black -> GND, blue -> 3V3); released, it connects nothing.
// So "released" = INPUT (high impedance), never the opposite level.

#include <Arduino.h>
#include "target.h"

#define PIN_NRST        25      // -> STM32 NRST (black button)
#define PIN_BOOT        26      // -> STM32 PA0  (blue button)

#define RESET_PULSE_MS  10      // NRST low time (the STM32 needs only ~20 us)
#define BOOT_HOLD_MS    50      // keep PA0 high after reset, while the bootloader reads it

// ---- NRST: open-drain (drive LOW or let go) ----
static void nrst_press(void)
{
    digitalWrite(PIN_NRST, LOW);    // prepare the level first...
    pinMode(PIN_NRST, OUTPUT);      // ...then drive it: no glitch
}

static void nrst_release(void)
{
    pinMode(PIN_NRST, INPUT);       // high impedance: the STM32 pull-up brings it to 1
}

// ---- PA0: drive HIGH or let go ----
static void boot_press(void)
{
    digitalWrite(PIN_BOOT, HIGH);
    pinMode(PIN_BOOT, OUTPUT);
}

static void boot_release(void)
{
    pinMode(PIN_BOOT, INPUT);       // high impedance: the board pull-down brings it to 0
}

void target_init(void)
{
    nrst_release();
    boot_release();
}

void target_reset(bool enter_bootloader)
{
    if (enter_bootloader)
        boot_press();               // 1. hold the blue button

    nrst_press();                   // 2. press the black button...
    delay(RESET_PULSE_MS);
    nrst_release();                 //    ...release it: the STM32 restarts

    delay(BOOT_HOLD_MS);            // 3. the bootloader reads PA0
    boot_release();                 // 4. release the blue button
}