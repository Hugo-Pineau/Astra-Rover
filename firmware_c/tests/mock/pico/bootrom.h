// tests/mock/pico/bootrom.h â€” mock host (tests gcc mingw uniquement).
#pragma once
#include <stdint.h>

void reset_usb_boot(uint32_t gpio_activity_pin_mask, uint32_t disable_interface_mask);
