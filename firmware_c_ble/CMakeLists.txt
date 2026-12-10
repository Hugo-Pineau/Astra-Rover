<<<<<<< Updated upstream
cmake_minimum_required(VERSION 3.13)

# Cible : Pico W (RP2040 + WiFi CYW43) — indispensable pour pico_cyw43_arch
set(PICO_BOARD pico_w CACHE STRING "" )

# stdio sur USB CDC (COMx) — FORCE avant pico_sdk_init, sinon printf part sur l'UART
set(PICO_STDIO_USB 1 CACHE BOOL "" FORCE)
set(PICO_STDIO_UART 0 CACHE BOOL "" FORCE)

# Pile core0 : 2 Ko par defaut trop juste (lwIP raw + printf + snprintf dans les callbacks)
set(PICO_STACK_SIZE 0x2000 CACHE STRING "" FORCE)
set(PICO_CORE1_STACK_SIZE 0x1000 CACHE STRING "" FORCE)

# Canal de controle CHIFFRE optionnel (TLS 4243, altcp_tls + mbedTLS) :
# -DROVER_TLS=ON (OFF par defaut). Le port 4242 plain reste toujours ouvert.
# ATTENTION TAILLE : altcp_tls + mbedTLS coute ~100-150 Ko de flash -> avec
# ROVER_BLE=ON le binaire depasse SLOT_B_MAX (0x7F000 = 520192 o) ; le build livrable avec
# TLS est DONC -DROVER_TLS=ON -DROVER_BLE=OFF (voir matrice dans le rapport).
option(ROVER_TLS "Canal TLS optionnel port 4243 (altcp_tls + mbedTLS, a cote de 4242)" OFF)

# mbedTLS (pico_mbedtls) lit sa config via MBEDTLS_CONFIG_FILE ; on force la
# config minimale de src/mbedtls_config.h (AVANT pico_sdk_init, qui traite
# src/rp2_common/pico_mbedtls/CMakeLists.txt).
set(PICO_MBEDTLS_CONFIG_FILE "${CMAKE_CURRENT_SOURCE_DIR}/src/mbedtls_config.h"
    CACHE STRING "Config mbedTLS du projet (minimale, serveur TLS 1.2 ECDHE-ECDSA)" FORCE)

# Chemin vers le SDK Raspberry Pi Pico
if (NOT DEFINED PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(rover_fw C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Build type : le toolchain SDK force CMAKE_BUILD_TYPE=Release par defaut, mais avec
# ROVER_BLE=ON un build Release (-O3) donne ~557 Ko > SLOT_B_MAX (0x7F000 = 516 Ko) :
# le firmware ne tiendrait plus dans le slot A OTA (0x80000) et l'OTA/backup casserait.
# => build effectif par defaut = MinSizeRel (-Os, ~483 Ko avec BLE, OK).
# Surcharge explicite : -DROVER_BUILD_TYPE=Release (hors contrainte OTA, ex. test RAM).
set(ROVER_BUILD_TYPE "MinSizeRel" CACHE STRING "Build type effectif (defaut MinSizeRel : contrainte SLOT_B_MAX 0x7F000 avec BLE)")
set(CMAKE_BUILD_TYPE "${ROVER_BUILD_TYPE}" CACHE STRING "Build type" FORCE)

pico_sdk_init()

# PICO_STACK_SIZE doit etre defini APRES pico_sdk_init (le SDK le remet a 0x800 sinon)
set(PICO_STACK_SIZE 0x2000)
set(PICO_CORE1_STACK_SIZE 0x1000)

# ---- Canal de secours BLE (Nordic UART Service) via pico_btstack + CYW43 ----
# En NO_SYS=1 (poll), cyw43_arch_poll() pompe AUSSI btstack : pico_btstack_cyw43
# branche le run loop btstack (btstack_run_loop_async_context) sur le MEME
# async_context que pico_cyw43_arch_lwip_poll. Aucun run loop btstack separe :
# la boucle principale continue d'appeler cyw43_arch_poll() (voir ble.h/ble.c).
# -DROVER_BLE=OFF desactive tout le BLE (le code compile sans, net.c n'appelle rien).
option(ROVER_BLE "Canal de secours BLE (NUS 6E400001-...) via pico_btstack" ON)

# Sources communes (fusion de tous les chantiers p-* + vague 2 q-lowpower/q-otasign/q-tls)
set(ROVER_SOURCES
    src/main.c
    src/led.c
    src/sensors.c
    src/motors.c
    src/odo.c
    src/alerts.c
    src/cfgstore.c
    src/ota.c
    src/ed25519.c    # q-otasign : SHA-512 + Ed25519 verify (OTA signée)
    src/power.c      # q-lowpower : vbus, PM CYW43, powersave_auto, sleep
    src/wifi.c
    src/net.c
    src/mdns_svc.c
    src/httpd_min.c
    src/clock.c
    src/blackbox.c
    src/macro.c
)

if (ROVER_BLE)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    if (NOT PICO_BTSTACK_PATH)
        set(PICO_BTSTACK_PATH ${PICO_SDK_PATH}/lib/btstack)
    endif()
    # header GATT genere depuis src/ble_nus.gatt (GAP "AstraRover" + #import nordic_spp_service.gatt)
    set(BLE_GATT_H ${CMAKE_CURRENT_BINARY_DIR}/generated/ble_nus.h)
    add_custom_command(OUTPUT ${BLE_GATT_H}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/generated
        COMMAND ${Python3_EXECUTABLE} ${PICO_BTSTACK_PATH}/tool/compile_gatt.py
                ${CMAKE_CURRENT_SOURCE_DIR}/src/ble_nus.gatt ${BLE_GATT_H}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/ble_nus.gatt
        VERBATIM)
    add_custom_target(ble_nus_gatt DEPENDS ${BLE_GATT_H})
    # ble_frag.c : fragmentation des notifications selon le MTU (logique pure,
    # sans btstack -> egalement compilee par tests/test_ble_frag.c sur l'hote).
    list(APPEND ROVER_SOURCES src/ble.c src/ble_frag.c ${BLE_GATT_H})
endif()

# ---- Canal TLS optionnel (port 4243) : src/tls.c + altcp_tls (lwIP) + mbedTLS ----
if (ROVER_TLS)
    list(APPEND ROVER_SOURCES src/tls.c)
endif()

add_executable(rover_fw ${ROVER_SOURCES})

# WiFi CYW43 + lwIP en mode poll (NO_SYS=1) : toutes les callbacks lwIP
# tournent sur core0 via cyw43_arch_poll(). core1 ne fait que la boucle moteurs.
target_link_libraries(rover_fw
    pico_stdlib
    pico_multicore
    pico_cyw43_arch_lwip_poll
    pico_lwip_mdns
    pico_lwip_sntp
    hardware_i2c
    hardware_pwm
    hardware_watchdog
    hardware_timer
    hardware_rtc
)

if (ROVER_BLE)
    add_dependencies(rover_fw ble_nus_gatt)
    target_include_directories(rover_fw PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    # pico_btstack_cyw43 tire pico_btstack_hci_transport_cyw43, qui definit
    # CYW43_ENABLE_BLUETOOTH=1 -> cyw43_arch_init() branche btstack_cyw43_init()
    # (btstack run loop async_context + hci_init(hci_transport_cyw43_instance())).
    target_link_libraries(rover_fw pico_btstack_ble pico_btstack_cyw43)
    # Le TLV btstack (cles de bonding) irait par DEFAUT dans les 2 derniers
    # secteurs flash 0x1FE000..0x1FFFFF = meta OTA (META_BK_OFF/META_OFF) !
    # On le redirige vers 0x1F1000 (2 secteurs 0x1F1000..0x1F2FFF, zone libre
    # entre cfg 0x1F0000 et meta OTA) : le layout OTA est inchange.
    target_compile_definitions(rover_fw PRIVATE ROVER_BLE=1 PICO_FLASH_BANK_STORAGE_OFFSET=0x1F1000)
else()
    target_compile_definitions(rover_fw PRIVATE ROVER_BLE=0)
endif()

if (ROVER_TLS)
    # altcp_tls (lwIP apps/altcp_tls, mbedTLS) + mbedTLS 2.28 (pico_mbedtls, config
    # minimale via PICO_MBEDTLS_CONFIG_FILE). altcp core est deja dans pico_lwip_core.
    # pico_mbedtls fournit mbedtls_hardware_poll() (pico_rand) pour l'entropie.
    target_link_libraries(rover_fw pico_lwip_mbedtls pico_mbedtls)
    target_compile_definitions(rover_fw PRIVATE ROVER_TLS=1)
else()
    target_compile_definitions(rover_fw PRIVATE ROVER_TLS=0)
endif()

target_include_directories(rover_fw PRIVATE src)

# PICO_STACK_SIZE est une MACRO C (crt0.S), pas une variable CMake :
# seule une compile definition la change vraiment (verifie au link via __StackBottom)
# PICO_STDIO_USB_STDOUT_TIMEOUT_US=20 ms : un printf ne doit pas bloquer 500 ms
# (hote USB qui ne draine pas) au milieu d'une boucle reseau -> STALL CYW43.
target_compile_definitions(rover_fw PRIVATE PICO_STACK_SIZE=0x2000 PICO_CORE1_STACK_SIZE=0x1000
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=20000)

# flags uniquement sur NOTRE cible (pas sur boot_stage2, sinon bs2_default.elf casserait)
target_compile_options(rover_fw PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
target_link_options(rover_fw PRIVATE -Wl,--gc-sections)

# Pas de pico_add_extra_outputs : on genere le .uf2 nous-memes (make_uf2.py),
# avec endMagic 0x0AB16F30 obligatoire (le bootrom rejette les blocs sinon).
=======
cmake_minimum_required(VERSION 3.13)

# Cible : Pico W (RP2040 + WiFi CYW43) — indispensable pour pico_cyw43_arch
set(PICO_BOARD pico_w CACHE STRING "" )

# stdio sur USB CDC (COMx) — FORCE avant pico_sdk_init, sinon printf part sur l'UART
set(PICO_STDIO_USB 1 CACHE BOOL "" FORCE)
set(PICO_STDIO_UART 0 CACHE BOOL "" FORCE)

# Pile core0 : 2 Ko par defaut trop juste (lwIP raw + printf + snprintf dans les callbacks)
set(PICO_STACK_SIZE 0x2000 CACHE STRING "" FORCE)
set(PICO_CORE1_STACK_SIZE 0x1000 CACHE STRING "" FORCE)

# Canal de controle CHIFFRE optionnel (TLS 4243, altcp_tls + mbedTLS) :
# -DROVER_TLS=ON (OFF par defaut). Le port 4242 plain reste toujours ouvert.
# ATTENTION TAILLE : altcp_tls + mbedTLS coute ~100-150 Ko de flash -> avec
# ROVER_BLE=ON le binaire depasse SLOT_B_MAX (0x7F000 = 520192 o) ; le build livrable avec
# TLS est DONC -DROVER_TLS=ON -DROVER_BLE=OFF (voir matrice dans le rapport).
option(ROVER_TLS "Canal TLS optionnel port 4243 (altcp_tls + mbedTLS, a cote de 4242)" OFF)

# mbedTLS (pico_mbedtls) lit sa config via MBEDTLS_CONFIG_FILE ; on force la
# config minimale de src/mbedtls_config.h (AVANT pico_sdk_init, qui traite
# src/rp2_common/pico_mbedtls/CMakeLists.txt).
set(PICO_MBEDTLS_CONFIG_FILE "${CMAKE_CURRENT_SOURCE_DIR}/src/mbedtls_config.h"
    CACHE STRING "Config mbedTLS du projet (minimale, serveur TLS 1.2 ECDHE-ECDSA)" FORCE)

# Chemin vers le SDK Raspberry Pi Pico
if (NOT DEFINED PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(rover_fw C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Build type : le toolchain SDK force CMAKE_BUILD_TYPE=Release par defaut, mais avec
# ROVER_BLE=ON un build Release (-O3) donne ~557 Ko > SLOT_B_MAX (0x7F000 = 516 Ko) :
# le firmware ne tiendrait plus dans le slot A OTA (0x80000) et l'OTA/backup casserait.
# => build effectif par defaut = MinSizeRel (-Os, ~483 Ko avec BLE, OK).
# Surcharge explicite : -DROVER_BUILD_TYPE=Release (hors contrainte OTA, ex. test RAM).
set(ROVER_BUILD_TYPE "MinSizeRel" CACHE STRING "Build type effectif (defaut MinSizeRel : contrainte SLOT_B_MAX 0x7F000 avec BLE)")
set(CMAKE_BUILD_TYPE "${ROVER_BUILD_TYPE}" CACHE STRING "Build type" FORCE)

pico_sdk_init()

# PICO_STACK_SIZE doit etre defini APRES pico_sdk_init (le SDK le remet a 0x800 sinon)
set(PICO_STACK_SIZE 0x2000)
set(PICO_CORE1_STACK_SIZE 0x1000)

# ---- Canal de secours BLE (Nordic UART Service) via pico_btstack + CYW43 ----
# En NO_SYS=1 (poll), cyw43_arch_poll() pompe AUSSI btstack : pico_btstack_cyw43
# branche le run loop btstack (btstack_run_loop_async_context) sur le MEME
# async_context que pico_cyw43_arch_lwip_poll. Aucun run loop btstack separe :
# la boucle principale continue d'appeler cyw43_arch_poll() (voir ble.h/ble.c).
# -DROVER_BLE=OFF desactive tout le BLE (le code compile sans, net.c n'appelle rien).
option(ROVER_BLE "Canal de secours BLE (NUS 6E400001-...) via pico_btstack" ON)

# Sources communes (fusion de tous les chantiers p-* + vague 2 q-lowpower/q-otasign/q-tls)
set(ROVER_SOURCES
    src/main.c
    src/led.c
    src/sensors.c
    src/motors.c
    src/odo.c
    src/alerts.c
    src/cfgstore.c
    src/ota.c
    src/ed25519.c    # q-otasign : SHA-512 + Ed25519 verify (OTA signée)
    src/power.c      # q-lowpower : vbus, PM CYW43, powersave_auto, sleep
    src/wifi.c
    src/net.c
    src/mdns_svc.c
    src/httpd_min.c
    src/clock.c
    src/blackbox.c
    src/macro.c
)

if (ROVER_BLE)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    if (NOT PICO_BTSTACK_PATH)
        set(PICO_BTSTACK_PATH ${PICO_SDK_PATH}/lib/btstack)
    endif()
    # header GATT genere depuis src/ble_nus.gatt (GAP "AstraRover" + #import nordic_spp_service.gatt)
    set(BLE_GATT_H ${CMAKE_CURRENT_BINARY_DIR}/generated/ble_nus.h)
    add_custom_command(OUTPUT ${BLE_GATT_H}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/generated
        COMMAND ${Python3_EXECUTABLE} ${PICO_BTSTACK_PATH}/tool/compile_gatt.py
                ${CMAKE_CURRENT_SOURCE_DIR}/src/ble_nus.gatt ${BLE_GATT_H}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/ble_nus.gatt
        VERBATIM)
    add_custom_target(ble_nus_gatt DEPENDS ${BLE_GATT_H})
    # ble_frag.c : fragmentation des notifications selon le MTU (logique pure,
    # sans btstack -> egalement compilee par tests/test_ble_frag.c sur l'hote).
    list(APPEND ROVER_SOURCES src/ble.c src/ble_frag.c ${BLE_GATT_H})
endif()

# ---- Canal TLS optionnel (port 4243) : src/tls.c + altcp_tls (lwIP) + mbedTLS ----
if (ROVER_TLS)
    list(APPEND ROVER_SOURCES src/tls.c)
endif()

add_executable(rover_fw ${ROVER_SOURCES})

# WiFi CYW43 + lwIP en mode poll (NO_SYS=1) : toutes les callbacks lwIP
# tournent sur core0 via cyw43_arch_poll(). core1 ne fait que la boucle moteurs.
target_link_libraries(rover_fw
    pico_stdlib
    pico_multicore
    pico_cyw43_arch_lwip_poll
    pico_lwip_mdns
    pico_lwip_sntp
    hardware_i2c
    hardware_pwm
    hardware_watchdog
    hardware_timer
    hardware_rtc
)

if (ROVER_BLE)
    add_dependencies(rover_fw ble_nus_gatt)
    target_include_directories(rover_fw PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    # pico_btstack_cyw43 tire pico_btstack_hci_transport_cyw43, qui definit
    # CYW43_ENABLE_BLUETOOTH=1 -> cyw43_arch_init() branche btstack_cyw43_init()
    # (btstack run loop async_context + hci_init(hci_transport_cyw43_instance())).
    target_link_libraries(rover_fw pico_btstack_ble pico_btstack_cyw43)
    # Le TLV btstack (cles de bonding) irait par DEFAUT dans les 2 derniers
    # secteurs flash 0x1FE000..0x1FFFFF = meta OTA (META_BK_OFF/META_OFF) !
    # On le redirige vers 0x1F1000 (2 secteurs 0x1F1000..0x1F2FFF, zone libre
    # entre cfg 0x1F0000 et meta OTA) : le layout OTA est inchange.
    target_compile_definitions(rover_fw PRIVATE ROVER_BLE=1 PICO_FLASH_BANK_STORAGE_OFFSET=0x1F1000)
else()
    target_compile_definitions(rover_fw PRIVATE ROVER_BLE=0)
endif()

if (ROVER_TLS)
    # altcp_tls (lwIP apps/altcp_tls, mbedTLS) + mbedTLS 2.28 (pico_mbedtls, config
    # minimale via PICO_MBEDTLS_CONFIG_FILE). altcp core est deja dans pico_lwip_core.
    # pico_mbedtls fournit mbedtls_hardware_poll() (pico_rand) pour l'entropie.
    target_link_libraries(rover_fw pico_lwip_mbedtls pico_mbedtls)
    target_compile_definitions(rover_fw PRIVATE ROVER_TLS=1)
else()
    target_compile_definitions(rover_fw PRIVATE ROVER_TLS=0)
endif()

target_include_directories(rover_fw PRIVATE src)

# PICO_STACK_SIZE est une MACRO C (crt0.S), pas une variable CMake :
# seule une compile definition la change vraiment (verifie au link via __StackBottom)
# PICO_STDIO_USB_STDOUT_TIMEOUT_US=20 ms : un printf ne doit pas bloquer 500 ms
# (hote USB qui ne draine pas) au milieu d'une boucle reseau -> STALL CYW43.
target_compile_definitions(rover_fw PRIVATE PICO_STACK_SIZE=0x2000 PICO_CORE1_STACK_SIZE=0x1000
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=20000)

# flags uniquement sur NOTRE cible (pas sur boot_stage2, sinon bs2_default.elf casserait)
target_compile_options(rover_fw PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
target_link_options(rover_fw PRIVATE -Wl,--gc-sections)

# Pas de pico_add_extra_outputs : on genere le .uf2 nous-memes (make_uf2.py),
# avec endMagic 0x0AB16F30 obligatoire (le bootrom rejette les blocs sinon).
>>>>>>> Stashed changes
