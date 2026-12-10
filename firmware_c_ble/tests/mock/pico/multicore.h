// tests/mock/pico/multicore.h — mock host : aucun core1 dans les tests.
#pragma once

typedef void (*multicore_launch_core1_fn)(void);

void multicore_launch_core1(void (*entry)(void));
void multicore_reset_core1(void);
