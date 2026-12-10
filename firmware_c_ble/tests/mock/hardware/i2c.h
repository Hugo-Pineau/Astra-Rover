// tests/mock/hardware/i2c.h — mock host : i2c0/i2c1 simules (voir mock_hw.c).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct { int id; } i2c_inst_t;

extern i2c_inst_t mock_i2c0, mock_i2c1;
#define i2c0 (&mock_i2c0)
#define i2c1 (&mock_i2c1)

unsigned i2c_init(i2c_inst_t *i2c, unsigned baudrate);
int  i2c_write_timeout_us(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src,
                          size_t len, bool nostop, uint32_t timeout_us);
int  i2c_read_timeout_us(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst,
                         size_t len, bool nostop, uint32_t timeout_us);
