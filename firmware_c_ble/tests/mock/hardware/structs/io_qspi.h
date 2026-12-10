// tests/mock/hardware/structs/io_qspi.h — mock host (pad BOOTSEL simule).
#pragma once
#include <stdint.h>

typedef struct { volatile uint32_t status; } io_qspi_io_t;
typedef struct { io_qspi_io_t io[6]; } io_qspi_hw_t;

extern io_qspi_hw_t mock_io_qspi_hw;
#define io_qspi_hw (&mock_io_qspi_hw)
