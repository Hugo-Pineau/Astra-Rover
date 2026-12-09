// config.h — configuration centrale du firmware Rover (Pico W)
// Aucun code moteur : le rover est piloté en WiFi (TCP 4242) + BLE + console USB + capteurs uniquement.
// FICHIER FUSIONNÉ _work/integration2 : constantes de _work/integration (p-odo, p-secu,
// p-alertes, p-conf, p-netplus, p-ble, p-logbox, p-tests) + vague 2 (q-lowpower, q-otasign,
// q-tls). Le module ultrason (SRF05 GP16/GP17, servo GP22, anti-collision) et le layout
// flash OTA ci-dessous sont STRICTEMENT inchangés (vérifié par hash SHA256 en fin de fusion).
#pragma once

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/cyw43_arch.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/watchdog.h"
#include "hardware/timer.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "lwip/tcp.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"

// ---- reseau ----
#define WIFI_PASS       "***REMOVED***"
#define AP_SSID         "RoverAP"
#define AP_PASS         "***REMOVED***"
#define TCP_PORT        4242
// Canal TLS optionnel (option CMake ROVER_TLS=ON, OFF par defaut) : altcp_tls +
// mbedTLS, port 4243, MEME protocole texte + auth que 4242 (jamais de remplacement
// de 4242 : compat OTA frp + appli). Cert/cle auto-signes embarques (tls_cert.h,
// generes par tools/gen_cert.py). Le port 4242 plain RESTE OUVERT (compat).
#define TLS_PORT        4243
#define HTTP_PORT       8080   // mini serveur HTTP (httpd_min.c), auth ?token= obligatoire
#define FW_VERSION      "integration2-1.0"   // rapporté par GET /status.json et la commande "status"-adjacente
// Auth obligatoire sur TCP 4242 (et BLE) : la 1re ligne du client doit etre "auth <ROVER_TOKEN>".
// INDISPENSABLE avant toute exposition via relais Internet (le port sera public).
// *** PLACEHOLDER — AUCUN SECRET ICI *** (PHASE1 [1.3]) : le vrai token prod ne doit
// JAMAIS etre embarque dans le code public. Valeur par defaut non-secrete, a remplacer
// en PROD des le 1er boot (procédure runtime, depuis un client TCP/BLE/USB authentifie :
//     auth ASTRA-SET-PROD-TOKEN-HERE
//     settoken <TOKEN_PROD>
//     conf save            -> persiste cfg.rover_token en flash (secteur 0x1F0000)
//   puis se reconnecter avec "auth <TOKEN_PROD>". Lockout anti-bruteforce : 5 echecs -> 60 s.)
// Le token effectif est cfg.rover_token (cfgstore.c) : ROVER_TOKEN n'est que la valeur
// par defaut (modifiable à chaud par "settoken <t>" + persisté en flash par "conf save").
#define ROVER_TOKEN     "ASTRA-SET-PROD-TOKEN-HERE"
// RoverNet = WiFi du routeur de voyage GL.iNet (rejoint IONIS en PEAP) — PRIORITAIRE
#define ROVERNET_SSID   "RoverNet"
#define ROVERNET_PASS   "***REMOVED***"
// Hotspot du telephone embarque (fallback) :
#define PHONE_SSID      "RoverPhone"
#define PHONE_PASS      "***REMOVED***"

extern const char *WIFI_SSIDS[];
#define WIFI_NB_SSID    4   // WIFI_SSIDS[] defini dans wifi.c (taille fixe, mutable via wifi_cfg_*)

// ---- config persistée en flash (cfgstore.c, secteur 0x1F0000) : valeurs par defaut ----
// (chargées en RAM au boot par cfg_boot() si la flash est absente/invalide,
//  modifiables ensuite par les commandes TCP "set"/"settoken"/"wifi" + "conf save")
#define CFG_SPEED_MIN_DEF        15     // clamp bas de la commande "speed" (%)
#define CFG_SPEED_MAX_DEF        40     // clamp haut de la commande "speed" (%)
#define CFG_BAT_WARN_V_DEF       7.0f   // seuil batterie warning (V)
#define CFG_BAT_CRIT_V_DEF       0.0f   // (!) protection batterie DESACTIVEE volontairement — NE JAMAIS remettre 6.4f
                                           // (risque decharge profonde accepte ; ne pas rouvrir)

#define CFG_TILT_THRESHOLD_G_DEF 0.5f   // seuil devers (accelero, g)
#define CFG_ANTI_PATINAGE_DEF    1      // anti-patinage on/off (0/1)

// ---- basse conso / power-save CYW43 (chantier q-lowpower) : TOUT est OPT-IN ----
// CALIBRAGE.md 5c : les power-save du CYW43 ont cause des freezes connus sur ce rover
// (fix MicroPython = PM_NONE) -> le defaut reste "off" = CYW43_NONE_PM (comportement
// actuel, aucun changement sans commande explicite).
//   cfg.powersave      : 0=off (CYW43_NONE_PM), 1=min (CYW43_AGGRESSIVE_PM, PM1),
//                        2=perf (CYW43_PERFORMANCE_PM, PM2 = CYW43_DEFAULT_PM du chip)
//   cfg.powersave_auto : 0=off (defaut) ; 1 = si vbus=0 (batterie) + aucun client TCP/BLE
//                        + aucune commande depuis > POWERSAVE_IDLE_S + consignes nulles
//                        + pas de go/turn/OTA -> PM perf ; toute commande/client -> mode cfg
#define CFG_POWERSAVE_DEF      0      // mode PM persistant (commande "powersave off|min|perf")
#define CFG_POWERSAVE_AUTO_DEF 0      // mode auto (0/1, commande "set powersave_auto 0|1")
#define POWERSAVE_IDLE_S       30     // inactivite (s) avant passage auto en PM perf
#define SLEEP_MIN_S            1      // commande "sleep <s>" : bornes
#define SLEEP_MAX_S            3600
#define POWER_CPU_KHZ          125000 // horloge sys normale (RP2040)
#define POWER_SLEEP_CPU_KHZ    48000  // horloge sys pendant "sleep <s>" (CPU ralenti)

// ---- capteurs / actionneurs ----
#define I2C_IMU         i2c1
#define PIN_SDA_IMU     6
#define PIN_SCL_IMU     7
#define ADR_IMU         0x68

// ---- module ultrason SRF05 + servo : NE PAS TOUCHER (problèmes de connexion connus) ----
#define PIN_TRIG        16
#define PIN_ECHO        17
#define PIN_SERVO       22

#define CLIENT_IDLE_S   60      // client TCP inactif -> deconnexion

// ---- securite d'acces (auth TCP/BLE) ----
#define AUTH_MAX_FAILS    5      // 5 echecs d'auth consecutifs -> lockout
#define AUTH_LOCKOUT_S    60     // duree du lockout (secondes)
// Rate-limit : nombre max de commandes acceptees par seconde et par canal
// distant TCP 4242 / TLS 4243 / BLE NUS (variante firmware_c_ble : le BLE passe
// desormais par la MEME porte net_handle_line_remote, ring separe ; seule la
// console USB locale, filaire et jamais exposee, n'est pas limitee).
// 40 et non 20 : le client web en MAINTIEN de touche envoie ~25 "move"/s ; a 20
// la fenetre glissante etait saturee et le firmware repondait "err rate" a des
// commandes legitimes (c'etait le coeur du bug "touches actives / stop perdu",
// mesure : 78-87 % des relachements rejetes).
// SECURITE : "stop" est de toute facon EXEMPTE du rate-limit (net.c,
// net_handle_line_remote) : cette borne ne protege que contre une rafale
// d'ordres de mouvement, jamais contre un arret.
#define RATE_MAX_PER_S    40     // max 40 commandes/s par canal TCP/TLS/BLE ("err rate")

// ---- canal BLE NUS (ble.c, variante firmware_c_ble) ----
// Lien vise : PC -> Tailscale -> telephone -> BLE -> rover. BLE 4.2 (CYW43439,
// pas de 2M PHY) : le debit utile ne depend QUE du MTU negocie, d'ou le MTU 247.
//   MTU 23  : 20 o utiles/notification -> ~3-6 Ko/s  (insuffisant : tl 20 Hz x 250 o = 5 Ko/s)
//   MTU 247 : 244 o utiles/notification -> ~15-25 Ko/s (OK, meme a tl 20 Hz)
// MTU ATT vise. 247 = 244 octets utiles (en-tete ATT : opcode + handle + len = 3 o).
// A garder en phase avec ATT_REQUEST_BUFFER_SIZE de btstack_config.h (le seul
// levier reel de btstack 1.6.2, ATT_DEFAULT_MTU n'etant pas configurable).
#define BLE_ATT_MTU_MAX        247
// Connection interval demande au master (le telephone qui relaie) par
// gap_update_connection_parameters() a la connexion. Unite = 1,25 ms :
//   6  -> 7,5 ms (minimum BLE 4.2)    12 -> 15 ms
// Une seule notification de 244 o par intervalle suffit tres largement.
// NB iOS : Accessory Design Guidelines imposent interval_min >= 15 ms -> la
// demande 6/12 y est REFUSEE et le lien reste a ce que l'iPhone a choisi
// (~30 ms) ; passer BLE_CONN_INTERVAL_MIN a 12 si le relais est un iPhone.
#define BLE_CONN_INTERVAL_MIN  6     // 7,5 ms
#define BLE_CONN_INTERVAL_MAX  12    // 15 ms
#define BLE_CONN_LATENCY       0     // aucun saut d'intervalle : latence mini
#define BLE_CONN_TIMEOUT       400   // supervision timeout, unite 10 ms -> 4 s
// File TX BLE : 8 lignes de 256 o (au lieu de 160) pour qu'une ligne longue
// ("status", "scan", "log") tienne dans UNE notification de 244 o utiles.
#define BLE_TX_FIFO_N          8
#define BLE_TX_LINE_MAX        256

// ---- cadence de la telemetrie "tl" (net.c) ----
// TCP/TLS/HTTP : 20 Hz (inchange). BLE : 10 Hz par defaut (244 o utiles,
// ~100 o par ligne -> ~1 Ko/s, marge de securite sur un lien relaye par un
// telephone). Reglable a chaud par la commande "tlble <hz>" (1..20).
#define TL_PERIOD_US           50000u    // 20 Hz (TCP/TLS/HTTP)
#define TL_PERIOD_BLE_US       100000u   // 10 Hz (BLE)

// ---- BOOTSEL (arret d'urgence physique, logique rover : relache=0, appuye=1) ----
#define BOOTSEL_HOLD_MS   2000   // appui > 2 s -> moteurs_stop + LED erreur

// ---- alertes & surveillance (alerts.c) ----
// Batterie 2S LiPo via reg 0x08 du driver Yahboom : warn < bat_warn_v, critique < bat_crit_v
// (CALIBRAGE.md 5 : sous ~6,4 V le buck HW-316E ne sort plus 5 V -> rover muet).
// Les seuils EFFECTIFS sont cfg.bat_warn_v / cfg.bat_crit_v (persistés, cf p-conf) ;
// les hysteresis de relachement restent compile-time :
#define BAT_WARN_V      6.8f    // (defaut historique p-alertes ; effectif = cfg.bat_warn_v)
#define BAT_WARN_CLR_V  7.0f    // hysteresis warn  : relachement a >= 7,0 V
#define BAT_CRIT_V      0.0f    // (defaut historique p-alertes ; effectif = cfg.bat_crit_v = 0, protection DESACTIVEE — ne jamais remettre)
#define BAT_CRIT_CLR_V  6.8f    // hysteresis crit  : relachement a >= 6,8 V
#define BAT_POLL_MS     5000    // poll batterie dans la boucle principale (5 s)
// Inclinaison IMU (MPU-6050, AFS +-8 g -> 4096 LSB/g) : |ax| ou |ay| > seuil g (~30 deg)
#define IMU_LSB_PER_G   4096
#define TILT_G          0.5f    // (defaut historique ; effectif = cfg.tilt_threshold_g)
#define TILT_LSB        ((int)(TILT_G * IMU_LSB_PER_G))   // 0,5 g = 2048 LSB (defaut)
#define TILT_HOLD_MS    1000    // duree mini de la condition avant alerte (anti-rebond)
#define IMU_POLL_MS     200     // poll IMU dans la boucle principale (200 ms)

// ---- anti-collision (ultrason SRF05 sur servo) : NE PAS TOUCHER ----
#define OBSTACLE_HARD_CM  15.0f  // < 15 cm : bloque TOUTES les directions
#define OBSTACLE_STOP_CM  25.0f  // < 25 cm : bloque la composante AVANT
#define OBSTACLE_SLOW_CM  60.0f  // < 60 cm : ralentissement lineaire (0 a STOP, 1 a SLOW)
#define AC_POLL_MS        200    // periode de mesure ultrason (servo 90 deg = avant)

// ---- layout flash 2 Mo (OTA) : NE PAS TOUCHER ----
//   0x10000000  slot A  = firmware actif (le bootrom demarre ici)
//   0x10080000  slot BK = backup du firmware A (anti-brick)
//   0x10100000  slot B  = nouveau firmware recu par TCP
//   0x101FE000  meta backup (magic,len,crc de A)
//   0x101FF000  meta OTA    (magic,len,crc de B)
#define XIPB          0x10000000u
#define SLOT_BK_OFF   0x080000u
#define SLOT_B_OFF    0x100000u
#define META_BK_OFF   0x1FE000u
#define META_OFF      0x1FF000u
#define OTA_MAGIC     0x4F544E31u   // 'OTN1'
#define OTA_MAGIC_BK  0x424B4F31u   // 'BKO1'
#define SLOT_B_MAX    0x7F000u      // slot A = 512 Ko max avant BK : rester dessous
#define SLOT_BK_MAX   0x80000u

typedef struct { uint32_t magic, len, crc, pad; } ota_meta_t;

// ---- layout flash FINAL (fusion _work/integration) — zone donnees 0x1E0000..0x1F2FFF ----
//   0x1E0000..0x1EEFFF  black box : ring 15 secteurs x 4 Ko (blackbox.c, BB_BASE)
//   0x1EF000..0x1EFFFF  macros persistees : 1 secteur 4 Ko (macro.c, BB_MACRO_OFF)
//   0x1F0000..0x1F0FFF  config persistée : 1 secteur 4 Ko (cfgstore.c, CFG_FLASH_OFF)
//   0x1F1000..0x1F2FFF  TLV btstack (bonding BLE) : 2 secteurs (PICO_FLASH_BANK_STORAGE_OFFSET=0x1F1000,
//                       sinon par defaut 0x1FE000..0x1FFFFF = meta OTA !)
//   0x1FE000 / 0x1FF000 meta OTA backup/slot B : INCHANGEES (voir ci-dessus)

// ---- OTA signée (Ed25519, chantier q-otasign) : cle PUBLIQUE embarquée ----
// La cle publique Ed25519 (32 octets, 64 caractères hex) sert a verifier la
// signature des images OTA ("flashs <len> <sig_hex 128 car.>") AVANT toute
// erase/ecriture du slot B (le port 4242 est exposé via relais public : le CRC
// seul ne protege pas d'un relais compromis). La cle PRIVEE reste cote PC
// (tools/sign_ota.py) — JAMAIS dans le firmware.
// Chaîne VIDE ("") = vérification désactivée : "flash <len>" (CRC seul) reste
// disponible et "flashs" repond "err no_key".
// *** CECI EST LA CLE DE DEVELOPPEMENT DU CHANTIER q-otasign — A REMPLACER
//     PAR LA CLE PUBLIQUE DE PROD AVANT DEPLOIEMENT (tools/sign_ota.py --keygen) ***
#ifndef OTA_ED25519_PUB
#define OTA_ED25519_PUB "883ff083efdf732e30df6ccc4e49c6b8115fee5613b15a5a85bdac64c733edf4"
#endif
// Active la signature compile-time (sizeof("")-1 == 0 -> 0) ; quand 0, le code
// Ed25519 est elimine au link (gc-sections) et "flash" reste utilisable.
#define OTA_SIG_ENABLED ((int)(sizeof(OTA_ED25519_PUB) - 1) == 64)
// "flash" non signé autorise quand meme si cle définie ? (defaut 0 = refusé,
// "err need_sign") — persistable via "set ota_allow_unsigned 0|1" (cfgstore, CFG_VERSION=2).
#define CFG_OTA_ALLOW_UNSIGNED_DEF 0

// 0 = logs verbeux off (RX:, alive, scan par AP) : chaque printf peut bloquer
// jusqu'a PICO_STDIO_USB_STDOUT_TIMEOUT_US si l'hote USB ne draine pas.
#ifndef LOG_VERBOSE
#define LOG_VERBOSE 0
#endif

// ---- LED de statut (Pico W, via CYW43 WL_GPIO_LED) ----
// led_alert (prioritaire sur led_state, voir led.c) : 2 = clignotement RAPIDE (tilt/err),
// 1 = clignotement LENT (warn batterie), 0 = led_state normal (fixe = client OK).
enum { LED_OFF=0, LED_BOOT, LED_WIFI_TRY, LED_WIFI_OK, LED_AP, LED_OTA, LED_CLIENT, LED_ERROR, LED_WARN_BAT };

// ---- flags des drivers CYW43 patches (SDK local) ----
extern volatile bool cyw43_pio_fatal;        // cyw43_bus_pio_spi.c : trame abandonnee sur timeout
extern volatile uint32_t cyw43_bus_error_count; // cyw43_ll.c : bus errors graves
