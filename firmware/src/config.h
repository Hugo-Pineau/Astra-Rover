// config.h — firmware_ble_native : variante 100% BLE, réécriture minimale.
// Toute la machinerie héritée du WiFi (lwIP/TCP/mDNS/HTTP/OTA/blackbox/macros/
// cfgstore) est absente : ce firmware ne fait QUE le pont NUS + moteurs.
#pragma once

#include <stdint.h>
#include <stddef.h>

// Token applicatif : la 1re ligne BLE doit etre "auth <NATIVE_TOKEN>".
// NOTE : firmware_c_ble lisait le token depuis la config flash (cfgstore,
// secteur 0x1F0000). Ici on le compile en dur — changer ici puis reflasher,
// OU relancer "settoken" via l'app si on repasse sur firmware_c_ble.
#define NATIVE_TOKEN    "ASTRA-CHANGE-ME-7f3d9a2c"

// ---- BLE ----
#define BLE_ADV_NAME        "AstraRover"
#define BLE_ATT_MTU_MAX     247     // plafond ATT (btstack_config.h ATT_REQUEST_BUFFER_SIZE = 247)
#define BLE_TX_FIFO_N       8
#define BLE_TX_LINE_MAX     256
#define BLE_RX_RING_N       8       // lignes recues en attente (IRQ -> main)

// ---- Moteurs Yahboom 4CH (I2C0 GP4/GP5 @ 0x26) ----
#define ADR_MOT         0x26
#define REG_PWM         0x07
#define REG_BAT         0x08
#define MOT_MAX         3600        // clamp par canal (doc Yahboom)
#define MOT_SPEED_DEF   25          // % applique a "move" (defaut securite)

// ---- Odometrie encodeurs (driver Yahboom 4CH, registres 0x20+i, int32 BE) ----
#define ODO_ENABLE            1        // 0 = pas d'odometrie (commande 'odo' -> err, zero I2C)
#define ODO_REG_ENC           0x20     // 1er registre compteur encodeur (0x20+i, i=0..3)
#define ODO_TICKS_PAR_TOUR    585      // impulsions encodeur par tour de roue (45 x 13)
#define ODO_DIAMETRE_ROUE_M   0.068    // DIAMETRE de la roue en metres (68 mm)
// m/tick = circonference (pi * DIAMETRE) / ticks par tour :
#define ODO_M_PAR_TICK        (3.14159265358979323846 * ODO_DIAMETRE_ROUE_M / ODO_TICKS_PAR_TOUR)
#define ODO_PERIODE_MS        50       // periode d'odo_update() dans core1 (20 Hz)

// ---- Telemetrie autonome 'tl' (ligne async prefixee 'tl ', routee PC vers SSE) ----
#define TL_PERIODE_MS         100      // emission dans la boucle core0 (10 Hz)

// ---- Capteur ultrason SRF05 + servo SG90 (mêmes broches que firmware_c) ----
#define PIN_TRIG        16
#define PIN_ECHO        17
#define PIN_SERVO       22          // PWM 50 Hz
