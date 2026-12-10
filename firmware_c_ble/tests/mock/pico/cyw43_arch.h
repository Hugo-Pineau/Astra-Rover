// tests/mock/pico/cyw43_arch.h — mock host (tests gcc mingw uniquement).
#pragma once
#include <stdint.h>
#include <stdbool.h>

// mode power-management CYW43 (utilise par power.c/wifi.c, pas par les tests)
enum cyw43_pm_value { CYW43_NO_POWERSAVE_MODE = 0, CYW43_PERFORMANCE_PM = 1, CYW43_NONE_PM = 0 };

int  cyw43_arch_init(void);
void cyw43_arch_poll(void);
void cyw43_arch_deinit(void);
