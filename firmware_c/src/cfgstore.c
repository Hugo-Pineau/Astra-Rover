<<<<<<< HEAD
// cfgstore.c â€” configuration persistÃ©e en flash, secteur dÃ©diÃ© 0x1F0000 (4 Ko, zone LIBRE).
//
//  - cfg_boot() : lecture au boot (XIP, pas d'operation flash) si magic+version+crc OK,
//    sinon valeurs par dÃ©faut de config.h ; applique le token (cfg.rover_token, lu par
//    net.c) et la table des SSIDs (wifi.c) AVANT wifi_init.
//  - cfg_save() : Ã©criture atomique = erase du secteur + program page par page,
//    core1 parkÃ© EN RAM pendant TOUTE l'Ã©criture (core1_pause/core1_parked de motors.c,
//    handshake + __sev() au rÃ©veil, identique au park OTA) et watchdog nourri pendant.
//    flash_range_erase/program du SDK 2.1.1 sont __no_inline_not_in_flash_func (RAM),
//    on les appelle IRQ off comme ota.c ; la source du program est un buffer en RAM.
#include "config.h"
#include "cfgstore.h"
#include "wifi.h"
#include "motors.h"    // core1_pause / core1_parked

_Static_assert(sizeof(cfg_store_t) <= FLASH_SECTOR_SIZE, "cfg_store_t tient dans un secteur 4 Ko");
_Static_assert(WIFI_NB_SSID == CFG_WIFI_MAX, "WIFI_NB_SSID == CFG_WIFI_MAX");

cfg_store_t cfg;

// ---- CRC32 (poly 0xEDB88320, init 0xFFFFFFFF, final ~) â€” mÃªme algo que ota.c ----
static uint32_t crc32_calc(const uint8_t *d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    }
    return ~c;
}

static uint32_t cfg_crc_of(const cfg_store_t *s) {
    return crc32_calc((const uint8_t *)s + offsetof(cfg_store_t, rover_token),
                      sizeof(cfg_store_t) - offsetof(cfg_store_t, rover_token));
}

void cfg_defaults(void) {
    memset(&cfg, 0, sizeof cfg);
    strncpy(cfg.rover_token, ROVER_TOKEN, CFG_TOKEN_LEN - 1);
    cfg.rover_token[CFG_TOKEN_LEN - 1] = 0;
    cfg.speed_min        = CFG_SPEED_MIN_DEF;
    cfg.speed_max        = CFG_SPEED_MAX_DEF;
    cfg.bat_warn_v       = CFG_BAT_WARN_V_DEF;
    cfg.bat_crit_v       = 6.4f;   // PHASE1 [1.2] protection batterie 2S LiPo : lockout a 6,4 V
                                   // (BAT_CRIT_V historique ; sous ~6,4 V le buck HW-316E ne sort
                                   // plus 5 V -> rover muet). L'ancienne valeur 0 = lockout DESACTIVE
                                   // (risque de decharge profonde, deja constate a 4,0 V).
                                   // Runtime : "set bat_crit_v 6.4" + "conf save" ;
                                   // relachement hysteresis a >= 6,8 V (BAT_CRIT_CLR_V, alerts.c).
                                   // CFG_BAT_CRIT_V_DEF (config.h) aligne sur 6,4 V pour coherence.
    cfg.tilt_threshold_g = CFG_TILT_THRESHOLD_G_DEF;
    cfg.anti_patinage    = CFG_ANTI_PATINAGE_DEF;
    cfg.powersave        = CFG_POWERSAVE_DEF;        // q-lowpower : PM CYW43 off par defaut (CALIBRAGE 5c)
    cfg.powersave_auto   = CFG_POWERSAVE_AUTO_DEF;   // q-lowpower : auto desactive par defaut
    cfg.ota_allow_unsigned = CFG_OTA_ALLOW_UNSIGNED_DEF;  // q-otasign : "flash" non signe refuse par defaut
}

// sanity de l'image lue en flash (NaN compris) : si doute -> dÃ©faut, jamais de crash
static bool cfg_sane(const cfg_store_t *f) {
    if (!f->rover_token[0] || f->rover_token[CFG_TOKEN_LEN - 1] != 0) return false;
    if (f->speed_min < 1 || f->speed_min > 100) return false;
    if (f->speed_max < 1 || f->speed_max > 100) return false;
    if (f->speed_min > f->speed_max) return false;
    if (!(f->bat_warn_v >= 0.0f && f->bat_warn_v <= 25.0f)) return false;
    if (!(f->bat_crit_v >= 0.0f && f->bat_crit_v <= 25.0f)) return false;
    if (!(f->tilt_threshold_g >= 0.0f && f->tilt_threshold_g <= 5.0f)) return false;
    if (f->anti_patinage > 1) return false;
    if (f->powersave > 2) return false;        // q-lowpower : 0=off, 1=min, 2=perf
    if (f->powersave_auto > 1) return false;
    if (f->ota_allow_unsigned > 1) return false;   // q-otasign
    for (int i = 0; i < CFG_WIFI_MAX; i++) {
        if (f->wifi[i].ssid[CFG_SSID_LEN] != 0) return false;
        if (f->wifi[i].pass[CFG_PASS_LEN] != 0) return false;
    }
    return true;
}

bool cfg_flash_valid(void) {
    // MIGRATION (fusion integration2) : version == CFG_VERSION (2) EXIGE ->
    // une image v1 (avant q-lowpower/q-otasign) est REJETEE, pas complÃ©tÃ©e :
    // cfg_boot() retombe alors sur cfg_defaults() qui couvrent powersave,
    // powersave_auto ET ota_allow_unsigned (defauts sÃ»rs, ota_allow_unsigned=0).
    const cfg_store_t *f = (const cfg_store_t *)(XIPB + CFG_FLASH_OFF);
    return f->magic == CFG_MAGIC && f->version == CFG_VERSION &&
           cfg_crc_of(f) == f->crc && cfg_sane(f);
}

void cfg_sync_wifi_from_wifi(void) {
    for (int i = 0; i < CFG_WIFI_MAX; i++) {
        const char *s = wifi_cfg_ssid(i);
        const char *p = wifi_cfg_pass(i);
        memset(&cfg.wifi[i], 0, sizeof cfg.wifi[i]);
        if (s) strncpy(cfg.wifi[i].ssid, s, CFG_SSID_LEN);
        if (p) strncpy(cfg.wifi[i].pass, p, CFG_PASS_LEN);
    }
}

// Charge la config au boot : dÃ©faut, puis flash si valide ; applique token + SSIDs.
// A appeler depuis main() AVANT wifi_init().
void cfg_boot(void) {
    cfg_defaults();
    wifi_cfg_defaults();          // table wifi = dÃ©fauts de compilation (wifi.c)
    if (cfg_flash_valid()) {
        const cfg_store_t *f = (const cfg_store_t *)(XIPB + CFG_FLASH_OFF);
        cfg = *f;                 // copie XIP -> RAM (lecture seule, autorisee hors flash op)
        cfg.rover_token[CFG_TOKEN_LEN - 1] = 0;
        for (int i = 0; i < CFG_WIFI_MAX; i++) {
            cfg.wifi[i].ssid[CFG_SSID_LEN] = 0;
            cfg.wifi[i].pass[CFG_PASS_LEN] = 0;
            if (cfg.wifi[i].ssid[0]) wifi_cfg_set(i, cfg.wifi[i].ssid, cfg.wifi[i].pass);
            else                     wifi_cfg_clear(i);
        }
        printf("CFG: chargee depuis flash 0x%06lx (crc=%08lx)\n",
               (unsigned long)CFG_FLASH_OFF, (unsigned long)cfg.crc);
    } else {
        cfg_sync_wifi_from_wifi();   // cfg.wifi reflete les dÃ©fauts wifi
        printf("CFG: flash absente/invalide -> valeurs par defaut\n");
    }
    printf("CFG: token='%s' speed=[%ld..%ld] bat_warn=%.1f bat_crit=%.1f tilt=%.2f anti_pat=%d powersave=%d auto=%d ota_unsigned=%d\n",
           cfg.rover_token, (long)cfg.speed_min, (long)cfg.speed_max,
           (double)cfg.bat_warn_v, (double)cfg.bat_crit_v,
           (double)cfg.tilt_threshold_g, (int)cfg.anti_patinage,
           (int)cfg.powersave, (int)cfg.powersave_auto, (int)cfg.ota_allow_unsigned);
}

// Ecriture atomique du secteur 0x1F0000 : erase secteur + program page par page.
// core1 est parkÃ© EN RAM pendant toute l'Ã©criture (comme pour l'OTA) et le watchdog
// est nourri pendant l'attente du park et entre les opÃ©rations flash.
// Retourne 0 si OK (et vÃ©rifiÃ© en relisant la flash), -1 sinon.
int cfg_save(void) {
    static uint8_t buf[FLASH_SECTOR_SIZE];   // source du program : RAM, jamais XIP
    cfg_sync_wifi_from_wifi();               // table wifi courante -> image
    memset(buf, 0xFF, sizeof buf);
    cfg_store_t img = cfg;
    img.magic   = CFG_MAGIC;
    img.version = CFG_VERSION;
    img.crc     = cfg_crc_of(&img);
    memcpy(buf, &img, sizeof img);

    // 1. park core1 EN RAM (handshake identique au park OTA de net.c)
    core1_pause = 1;
    __compiler_memory_barrier();
    uint32_t t0 = time_us_32();
    while (!core1_parked && (int32_t)(time_us_32() - t0) < 200000) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();   // le rÃ©seau reste vivant pendant l'attente du park (N1)
        sleep_us(200);
    }
    if (!core1_parked) {
        core1_pause = 0;
        __compiler_memory_barrier();
        __sev();
        printf("CFG: save annulee, core1 non parque\n");
        return -1;
    }

    // 2. erase secteur + program pages, IRQ off, watchdog nourri entre chaque
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(CFG_FLASH_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    for (uint32_t off = 0; off < FLASH_SECTOR_SIZE; off += FLASH_PAGE_SIZE) {
        flash_range_program(CFG_FLASH_OFF + off, buf + off, FLASH_PAGE_SIZE);
        watchdog_update();
    }
    restore_interrupts(ints);
    watchdog_update();

    // 3. rÃ©veil de core1 APRES la fin des opÃ©rations flash
    core1_pause = 0;
    __compiler_memory_barrier();
    __sev();

    // 4. vÃ©rification : relit la flash et compare
    const cfg_store_t *f = (const cfg_store_t *)(XIPB + CFG_FLASH_OFF);
    if (f->magic != CFG_MAGIC || f->crc != img.crc ||
        memcmp(f, &img, sizeof img) != 0) {
        printf("CFG: verification flash KO\n");
        return -1;
    }
    printf("CFG: sauvegarde flash OK (0x%06lx, crc=%08lx)\n",
           (unsigned long)CFG_FLASH_OFF, (unsigned long)img.crc);
    return 0;
}
=======
// cfgstore.c â€” configuration persistÃ©e en flash, secteur dÃ©diÃ© 0x1F0000 (4 Ko, zone LIBRE).
//
//  - cfg_boot() : lecture au boot (XIP, pas d'operation flash) si magic+version+crc OK,
//    sinon valeurs par dÃ©faut de config.h ; applique le token (cfg.rover_token, lu par
//    net.c) et la table des SSIDs (wifi.c) AVANT wifi_init.
//  - cfg_save() : Ã©criture atomique = erase du secteur + program page par page,
//    core1 parkÃ© EN RAM pendant TOUTE l'Ã©criture (core1_pause/core1_parked de motors.c,
//    handshake + __sev() au rÃ©veil, identique au park OTA) et watchdog nourri pendant.
//    flash_range_erase/program du SDK 2.1.1 sont __no_inline_not_in_flash_func (RAM),
//    on les appelle IRQ off comme ota.c ; la source du program est un buffer en RAM.
#include "config.h"
#include "cfgstore.h"
#include "wifi.h"
#include "motors.h"    // core1_pause / core1_parked

_Static_assert(sizeof(cfg_store_t) <= FLASH_SECTOR_SIZE, "cfg_store_t tient dans un secteur 4 Ko");
_Static_assert(WIFI_NB_SSID == CFG_WIFI_MAX, "WIFI_NB_SSID == CFG_WIFI_MAX");

cfg_store_t cfg;

// ---- CRC32 (poly 0xEDB88320, init 0xFFFFFFFF, final ~) â€” mÃªme algo que ota.c ----
static uint32_t crc32_calc(const uint8_t *d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    }
    return ~c;
}

static uint32_t cfg_crc_of(const cfg_store_t *s) {
    return crc32_calc((const uint8_t *)s + offsetof(cfg_store_t, rover_token),
                      sizeof(cfg_store_t) - offsetof(cfg_store_t, rover_token));
}

void cfg_defaults(void) {
    memset(&cfg, 0, sizeof cfg);
    strncpy(cfg.rover_token, ROVER_TOKEN, CFG_TOKEN_LEN - 1);
    cfg.rover_token[CFG_TOKEN_LEN - 1] = 0;
    cfg.speed_min        = CFG_SPEED_MIN_DEF;
    cfg.speed_max        = CFG_SPEED_MAX_DEF;
    cfg.bat_warn_v       = CFG_BAT_WARN_V_DEF;
    cfg.bat_crit_v       = 6.4f;   // PHASE1 [1.2] protection batterie 2S LiPo : lockout a 6,4 V
                                   // (BAT_CRIT_V historique ; sous ~6,4 V le buck HW-316E ne sort
                                   // plus 5 V -> rover muet). L'ancienne valeur 0 = lockout DESACTIVE
                                   // (risque de decharge profonde, deja constate a 4,0 V).
                                   // Runtime : "set bat_crit_v 6.4" + "conf save" ;
                                   // relachement hysteresis a >= 6,8 V (BAT_CRIT_CLR_V, alerts.c).
                                   // CFG_BAT_CRIT_V_DEF (config.h) aligne sur 6,4 V pour coherence.
    cfg.tilt_threshold_g = CFG_TILT_THRESHOLD_G_DEF;
    cfg.anti_patinage    = CFG_ANTI_PATINAGE_DEF;
    cfg.powersave        = CFG_POWERSAVE_DEF;        // q-lowpower : PM CYW43 off par defaut (CALIBRAGE 5c)
    cfg.powersave_auto   = CFG_POWERSAVE_AUTO_DEF;   // q-lowpower : auto desactive par defaut
    cfg.ota_allow_unsigned = CFG_OTA_ALLOW_UNSIGNED_DEF;  // q-otasign : "flash" non signe refuse par defaut
}

// sanity de l'image lue en flash (NaN compris) : si doute -> dÃ©faut, jamais de crash
static bool cfg_sane(const cfg_store_t *f) {
    if (!f->rover_token[0] || f->rover_token[CFG_TOKEN_LEN - 1] != 0) return false;
    if (f->speed_min < 1 || f->speed_min > 100) return false;
    if (f->speed_max < 1 || f->speed_max > 100) return false;
    if (f->speed_min > f->speed_max) return false;
    if (!(f->bat_warn_v >= 0.0f && f->bat_warn_v <= 25.0f)) return false;
    if (!(f->bat_crit_v >= 0.0f && f->bat_crit_v <= 25.0f)) return false;
    if (!(f->tilt_threshold_g >= 0.0f && f->tilt_threshold_g <= 5.0f)) return false;
    if (f->anti_patinage > 1) return false;
    if (f->powersave > 2) return false;        // q-lowpower : 0=off, 1=min, 2=perf
    if (f->powersave_auto > 1) return false;
    if (f->ota_allow_unsigned > 1) return false;   // q-otasign
    for (int i = 0; i < CFG_WIFI_MAX; i++) {
        if (f->wifi[i].ssid[CFG_SSID_LEN] != 0) return false;
        if (f->wifi[i].pass[CFG_PASS_LEN] != 0) return false;
    }
    return true;
}

bool cfg_flash_valid(void) {
    // MIGRATION (fusion integration2) : version == CFG_VERSION (2) EXIGE ->
    // une image v1 (avant q-lowpower/q-otasign) est REJETEE, pas complÃ©tÃ©e :
    // cfg_boot() retombe alors sur cfg_defaults() qui couvrent powersave,
    // powersave_auto ET ota_allow_unsigned (defauts sÃ»rs, ota_allow_unsigned=0).
    const cfg_store_t *f = (const cfg_store_t *)(XIPB + CFG_FLASH_OFF);
    return f->magic == CFG_MAGIC && f->version == CFG_VERSION &&
           cfg_crc_of(f) == f->crc && cfg_sane(f);
}

void cfg_sync_wifi_from_wifi(void) {
    for (int i = 0; i < CFG_WIFI_MAX; i++) {
        const char *s = wifi_cfg_ssid(i);
        const char *p = wifi_cfg_pass(i);
        memset(&cfg.wifi[i], 0, sizeof cfg.wifi[i]);
        if (s) strncpy(cfg.wifi[i].ssid, s, CFG_SSID_LEN);
        if (p) strncpy(cfg.wifi[i].pass, p, CFG_PASS_LEN);
    }
}

// Charge la config au boot : dÃ©faut, puis flash si valide ; applique token + SSIDs.
// A appeler depuis main() AVANT wifi_init().
void cfg_boot(void) {
    cfg_defaults();
    wifi_cfg_defaults();          // table wifi = dÃ©fauts de compilation (wifi.c)
    if (cfg_flash_valid()) {
        const cfg_store_t *f = (const cfg_store_t *)(XIPB + CFG_FLASH_OFF);
        cfg = *f;                 // copie XIP -> RAM (lecture seule, autorisee hors flash op)
        cfg.rover_token[CFG_TOKEN_LEN - 1] = 0;
        for (int i = 0; i < CFG_WIFI_MAX; i++) {
            cfg.wifi[i].ssid[CFG_SSID_LEN] = 0;
            cfg.wifi[i].pass[CFG_PASS_LEN] = 0;
            if (cfg.wifi[i].ssid[0]) wifi_cfg_set(i, cfg.wifi[i].ssid, cfg.wifi[i].pass);
            else                     wifi_cfg_clear(i);
        }
        printf("CFG: chargee depuis flash 0x%06lx (crc=%08lx)\n",
               (unsigned long)CFG_FLASH_OFF, (unsigned long)cfg.crc);
    } else {
        cfg_sync_wifi_from_wifi();   // cfg.wifi reflete les dÃ©fauts wifi
        printf("CFG: flash absente/invalide -> valeurs par defaut\n");
    }
    printf("CFG: token='%s' speed=[%ld..%ld] bat_warn=%.1f bat_crit=%.1f tilt=%.2f anti_pat=%d powersave=%d auto=%d ota_unsigned=%d\n",
           cfg.rover_token, (long)cfg.speed_min, (long)cfg.speed_max,
           (double)cfg.bat_warn_v, (double)cfg.bat_crit_v,
           (double)cfg.tilt_threshold_g, (int)cfg.anti_patinage,
           (int)cfg.powersave, (int)cfg.powersave_auto, (int)cfg.ota_allow_unsigned);
}

// Ecriture atomique du secteur 0x1F0000 : erase secteur + program page par page.
// core1 est parkÃ© EN RAM pendant toute l'Ã©criture (comme pour l'OTA) et le watchdog
// est nourri pendant l'attente du park et entre les opÃ©rations flash.
// Retourne 0 si OK (et vÃ©rifiÃ© en relisant la flash), -1 sinon.
int cfg_save(void) {
    static uint8_t buf[FLASH_SECTOR_SIZE];   // source du program : RAM, jamais XIP
    cfg_sync_wifi_from_wifi();               // table wifi courante -> image
    memset(buf, 0xFF, sizeof buf);
    cfg_store_t img = cfg;
    img.magic   = CFG_MAGIC;
    img.version = CFG_VERSION;
    img.crc     = cfg_crc_of(&img);
    memcpy(buf, &img, sizeof img);

    // 1. park core1 EN RAM (handshake identique au park OTA de net.c)
    core1_pause = 1;
    __compiler_memory_barrier();
    uint32_t t0 = time_us_32();
    while (!core1_parked && (int32_t)(time_us_32() - t0) < 200000) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();   // le rÃ©seau reste vivant pendant l'attente du park (N1)
        sleep_us(200);
    }
    if (!core1_parked) {
        core1_pause = 0;
        __compiler_memory_barrier();
        __sev();
        printf("CFG: save annulee, core1 non parque\n");
        return -1;
    }

    // 2. erase secteur + program pages, IRQ off, watchdog nourri entre chaque
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(CFG_FLASH_OFF, FLASH_SECTOR_SIZE);
    watchdog_update();
    for (uint32_t off = 0; off < FLASH_SECTOR_SIZE; off += FLASH_PAGE_SIZE) {
        flash_range_program(CFG_FLASH_OFF + off, buf + off, FLASH_PAGE_SIZE);
        watchdog_update();
    }
    restore_interrupts(ints);
    watchdog_update();

    // 3. rÃ©veil de core1 APRES la fin des opÃ©rations flash
    core1_pause = 0;
    __compiler_memory_barrier();
    __sev();

    // 4. vÃ©rification : relit la flash et compare
    const cfg_store_t *f = (const cfg_store_t *)(XIPB + CFG_FLASH_OFF);
    if (f->magic != CFG_MAGIC || f->crc != img.crc ||
        memcmp(f, &img, sizeof img) != 0) {
        printf("CFG: verification flash KO\n");
        return -1;
    }
    printf("CFG: sauvegarde flash OK (0x%06lx, crc=%08lx)\n",
           (unsigned long)CFG_FLASH_OFF, (unsigned long)img.crc);
    return 0;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
