// tests/mock/pico/stdlib.h — mock minimal du SDK Pico pour les tests HOST (gcc mingw).
// Ne sert QUE hors cible : temps fake, barrieres, wake/sev neutres.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// Temps : implemente par le test (temps SIMULE, deterministe) — voir mock_time.c
uint32_t time_us_32(void);
uint64_t time_us_64(void);
void sleep_ms(uint32_t ms);
void sleep_us(uint64_t us);
void busy_wait_us_32(uint32_t us);
void busy_wait_us(uint32_t us);

#define __compiler_memory_barrier() __sync_synchronize()
#define __sev() do { } while (0)
#define __wfe() do { } while (0)
// En cible : fonction placee en RAM (.time_critical) ; sur hote : identite.
#define __no_inline_not_in_flash_func(fn) fn
#define __not_in_flash_func(fn) fn
#define __time_critical_func(fn) fn

void panic(const char *fmt, ...);

// GPIO (motors_hw_init : I2C0 GP4/GP5)
enum gpio_function { GPIO_FUNC_XIP = 0, GPIO_FUNC_SPI = 1, GPIO_FUNC_UART = 2,
                     GPIO_FUNC_I2C = 3, GPIO_FUNC_PWM = 4, GPIO_FUNC_SIO = 5 };
void gpio_set_function(unsigned gpio, enum gpio_function fn);
void gpio_pull_up(unsigned gpio);
void gpio_init(unsigned gpio);
void gpio_put(unsigned gpio, int value);

// console USB CDC (net.c : console_usb_poll)
#define PICO_ERROR_TIMEOUT (-1)
int getchar_timeout_us(uint32_t timeout_us);
int putchar_raw(int c);
int puts_raw(const char *s);
