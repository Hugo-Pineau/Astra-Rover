cmake_minimum_required(VERSION 3.13)

# Carte = Pico W (RP2040). A fixer AVANT pico_sdk_import.cmake.
# Verifie ensuite dans build/CMakeCache.txt :  PICO_BOARD:STRING=pico_w
set(PICO_BOARD pico_w CACHE STRING "Board type" FORCE)

# Copie C:/pico-sdk/external/pico_sdk_import.cmake dans ce dossier
# et definis PICO_SDK_PATH=C:/pico-sdk
include(pico_sdk_import.cmake)

project(cyw43_diag C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(cyw43_diag diag.c)

# Etape A : SANS lwIP -> isole uniquement le bring-up du CYW43 (PIO/DMA/SPI + firmware)
target_link_libraries(cyw43_diag
    pico_stdlib
    hardware_watchdog
    pico_cyw43_arch_none)

# Etape B (si A reussit) : ajoute lwIP avec TON lwipopts.h
#   1. remplace pico_cyw43_arch_none par pico_cyw43_arch_lwip_poll
#   2. copie ton lwipopts.h dans ce dossier
#   3. decommente la ligne suivante
# target_include_directories(cyw43_diag PRIVATE ${CMAKE_CURRENT_LIST_DIR})

# stdio : USB uniquement
pico_enable_stdio_usb(cyw43_diag 1)
pico_enable_stdio_uart(cyw43_diag 0)

pico_add_extra_outputs(cyw43_diag)
