<<<<<<< HEAD
// alerts.c â€” alertes & surveillance du rover :
//
//   1. Batterie (lire_batterie_v(), reg 0x08 du driver Yahboom 0x26, I2C0) :
//        v < cfg.bat_warn_v  -> "warn bat_low <V>" + LED clignotement LENT
//        v < cfg.bat_crit_v  -> "warn bat_crit <V>" + moteurs_stop() + lockout
//      (seuils effectifs persistÃ©s en flash, p-conf ; dÃ©fauts = CFG_BAT_*_DEF de config.h)
//                                   + LED clignotement RAPIDE (seuil critique,
//                                     CALIBRAGE.md 5 : en dessous le buck HW-316E
//                                     ne sort plus 5 V -> materiel muet)
//      Poll toutes les BAT_POLL_MS (5 s) dans la boucle principale.
//      Hysteresis : crit relache a >= BAT_CRIT_CLR_V (6,8 V), warn a >= BAT_WARN_CLR_V (7,0 V).
//
//   2. Inclinaison / renversement via IMU (lire_imu(), MPU-6050 I2C1 GP6/GP7 @0x68,
//      AFS +-8 g -> 4096 LSB/g) : si |ax| ou |ay| > cfg.tilt_threshold_g (~0,5 g = ~30 deg)
//      pendant > 1 s
//      -> moteurs_stop() + "warn tilt" + lockout + LED RAPIDE.
//      Le tilt se relache apres > 1 s avec |ax|,|ay| <= 0,5 g.
//      Poll toutes les IMU_POLL_MS (200 ms) dans la boucle principale.
//
//   3. lockout : tant que bat_crit ou tilt est actif, les commandes move/mot sont
//      refusees ("err lockout") et moteurs_stop() est re-affirme a chaque poll.
//
//   4. Commande "status" : req_status positionne dans le callback TCP, ligne
//      construite et envoyee dans la boucle principale (alerts_status_line appelle
//      ota_diag_line : CRC du slot B, trop long pour un callback lwIP).
//
// REGLES : tout tourne sur core0 dans la boucle principale (jamais un callback lwIP) ;
// send_line() n'empile que dans la fifo TX (safe) ; led_alert est lu par led_update().
#include "config.h"
#include "alerts.h"
#include "sensors.h"   // lire_imu, imu_temp_c
#include "motors.h"    // lire_batterie_v, moteurs_stop
#include "led.h"       // led_alert
#include "net.h"       // send_line
#include "wifi.h"      // wifi_mode_sta, wifi_ssid_courant, wifi_ip_str
#include "ota.h"       // ota_mode, ota_erasing_now, ota_diag_line
#include "cfgstore.h"  // cfg.bat_warn_v / cfg.bat_crit_v / cfg.tilt_threshold_g (seuils effectifs persistÃ©s, p-conf)
#include "power.h"     // q-lowpower : vbus= et pm= dans la ligne status

volatile int req_status = 0;

// ---- etat ----
static int      bat_warn = 0;        // 1 = v < BAT_WARN_V (dernierbat)
static int      bat_crit = 0;        // 1 = v < BAT_CRIT_V -> lockout
static int      tilt_active = 0;     // 1 = rover incline (lockout)
static int      lockout = 0;         // 1 = move/mot bloques
static float    bat_cache = -1.0f;   // derniere tension valide (-1 = jamais lue / bus KO)
static float    temp_cache = -999.0f;// derniere temp IMU (-999 = KO)
static uint32_t last_imu = 0;
static uint32_t last_bat = 0;
static uint32_t tilt_since = 0;      // debut de la condition "incline"
static uint32_t calm_since = 0;      // debut de la condition "a plat" (release tilt)

void alerts_init(void) {
    bat_warn = bat_crit = tilt_active = lockout = 0;
    bat_cache = -1.0f; temp_cache = -999.0f;
    tilt_since = calm_since = 0;
    led_alert = 0;
    uint32_t now = time_us_32();
    last_imu = now - IMU_POLL_MS * 1000;   // 1er poll IMU immediat
    last_bat = now - BAT_POLL_MS * 1000;   // 1er poll batterie immediat
}

int   alerts_lockout(void)     { return lockout; }
int   alerts_tilt_active(void) { return tilt_active; }
float alerts_bat_v(void)       { return bat_cache; }
float alerts_temp_c(void)      { return temp_cache; }

// ----------------------------- poll principal ---------------------------------
static void poll_imu(uint32_t now) {
    int16_t v[7];
    if (lire_imu(v) != 0) { temp_cache = -999.0f; return; }   // bus KO : pas de faux tilt
    temp_cache = imu_temp_c(v[3]);
    // AFS_SEL=2 (+-8 g) -> 4096 LSB/g. Au repos az ~ 4096 (gravite sur Z),
    // on surveille ax/ay : |ax| ou |ay| > seuil g = inclinaison (~30 deg a 0,5 g).
    // Seuil EFFECTIF = cfg.tilt_threshold_g (persistÃ©, commande "set tilt_threshold_g").
    int tilt_lsb = (int)(cfg.tilt_threshold_g * IMU_LSB_PER_G);
    int ax = v[0] < 0 ? -v[0] : v[0];
    int ay = v[1] < 0 ? -v[1] : v[1];
    int tilted = (ax > tilt_lsb || ay > tilt_lsb);
    if (tilted) {
        calm_since = 0;
        if (tilt_since == 0) tilt_since = now;
        else if (!tilt_active && (int32_t)(now - tilt_since) >= TILT_HOLD_MS * 1000) {
            tilt_active = 1;
            send_line("warn tilt\n");
            printf("ALERTE tilt ax=%d ay=%d (>%d LSB depuis %lu ms) -> STOP + lockout\n",
                   v[0], v[1], tilt_lsb, (unsigned long)TILT_HOLD_MS);
        }
    } else {
        tilt_since = 0;
        if (tilt_active) {
            if (calm_since == 0) calm_since = now;
            else if ((int32_t)(now - calm_since) >= TILT_HOLD_MS * 1000) {
                tilt_active = 0;
                printf("Tilt relache (ax=%d ay=%d) -> lockout tilt leve\n", v[0], v[1]);
            }
        } else calm_since = 0;
    }
}

static void poll_bat(uint32_t now) {
    (void)now;
    float v = lire_batterie_v();
    if (v < 0) return;   // bus I2C0 KO : on garde la derniere valeur connue
    bat_cache = v;
    if (v < cfg.bat_crit_v) {
        bat_warn = 1;
        if (!bat_crit) {
            bat_crit = 1;
            char b[48];
            snprintf(b, sizeof b, "warn bat_crit %.1f\n", v);
            send_line(b);
            printf("ALERTE bat_crit %.1f V (< %.1f) -> STOP moteurs + lockout\n",
                   v, (double)cfg.bat_crit_v);
        }
    } else if (v < cfg.bat_warn_v) {
        if (!bat_warn && !bat_crit) {
            char b[48];
            snprintf(b, sizeof b, "warn bat_low %.1f\n", v);
            send_line(b);
            printf("WARN bat_low %.1f V (< %.1f)\n", v, (double)cfg.bat_warn_v);
        }
        bat_warn = 1;
    }
    // hysteresis de relachement
    if (bat_crit && v >= BAT_CRIT_CLR_V) {
        bat_crit = 0;
        printf("bat_crit relache a %.1f V (>= %.1f)\n", v, BAT_CRIT_CLR_V);
    }
    if (bat_warn && v >= BAT_WARN_CLR_V) {
        bat_warn = 0;
        printf("bat_low relache a %.1f V (>= %.1f)\n", v, BAT_WARN_CLR_V);
    }
}

void alerts_poll(void) {
    uint32_t now = time_us_32();
    if ((int32_t)(now - last_imu) >= (int32_t)(IMU_POLL_MS * 1000)) {
        last_imu = now;
        poll_imu(now);
    }
    if ((int32_t)(now - last_bat) >= (int32_t)(BAT_POLL_MS * 1000)) {
        last_bat = now;
        poll_bat(now);
    }
    lockout = (bat_crit || tilt_active);
    if (lockout) moteurs_stop();   // re-affirme le stop tant que la condition tient
    // LED : 2 = erreur (rapide : tilt / bat_crit), 1 = warn (lent : bat_low), 0 = normal
    led_alert = (bat_crit || tilt_active) ? 2 : (bat_warn ? 1 : 0);
}

// ----------------------------- commande "status" ------------------------------
void alerts_status_line(char *buf, size_t n) {
    char ip[24];
    wifi_ip_str(ip, sizeof ip);
    char bats[16], tcs[16];
    float bat = alerts_bat_v();
    float tc  = alerts_temp_c();
    if (bat < 0) strcpy(bats, "None"); else snprintf(bats, sizeof bats, "%.1f", bat);
    if (tc <= -100.0f) strcpy(tcs, "None"); else snprintf(tcs, sizeof tcs, "%.1f", tc);

    // etat OTA via ota_diag_line() (magic/len/match de la meta + slot B) :
    //   rx = reception binaire en cours, erase = effacement slot B en cours,
    //   pending_ok / pending_crc_ko = image en slot B prete pour "reboot", none = rien
    char d[160];
    ota_diag_line(d, sizeof d);
    int wd = 0, match = 0;
    unsigned long ota_code = 0, magic = 0, mlen = 0, crc = 0, slotb = 0;
    sscanf(d, "diag wd=%d ota_code=%lu magic=%lx len=%lu crc=%lx slotB_crc=%lx match=%d",
           &wd, &ota_code, &magic, &mlen, &crc, &slotb, &match);
    (void)wd; (void)ota_code; (void)crc; (void)slotb;
    const char *etat;
    if (ota_mode) etat = "rx";
    else if (ota_erasing_now()) etat = "erase";
    else if (magic == OTA_MAGIC && mlen > 0) etat = match ? "pending_ok" : "pending_crc_ko";
    else etat = "none";

    snprintf(buf, n,
             "status uptime_s=%lu wifi=%s ssid=%s ip=%s rssi=%d bat=%s temp_c=%s tilt=%d lockout=%d ota=%s vbus=%d pm=%s\n",
             (unsigned long)(time_us_32() / 1000000u),
             wifi_mode_sta ? "sta" : "ap",
             wifi_ssid_courant(), ip, wifi_rssi_dbm(), bats, tcs,
             tilt_active ? 1 : 0, lockout ? 1 : 0, etat,
             power_vbus(), power_pm_str());   // q-lowpower : alim (1=USB) + PM CYW43 courant
}
=======
// alerts.c â€” alertes & surveillance du rover :
//
//   1. Batterie (lire_batterie_v(), reg 0x08 du driver Yahboom 0x26, I2C0) :
//        v < cfg.bat_warn_v  -> "warn bat_low <V>" + LED clignotement LENT
//        v < cfg.bat_crit_v  -> "warn bat_crit <V>" + moteurs_stop() + lockout
//      (seuils effectifs persistÃ©s en flash, p-conf ; dÃ©fauts = CFG_BAT_*_DEF de config.h)
//                                   + LED clignotement RAPIDE (seuil critique,
//                                     CALIBRAGE.md 5 : en dessous le buck HW-316E
//                                     ne sort plus 5 V -> materiel muet)
//      Poll toutes les BAT_POLL_MS (5 s) dans la boucle principale.
//      Hysteresis : crit relache a >= BAT_CRIT_CLR_V (6,8 V), warn a >= BAT_WARN_CLR_V (7,0 V).
//
//   2. Inclinaison / renversement via IMU (lire_imu(), MPU-6050 I2C1 GP6/GP7 @0x68,
//      AFS +-8 g -> 4096 LSB/g) : si |ax| ou |ay| > cfg.tilt_threshold_g (~0,5 g = ~30 deg)
//      pendant > 1 s
//      -> moteurs_stop() + "warn tilt" + lockout + LED RAPIDE.
//      Le tilt se relache apres > 1 s avec |ax|,|ay| <= 0,5 g.
//      Poll toutes les IMU_POLL_MS (200 ms) dans la boucle principale.
//
//   3. lockout : tant que bat_crit ou tilt est actif, les commandes move/mot sont
//      refusees ("err lockout") et moteurs_stop() est re-affirme a chaque poll.
//
//   4. Commande "status" : req_status positionne dans le callback TCP, ligne
//      construite et envoyee dans la boucle principale (alerts_status_line appelle
//      ota_diag_line : CRC du slot B, trop long pour un callback lwIP).
//
// REGLES : tout tourne sur core0 dans la boucle principale (jamais un callback lwIP) ;
// send_line() n'empile que dans la fifo TX (safe) ; led_alert est lu par led_update().
#include "config.h"
#include "alerts.h"
#include "sensors.h"   // lire_imu, imu_temp_c
#include "motors.h"    // lire_batterie_v, moteurs_stop
#include "led.h"       // led_alert
#include "net.h"       // send_line
#include "wifi.h"      // wifi_mode_sta, wifi_ssid_courant, wifi_ip_str
#include "ota.h"       // ota_mode, ota_erasing_now, ota_diag_line
#include "cfgstore.h"  // cfg.bat_warn_v / cfg.bat_crit_v / cfg.tilt_threshold_g (seuils effectifs persistÃ©s, p-conf)
#include "power.h"     // q-lowpower : vbus= et pm= dans la ligne status

volatile int req_status = 0;

// ---- etat ----
static int      bat_warn = 0;        // 1 = v < BAT_WARN_V (dernierbat)
static int      bat_crit = 0;        // 1 = v < BAT_CRIT_V -> lockout
static int      tilt_active = 0;     // 1 = rover incline (lockout)
static int      lockout = 0;         // 1 = move/mot bloques
static float    bat_cache = -1.0f;   // derniere tension valide (-1 = jamais lue / bus KO)
static float    temp_cache = -999.0f;// derniere temp IMU (-999 = KO)
static uint32_t last_imu = 0;
static uint32_t last_bat = 0;
static uint32_t tilt_since = 0;      // debut de la condition "incline"
static uint32_t calm_since = 0;      // debut de la condition "a plat" (release tilt)

void alerts_init(void) {
    bat_warn = bat_crit = tilt_active = lockout = 0;
    bat_cache = -1.0f; temp_cache = -999.0f;
    tilt_since = calm_since = 0;
    led_alert = 0;
    uint32_t now = time_us_32();
    last_imu = now - IMU_POLL_MS * 1000;   // 1er poll IMU immediat
    last_bat = now - BAT_POLL_MS * 1000;   // 1er poll batterie immediat
}

int   alerts_lockout(void)     { return lockout; }
int   alerts_tilt_active(void) { return tilt_active; }
float alerts_bat_v(void)       { return bat_cache; }
float alerts_temp_c(void)      { return temp_cache; }

// ----------------------------- poll principal ---------------------------------
static void poll_imu(uint32_t now) {
    int16_t v[7];
    if (lire_imu(v) != 0) { temp_cache = -999.0f; return; }   // bus KO : pas de faux tilt
    temp_cache = imu_temp_c(v[3]);
    // AFS_SEL=2 (+-8 g) -> 4096 LSB/g. Au repos az ~ 4096 (gravite sur Z),
    // on surveille ax/ay : |ax| ou |ay| > seuil g = inclinaison (~30 deg a 0,5 g).
    // Seuil EFFECTIF = cfg.tilt_threshold_g (persistÃ©, commande "set tilt_threshold_g").
    int tilt_lsb = (int)(cfg.tilt_threshold_g * IMU_LSB_PER_G);
    int ax = v[0] < 0 ? -v[0] : v[0];
    int ay = v[1] < 0 ? -v[1] : v[1];
    int tilted = (ax > tilt_lsb || ay > tilt_lsb);
    if (tilted) {
        calm_since = 0;
        if (tilt_since == 0) tilt_since = now;
        else if (!tilt_active && (int32_t)(now - tilt_since) >= TILT_HOLD_MS * 1000) {
            tilt_active = 1;
            send_line("warn tilt\n");
            printf("ALERTE tilt ax=%d ay=%d (>%d LSB depuis %lu ms) -> STOP + lockout\n",
                   v[0], v[1], tilt_lsb, (unsigned long)TILT_HOLD_MS);
        }
    } else {
        tilt_since = 0;
        if (tilt_active) {
            if (calm_since == 0) calm_since = now;
            else if ((int32_t)(now - calm_since) >= TILT_HOLD_MS * 1000) {
                tilt_active = 0;
                printf("Tilt relache (ax=%d ay=%d) -> lockout tilt leve\n", v[0], v[1]);
            }
        } else calm_since = 0;
    }
}

static void poll_bat(uint32_t now) {
    (void)now;
    float v = lire_batterie_v();
    if (v < 0) return;   // bus I2C0 KO : on garde la derniere valeur connue
    bat_cache = v;
    if (v < cfg.bat_crit_v) {
        bat_warn = 1;
        if (!bat_crit) {
            bat_crit = 1;
            char b[48];
            snprintf(b, sizeof b, "warn bat_crit %.1f\n", v);
            send_line(b);
            printf("ALERTE bat_crit %.1f V (< %.1f) -> STOP moteurs + lockout\n",
                   v, (double)cfg.bat_crit_v);
        }
    } else if (v < cfg.bat_warn_v) {
        if (!bat_warn && !bat_crit) {
            char b[48];
            snprintf(b, sizeof b, "warn bat_low %.1f\n", v);
            send_line(b);
            printf("WARN bat_low %.1f V (< %.1f)\n", v, (double)cfg.bat_warn_v);
        }
        bat_warn = 1;
    }
    // hysteresis de relachement
    if (bat_crit && v >= BAT_CRIT_CLR_V) {
        bat_crit = 0;
        printf("bat_crit relache a %.1f V (>= %.1f)\n", v, BAT_CRIT_CLR_V);
    }
    if (bat_warn && v >= BAT_WARN_CLR_V) {
        bat_warn = 0;
        printf("bat_low relache a %.1f V (>= %.1f)\n", v, BAT_WARN_CLR_V);
    }
}

void alerts_poll(void) {
    uint32_t now = time_us_32();
    if ((int32_t)(now - last_imu) >= (int32_t)(IMU_POLL_MS * 1000)) {
        last_imu = now;
        poll_imu(now);
    }
    if ((int32_t)(now - last_bat) >= (int32_t)(BAT_POLL_MS * 1000)) {
        last_bat = now;
        poll_bat(now);
    }
    lockout = (bat_crit || tilt_active);
    if (lockout) moteurs_stop();   // re-affirme le stop tant que la condition tient
    // LED : 2 = erreur (rapide : tilt / bat_crit), 1 = warn (lent : bat_low), 0 = normal
    led_alert = (bat_crit || tilt_active) ? 2 : (bat_warn ? 1 : 0);
}

// ----------------------------- commande "status" ------------------------------
void alerts_status_line(char *buf, size_t n) {
    char ip[24];
    wifi_ip_str(ip, sizeof ip);
    char bats[16], tcs[16];
    float bat = alerts_bat_v();
    float tc  = alerts_temp_c();
    if (bat < 0) strcpy(bats, "None"); else snprintf(bats, sizeof bats, "%.1f", bat);
    if (tc <= -100.0f) strcpy(tcs, "None"); else snprintf(tcs, sizeof tcs, "%.1f", tc);

    // etat OTA via ota_diag_line() (magic/len/match de la meta + slot B) :
    //   rx = reception binaire en cours, erase = effacement slot B en cours,
    //   pending_ok / pending_crc_ko = image en slot B prete pour "reboot", none = rien
    char d[160];
    ota_diag_line(d, sizeof d);
    int wd = 0, match = 0;
    unsigned long ota_code = 0, magic = 0, mlen = 0, crc = 0, slotb = 0;
    sscanf(d, "diag wd=%d ota_code=%lu magic=%lx len=%lu crc=%lx slotB_crc=%lx match=%d",
           &wd, &ota_code, &magic, &mlen, &crc, &slotb, &match);
    (void)wd; (void)ota_code; (void)crc; (void)slotb;
    const char *etat;
    if (ota_mode) etat = "rx";
    else if (ota_erasing_now()) etat = "erase";
    else if (magic == OTA_MAGIC && mlen > 0) etat = match ? "pending_ok" : "pending_crc_ko";
    else etat = "none";

    snprintf(buf, n,
             "status uptime_s=%lu wifi=%s ssid=%s ip=%s rssi=%d bat=%s temp_c=%s tilt=%d lockout=%d ota=%s vbus=%d pm=%s\n",
             (unsigned long)(time_us_32() / 1000000u),
             wifi_mode_sta ? "sta" : "ap",
             wifi_ssid_courant(), ip, wifi_rssi_dbm(), bats, tcs,
             tilt_active ? 1 : 0, lockout ? 1 : 0, etat,
             power_vbus(), power_pm_str());   // q-lowpower : alim (1=USB) + PM CYW43 courant
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
