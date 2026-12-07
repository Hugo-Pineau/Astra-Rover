<<<<<<< HEAD
// cfgstore.h â€” configuration persistÃ©e en flash (secteur dÃ©diÃ© 0x1F0000, 4 Ko).
//
// Zone LIBRE du layout flash 2 Mo : on ne touche PAS aux slots OTA
// (A=0x0, BK=0x80000, B=0x100000) ni aux meta (0x1FE000 / 0x1FF000).
//   0x10000000 + 0x1F0000 = 0x101F0000, secteur 0x1F0000..0x1F0FFF (4 Ko).
//
// Structure en flash : magic + version + crc32 + champs.
// Lecture au boot (cfg_boot, avant wifi_init) si magic+version+crc OK, sinon
// valeurs par dÃ©faut de config.h. Ã‰criture atomique (cfg_save) :
// erase secteur + program pages, core1 parkÃ© EN RAM pendant toute
// l'Ã©criture (core1_pause/core1_parked de motors.c) et watchdog nourri.
//
// ---- HISTORIQUE DES VERSIONS (fusion integration2) ----
//   v1 : struct d'origine (anti_patinage + pad[3]).
//   v2 : ajout de powersave + powersave_auto (q-lowpower) et ota_allow_unsigned
//        (q-otasign, champ dÃ©diÃ© Ã  la place de l'ancien pad[0] ; la TAILLE de la
//        struct est inchangÃ©e : 4 octets de queue utilises au lieu de pad).
//   MIGRATION v1 -> v2 : REJETEE. cfg_flash_valid() exige version == CFG_VERSION :
//   une image v1 (ou toute image de version inconnue) est invalide -> cfg_boot()
//   retombe sur les dÃ©fauts de config.h (qui couvrent les 3 nouveaux champs :
//   CFG_POWERSAVE_DEF=0, CFG_POWERSAVE_AUTO_DEF=0, CFG_OTA_ALLOW_UNSIGNED_DEF=0).
//   Pas de complÃ©tion "silencieuse" d'une vieille image : on repart de dÃ©fauts
//   sÃ»rs (sÃ©curitÃ© : ota_allow_unsigned retombe Ã  0 = signature requise).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define CFG_FLASH_OFF   0x1F0000u    // offset relatif Ã  XIPB (0x10000000)
#define CFG_MAGIC       0x43464731u  // 'CFG1'
#define CFG_VERSION     2u           // v2 = powersave + powersave_auto (q-lowpower) + ota_allow_unsigned (q-otasign)

#define CFG_TOKEN_LEN   64
#define CFG_WIFI_MAX    4            // == WIFI_NB_SSID (config.h)
#define CFG_SSID_LEN    32
#define CFG_PASS_LEN    64

typedef struct {
    char ssid[CFG_SSID_LEN + 1];
    char pass[CFG_PASS_LEN + 1];
} cfg_wifi_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t crc;                    // crc32 de tout ce qui suit (champ crc exclu)
    char     rover_token[CFG_TOKEN_LEN];
    cfg_wifi_t wifi[CFG_WIFI_MAX];   // entrÃ©es vides : ssid[0] == 0
    int32_t  speed_min;              // clamp bas de la commande "speed" (%)
    int32_t  speed_max;              // clamp haut ( % )
    float    bat_warn_v;
    float    bat_crit_v;
    float    tilt_threshold_g;
    uint8_t  anti_patinage;          // 0/1
    uint8_t  powersave;              // q-lowpower : 0=off, 1=min, 2=perf (CYW43_NONE/AGGRESSIVE/PERFORMANCE_PM)
    uint8_t  powersave_auto;         // q-lowpower : 0/1, auto PM perf sur batterie+idle (defaut 0)
    uint8_t  ota_allow_unsigned;     // q-otasign : 0/1, autorise "flash" non signÃ© si clÃ© Ed25519 dÃ©finie (defaut 0)
} cfg_store_t;                       // (v1 avait anti_patinage + pad[3] : taille identique)

extern cfg_store_t cfg;   // config courante en RAM (token = cfg.rover_token)

void cfg_defaults(void);  // remplit cfg avec les valeurs par dÃ©faut de config.h
void cfg_boot(void);      // defaults + lecture flash (si magic+version+crc OK) + applique token + SSIDs wifi ; AVANT wifi_init
bool cfg_flash_valid(void);
int  cfg_save(void);      // Ã©criture atomique secteur 0x1F0000 (core1 parkÃ©, watchdog nourri) ; 0 ok, -1 err
void cfg_sync_wifi_from_wifi(void);  // table wifi courante (wifi.c) -> cfg.wifi
=======
// cfgstore.h â€” configuration persistÃ©e en flash (secteur dÃ©diÃ© 0x1F0000, 4 Ko).
//
// Zone LIBRE du layout flash 2 Mo : on ne touche PAS aux slots OTA
// (A=0x0, BK=0x80000, B=0x100000) ni aux meta (0x1FE000 / 0x1FF000).
//   0x10000000 + 0x1F0000 = 0x101F0000, secteur 0x1F0000..0x1F0FFF (4 Ko).
//
// Structure en flash : magic + version + crc32 + champs.
// Lecture au boot (cfg_boot, avant wifi_init) si magic+version+crc OK, sinon
// valeurs par dÃ©faut de config.h. Ã‰criture atomique (cfg_save) :
// erase secteur + program pages, core1 parkÃ© EN RAM pendant toute
// l'Ã©criture (core1_pause/core1_parked de motors.c) et watchdog nourri.
//
// ---- HISTORIQUE DES VERSIONS (fusion integration2) ----
//   v1 : struct d'origine (anti_patinage + pad[3]).
//   v2 : ajout de powersave + powersave_auto (q-lowpower) et ota_allow_unsigned
//        (q-otasign, champ dÃ©diÃ© Ã  la place de l'ancien pad[0] ; la TAILLE de la
//        struct est inchangÃ©e : 4 octets de queue utilises au lieu de pad).
//   MIGRATION v1 -> v2 : REJETEE. cfg_flash_valid() exige version == CFG_VERSION :
//   une image v1 (ou toute image de version inconnue) est invalide -> cfg_boot()
//   retombe sur les dÃ©fauts de config.h (qui couvrent les 3 nouveaux champs :
//   CFG_POWERSAVE_DEF=0, CFG_POWERSAVE_AUTO_DEF=0, CFG_OTA_ALLOW_UNSIGNED_DEF=0).
//   Pas de complÃ©tion "silencieuse" d'une vieille image : on repart de dÃ©fauts
//   sÃ»rs (sÃ©curitÃ© : ota_allow_unsigned retombe Ã  0 = signature requise).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define CFG_FLASH_OFF   0x1F0000u    // offset relatif Ã  XIPB (0x10000000)
#define CFG_MAGIC       0x43464731u  // 'CFG1'
#define CFG_VERSION     2u           // v2 = powersave + powersave_auto (q-lowpower) + ota_allow_unsigned (q-otasign)

#define CFG_TOKEN_LEN   64
#define CFG_WIFI_MAX    4            // == WIFI_NB_SSID (config.h)
#define CFG_SSID_LEN    32
#define CFG_PASS_LEN    64

typedef struct {
    char ssid[CFG_SSID_LEN + 1];
    char pass[CFG_PASS_LEN + 1];
} cfg_wifi_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t crc;                    // crc32 de tout ce qui suit (champ crc exclu)
    char     rover_token[CFG_TOKEN_LEN];
    cfg_wifi_t wifi[CFG_WIFI_MAX];   // entrÃ©es vides : ssid[0] == 0
    int32_t  speed_min;              // clamp bas de la commande "speed" (%)
    int32_t  speed_max;              // clamp haut ( % )
    float    bat_warn_v;
    float    bat_crit_v;
    float    tilt_threshold_g;
    uint8_t  anti_patinage;          // 0/1
    uint8_t  powersave;              // q-lowpower : 0=off, 1=min, 2=perf (CYW43_NONE/AGGRESSIVE/PERFORMANCE_PM)
    uint8_t  powersave_auto;         // q-lowpower : 0/1, auto PM perf sur batterie+idle (defaut 0)
    uint8_t  ota_allow_unsigned;     // q-otasign : 0/1, autorise "flash" non signÃ© si clÃ© Ed25519 dÃ©finie (defaut 0)
} cfg_store_t;                       // (v1 avait anti_patinage + pad[3] : taille identique)

extern cfg_store_t cfg;   // config courante en RAM (token = cfg.rover_token)

void cfg_defaults(void);  // remplit cfg avec les valeurs par dÃ©faut de config.h
void cfg_boot(void);      // defaults + lecture flash (si magic+version+crc OK) + applique token + SSIDs wifi ; AVANT wifi_init
bool cfg_flash_valid(void);
int  cfg_save(void);      // Ã©criture atomique secteur 0x1F0000 (core1 parkÃ©, watchdog nourri) ; 0 ok, -1 err
void cfg_sync_wifi_from_wifi(void);  // table wifi courante (wifi.c) -> cfg.wifi
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
