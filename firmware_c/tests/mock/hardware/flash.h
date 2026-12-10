// tests/mock/hardware/flash.h — mock host : flash simulee (lecture seule suffit).
#pragma once
#include <stdint.h>
#include <stddef.h>

#define FLASH_PAGE_SIZE 256
#define FLASH_SECTOR_SIZE 4096
#define XIP_BASE 0x10000000u

void flash_range_erase(uint32_t flash_offs, size_t count);
void flash_range_program(uint32_t flash_offs, const uint8_t *data, size_t count);
void flash_get_unique_id(uint8_t *id_out);
