// target.h - control the STM32's NRST and PA0 pins, like pressing its buttons.

#ifndef TARGET_H
#define TARGET_H

// Release both pins (call once at startup)
void target_init(void);

// Reset the STM32.
// enter_bootloader = true  -> hold PA0 high during reset (blue button) -> bootloader
// enter_bootloader = false -> normal reset -> the bootloader starts the app
void target_reset(bool enter_bootloader);

#endif