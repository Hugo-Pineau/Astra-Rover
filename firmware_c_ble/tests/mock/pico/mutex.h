// tests/mock/pico/mutex.h — mock host : mutex "no-op" (mono-thread dans les tests).
#pragma once
#include <stdbool.h>

typedef struct { int dummy; } mutex_t;

void mutex_init(mutex_t *m);
void mutex_enter_blocking(mutex_t *m);
void mutex_exit(mutex_t *m);
bool mutex_try_enter(mutex_t *m, uint32_t *owner_out);
