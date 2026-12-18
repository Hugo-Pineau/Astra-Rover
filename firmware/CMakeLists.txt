cmake_minimum_required(VERSION 3.13)

# firmware_ble_native — réécriture 100% BLE du firmware rover.
# Pico W (RP2040 + CYW43) — pico_cyw43_arch_none : BTstack dans le contexte
# async_context du SDK (threadsafe_background), PAS de lwIP, PAS de poll main.
set(PICO_BOARD pico_w CACHE STRING "" FORCE)

set(PICO_STDIO_USB 1 CACHE BOOL "" FORCE)
set(PICO_STDIO_UART 0 CACHE BOOL "" FORCE)

if (NOT DEFINED PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(rover_fw_native C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(CMAKE_BUILD_TYPE "MinSizeRel" CACHE STRING "" FORCE)

pico_sdk_init()

# ---- GATT NUS généré depuis src/ble_nus.gatt (compile_gatt.py du SDK) ----
find_package(Python3 REQUIRED COMPONENTS Interpreter)
if (NOT PICO_BTSTACK_PATH)
    set(PICO_BTSTACK_PATH ${PICO_SDK_PATH}/lib/btstack)
endif()
set(BLE_GATT_H ${CMAKE_CURRENT_BINARY_DIR}/generated/ble_nus.h)
add_custom_command(OUTPUT ${BLE_GATT_H}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/generated
    COMMAND ${Python3_EXECUTABLE} ${PICO_BTSTACK_PATH}/tool/compile_gatt.py
            ${CMAKE_CURRENT_SOURCE_DIR}/src/ble_nus.gatt ${BLE_GATT_H}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/ble_nus.gatt
    VERBATIM)
add_custom_target(ble_nus_gatt DEPENDS ${BLE_GATT_H})

add_executable(rover_fw
    src/main.c
    src/ble_link.c
    src/ble_frag.c
    src/cmd.c
    src/motors.c
    src/odo.c
    src/sonar.c
    ${BLE_GATT_H}
)
add_dependencies(rover_fw ble_nus_gatt)

target_include_directories(rover_fw PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)

target_link_libraries(rover_fw
    pico_stdlib
    pico_multicore
    pico_cyw43_arch_none
    pico_btstack_ble
    pico_btstack_cyw43
    hardware_i2c
    hardware_pwm
    hardware_watchdog
)

# TLV btstack (bonding) redirigé hors zone OTA du firmware_c_ble (même layout).
target_compile_definitions(rover_fw PRIVATE
    PICO_FLASH_BANK_STORAGE_OFFSET=0x1F1000
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=20000)

target_compile_options(rover_fw PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
target_link_options(rover_fw PRIVATE -Wl,--gc-sections)
