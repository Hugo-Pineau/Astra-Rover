<<<<<<< HEAD
// wifi.c â€” gestion WiFi du Pico W (CYW43, lwIP poll, NO_SYS=1, tout sur core0).
// FUSION : table SSID mutable persistÃ©e (p-conf) + ssid/ip courants (p-alertes)
// + AP force BOOTSEL (p-secu) + reset mDNS/HTTP dans hard recover (p-netplus).
#include "config.h"
#include "wifi.h"
#include "cfgstore.h"  // CFG_SSID_LEN / CFG_PASS_LEN

#include "net.h"     // serveur_tcp_init, cli_pcb
#include "mdns_svc.h"   // mdns_svc_restart apres hard recover
#include "httpd_min.h"  // httpd_min_reset avant deinit
#include "led.h"
#include "motors.h"  // moteurs_stop avant une bascule STA (securite mouvement)

// Table des SSIDs modifiable en RAM (persistee en flash par cfgstore) :
// buffers initialises avec les entrees de compilation, WIFI_SSIDS[]/WIFI_PASSS[]
// pointent dessus (adresses constantes).
static char wifi_ssid_buf[WIFI_NB_SSID][CFG_SSID_LEN + 1] =
    { ROVERNET_SSID, PHONE_SSID, "SFR_3AF8", "RoverPC" };
static char wifi_pass_buf[WIFI_NB_SSID][CFG_PASS_LEN + 1] =
    { ROVERNET_PASS, PHONE_PASS, WIFI_PASS, WIFI_PASS };
const char *WIFI_SSIDS[WIFI_NB_SSID] =
    { wifi_ssid_buf[0], wifi_ssid_buf[1], wifi_ssid_buf[2], wifi_ssid_buf[3] };
static const char *WIFI_PASSS[WIFI_NB_SSID] =
    { wifi_pass_buf[0], wifi_pass_buf[1], wifi_pass_buf[2], wifi_pass_buf[3] };
static int wifi_ssid_idx = 0;

// ---- gestion persistante de la table (commandes TCP "wifi ...") ----
void wifi_cfg_defaults(void) {
    static const char *ds[WIFI_NB_SSID] = { ROVERNET_SSID, PHONE_SSID, "SFR_3AF8", "RoverPC" };
    static const char *dp[WIFI_NB_SSID] = { ROVERNET_PASS, PHONE_PASS, WIFI_PASS, WIFI_PASS };
    for (int i = 0; i < WIFI_NB_SSID; i++) wifi_cfg_set(i, ds[i], dp[i]);
}

void wifi_cfg_set(int i, const char *ssid, const char *pass) {
    if (i < 0 || i >= WIFI_NB_SSID) return;
    strncpy(wifi_ssid_buf[i], ssid ? ssid : "", CFG_SSID_LEN);
    wifi_ssid_buf[i][CFG_SSID_LEN] = 0;
    strncpy(wifi_pass_buf[i], pass ? pass : "", CFG_PASS_LEN);
    wifi_pass_buf[i][CFG_PASS_LEN] = 0;
    WIFI_SSIDS[i] = wifi_ssid_buf[i];
    WIFI_PASSS[i] = wifi_pass_buf[i];
}

void wifi_cfg_clear(int i) {
    if (i < 0 || i >= WIFI_NB_SSID) return;
    wifi_ssid_buf[i][0] = 0;
    wifi_pass_buf[i][0] = 0;
    WIFI_SSIDS[i] = wifi_ssid_buf[i];
    WIFI_PASSS[i] = wifi_pass_buf[i];
}

static int wifi_cfg_find(const char *ssid) {
    if (!ssid) return -1;
    for (int i = 0; i < WIFI_NB_SSID; i++)
        if (wifi_ssid_buf[i][0] && !strcmp(wifi_ssid_buf[i], ssid)) return i;
    return -1;
}

int wifi_cfg_add(const char *ssid, const char *pass) {
    if (!ssid || !ssid[0] || strlen(ssid) > CFG_SSID_LEN) return -1;
    if (pass && strlen(pass) > CFG_PASS_LEN) return -1;
    int ex = wifi_cfg_find(ssid);
    if (ex >= 0) { wifi_cfg_set(ex, ssid, pass ? pass : ""); return ex; }  // ssid existant -> maj du pass
    for (int i = 0; i < WIFI_NB_SSID; i++)
        if (!wifi_ssid_buf[i][0]) { wifi_cfg_set(i, ssid, pass ? pass : ""); return i; }
    return -1;   // table pleine
}

int wifi_cfg_del(const char *ssid) {
    int i = wifi_cfg_find(ssid);
    if (i < 0) return -1;
    wifi_cfg_clear(i);
    return 0;
}

const char *wifi_cfg_ssid(int i) {
    return (i >= 0 && i < WIFI_NB_SSID) ? wifi_ssid_buf[i] : NULL;
}

const char *wifi_cfg_pass(int i) {
    return (i >= 0 && i < WIFI_NB_SSID) ? wifi_pass_buf[i] : NULL;
}

bool wifi_mode_sta = true;
bool cyw43_up = false;            // true seulement apres un cyw43_arch_init reussi
bool wifi_ap_force = false;   // BOOTSEL maintenu au boot -> AP force, jamais de retry STA
uint32_t wifi_down_since = 0;
static uint32_t wifi_last_check = 0;

// ---- scan WiFi : meilleur BSSID des SSID connus (scan actif + PM off) ----
typedef struct {
    int      idx;
    int16_t  rssi;
    uint16_t channel;
    uint8_t  bssid[6];
    char     ssid_vu[33];
    unsigned count;
} wifi_best_t;

static int wifi_scan_cb(void *env, const cyw43_ev_scan_result_t *res) {
    wifi_best_t *b = (wifi_best_t *)env;
    if (!res || !res->ssid_len) return 0;
    b->count++;
#if LOG_VERBOSE
    printf("scan: ssid=%.*s ch=%2u rssi=%4d auth=%u\n",
           (int)(res->ssid_len < 32 ? res->ssid_len : 32), (const char *)res->ssid,
           (unsigned)res->channel, (int)res->rssi, (unsigned)res->auth_mode);
#endif
    char ssid_lc[33];
    size_t sl = res->ssid_len < 32 ? res->ssid_len : 32;
    for (size_t k = 0; k < sl; k++) ssid_lc[k] = (char)tolower((unsigned char)res->ssid[k]);
    ssid_lc[sl] = 0;
    int match = -1;
    for (int i = 0; i < (int)WIFI_NB_SSID; i++) {
        if (!WIFI_SSIDS[i][0]) continue;   // entree vide (wifi del)
        size_t len = strlen(WIFI_SSIDS[i]);
        if (len == res->ssid_len && memcmp(WIFI_SSIDS[i], res->ssid, len) == 0) { match = i; break; }
    }
    // fallback box SFR : prefixe strict "sfr_3af8", on exclut les hotspots publics "fon"
    if (match < 0 && WIFI_SSIDS[2][0] && strncmp(ssid_lc, "sfr_3af8", 8) == 0 && !strstr(ssid_lc, "fon")) match = 2;   // 2 = SFR_3AF8
    if (match >= 0) {
        if (b->idx < 0 || res->rssi > b->rssi) {
            b->idx = match; b->rssi = res->rssi;
            b->channel = res->channel;
            memcpy(b->bssid, res->bssid, 6);
            b->ssid_vu[0] = 0;
            size_t c = sl < 31 ? sl : 31;
            memcpy(b->ssid_vu, res->ssid, c); b->ssid_vu[c] = 0;
        }
    }
    return 0;
}

// Lance un scan, attend sa fin (borne max_ms), pompe poll + watchdog
static bool wifi_scan_run(wifi_best_t *b, uint32_t max_ms) {
    memset(b, 0, sizeof *b);
    b->idx = -1;
    cyw43_wifi_scan_options_t opts = {0};
    int err = cyw43_wifi_scan(&cyw43_state, &opts, b, wifi_scan_cb);
    if (err) { printf("WiFi: scan refuse (%d)\n", err); return false; }
    uint32_t t0 = time_us_32();
    while (cyw43_wifi_scan_active(&cyw43_state)) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();   // PHASE1 [1.4] garde N1 : pas de poll si async_context detruit
        if ((time_us_32() - t0) / 1000 >= max_ms) {
            // timeout mais escan encore actif (pas d'API d'abort) : on draine
            // jusqu'a 3 s pour que le callback ne tourne pas apres le retour
            uint32_t t1 = time_us_32();
            while (cyw43_wifi_scan_active(&cyw43_state)) {
                watchdog_update();
                if (cyw43_up) cyw43_arch_poll();   // PHASE1 [1.4] garde N1
                if ((time_us_32() - t1) / 1000 >= 3000) break;
                sleep_ms(10);
            }
            return false;
        }
        sleep_ms(10);
    }
    for (int i = 0; i < 3; i++) { watchdog_update(); if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }   // PHASE1 [1.4]
    return b->idx >= 0;
}

// Tentative STA : PM off AVANT (le PM2 par defaut fait rater des probe-responses),
// un seul scan actif pour le meilleur BSSID, puis join verrouille sur ce BSSID.
int wifi_sta_try(void) {
    watchdog_update();
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);

    static wifi_best_t best;   // static : l'env du callback de scan doit survivre au retour
    bool vu = wifi_scan_run(&best, 1500);
    printf("WiFi: scan %u resultats, cible %s (rssi %d, canal %u)\n",
           best.count, best.idx >= 0 ? WIFI_SSIDS[best.idx] : "ABSENTE",
           (int)best.rssi, (unsigned)best.channel);

    int r;
    if (vu) {
        wifi_ssid_idx = best.idx;
        const char *ssid = best.ssid_vu[0] ? best.ssid_vu : WIFI_SSIDS[best.idx];
        printf("WiFi: join BSSID sur '%s' ...\n", ssid);
        r = cyw43_arch_wifi_connect_bssid_timeout_ms(
                ssid, best.bssid, WIFI_PASSS[best.idx],
                CYW43_AUTH_WPA2_MIXED_PSK, 2500);
    } else {
        // saute les entrees vides (wifi del)
        int tries = 0;
        while (tries < WIFI_NB_SSID && !WIFI_SSIDS[wifi_ssid_idx][0]) {
            wifi_ssid_idx = (wifi_ssid_idx + 1) % (int)WIFI_NB_SSID;
            tries++;
        }
        r = cyw43_arch_wifi_connect_timeout_ms(WIFI_SSIDS[wifi_ssid_idx],
                WIFI_PASSS[wifi_ssid_idx], CYW43_AUTH_WPA2_MIXED_PSK, 2000);
    }
    if (r == 0) {
        int st = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
        printf("WiFi: join OK %s, statut lien=%d\n", WIFI_SSIDS[wifi_ssid_idx], st);
        cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
        return 1;
    }
    printf("WiFi: echec join (%d)\n", r);
    // avance au prochain SSID NON VIDE
    int tries = 0;
    do {
        wifi_ssid_idx = (wifi_ssid_idx + 1) % (int)WIFI_NB_SSID;
        tries++;
    } while (tries < WIFI_NB_SSID && !WIFI_SSIDS[wifi_ssid_idx][0]);
    return 0;
}

void wifi_ap_start(void) {
    cyw43_arch_disable_sta_mode();
    cyw43_arch_enable_ap_mode(AP_SSID, AP_PASS, CYW43_AUTH_WPA2_AES_PSK);
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);   // PM off aussi en AP
    printf("Mode AP: %s mdp %s\n", AP_SSID, AP_PASS);
    // Pomper le poll, borne, pour monter le lien AP/DHCP AVANT le serveur TCP :
    // si le 1er poll se fige (PIO SPI), aucun SYN ne serait jamais traite.
    for (int i = 0; i < 200; i++) { watchdog_update(); if (cyw43_up) cyw43_arch_poll(); sleep_ms(5); }   // PHASE1 [1.4] garde N1
    printf("AP: itf_state=0x%02x apres poll\n", (unsigned)cyw43_state.itf_state);
    wifi_last_check = time_us_32();
}

void wifi_print_ip(void) {
    char ip[24];
    wifi_ip_str(ip, sizeof ip);
    printf("IP: %s\n", ip);
}

const char *wifi_ssid_courant(void) {
    return wifi_mode_sta ? WIFI_SSIDS[wifi_ssid_idx] : AP_SSID;
}

void wifi_ip_str(char *buf, size_t n) {
    if (!netif_default) { snprintf(buf, n, "0.0.0.0"); return; }
    const ip4_addr_t *ip = netif_ip4_addr(netif_default);
    snprintf(buf, n, "%s", ip ? ip4addr_ntoa(ip) : "0.0.0.0");
}

void wifi_keepalive(void) {
    uint32_t now = time_us_32();
    if (wifi_mode_sta) {
        if ((int32_t)(now - wifi_last_check) < 5000000) return;   // toutes les 5 s
        wifi_last_check = now;
        bool up = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP;
        if (up) { wifi_down_since = 0; return; }
        if (wifi_down_since == 0) wifi_down_since = now;
        else if ((int32_t)(now - wifi_down_since) > 60000000) {
            printf("WiFi down depuis 60 s -> REBOOT (CYW43 probablement mort)\n");
            for (int i = 0; i < 20; i++) { if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }   // PHASE1 [1.4] garde N1
            watchdog_reboot(0, 0, 0);
        }
        printf("WiFi perdu -> reconnexion auto...\n");
        if (cli_pcb) client_perdu();   // ferme proprement + reset etat (telemetry, OTA, moteurs)
        cyw43_arch_disable_sta_mode();
        for (int k = 0; k < 30; k++) { if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }   // PHASE1 [1.4] garde N1
        cyw43_arch_enable_sta_mode();
        watchdog_update();
        led_state = LED_WIFI_TRY;
        if (wifi_sta_try()) {
            wifi_down_since = 0; wifi_print_ip();
            led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
            return;
        }
        wifi_last_check = time_us_32() + 10000000;   // +10 s avant re-essai
    } else {
        // mode AP : reteste le STA toutes les 30 s, jamais pendant un client TCP
        // ni quand un poste est associe a l'AP (sinon il perd le reseau)
        // AP force (BOOTSEL au boot = mode config securise) : on ne retente JAMAIS le STA
        if (wifi_ap_force) return;
        if (cli_pcb) return;
        // avec macs=NULL, ap_get_stas renvoie maxassoc (>0 toujours) : il faut
        // un vrai buffer en entree (capacite) pour lire les STAs reellement associes
        uint8_t stas[6 * 8];
        int num_stas = 8;
        cyw43_wifi_ap_get_stas(&cyw43_state, &num_stas, stas);   // void : num_stas en sortie
        if (num_stas > 0) return;
        if ((int32_t)(now - wifi_last_check) < 30000000) return;
        wifi_last_check = now;
        printf("Mode AP: tentative STA...\n");
        moteurs_stop();                 // securite : pas de mouvement pendant la bascule
        cyw43_arch_disable_ap_mode();
        cyw43_arch_enable_sta_mode();
        watchdog_update();
        led_state = LED_WIFI_TRY;
        if (wifi_sta_try()) {
            wifi_mode_sta = true;
            wifi_down_since = 0;
            wifi_print_ip();
            led_state = LED_WIFI_OK;
        } else {
            cyw43_arch_disable_sta_mode();
            wifi_ap_start();
            wifi_last_check = time_us_32() + 30000000;
            led_state = LED_AP;
        }
    }
}

bool wifi_init(void) {
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_FRANCE) != 0) return false;
    cyw43_up = true;
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);   // PM off des le boot
    return true;
}

void wifi_touch_last_check(void) { wifi_last_check = time_us_32(); }

// RSSI du lien STA en dBm (ex. -52) ; 0 si mode AP ou non connecte.
int wifi_rssi_dbm(void) {
    if (!wifi_mode_sta || !cyw43_up) return 0;
    int32_t r = 0;
    if (cyw43_wifi_get_rssi(&cyw43_state, &r) != 0) return 0;
    return (int)r;
}

// Hard reset du CYW43 SANS reboot du RP2040 : deinit complet + pulse WL_REG_ON +
// re-init (re-telecharge le firmware 43439). A appeler depuis la boucle principale.
bool wifi_hard_recover(void) {
    static int fails = 0;
    bool was_sta = wifi_mode_sta;   // on restaure le mode d'avant (STA ou AP)
    printf("CYW43: hard reset (WL_REG_ON) + reinit...\n");
    watchdog_update();
    if (srv_pcb) {
        tcp_accept(srv_pcb, NULL);                             // detache le callback avant close
        if (tcp_close(srv_pcb) != ERR_OK) tcp_abort(srv_pcb);  // ferme le listen proprement
        srv_pcb = NULL;                                         // sinon port 4242 reste bindÃ©
    }
    httpd_min_reset();   // idem pour le listen HTTP 8080 (sinon port reste bindÃ©)
    client_perdu();
    // guard : ne deinit que si le driver est initialise (sinon HardFault au 2e appel)
    if (cyw43_arch_async_context()) cyw43_arch_deinit();
    cyw43_up = false;   // async_context detruit : plus aucun cyw43_arch_poll() nulle part
    watchdog_update();
    sleep_ms(50);
    gpio_init(CYW43_PIN_WL_REG_ON); gpio_set_dir(CYW43_PIN_WL_REG_ON, GPIO_OUT);
    gpio_put(CYW43_PIN_WL_REG_ON, 0); sleep_ms(100);   // pulse long anti latch-up
    watchdog_update();
    gpio_put(CYW43_PIN_WL_REG_ON, 1); sleep_ms(300);
    watchdog_update();
    cyw43_pio_fatal = false;               // clear AVANT le re-init (sinon boucle infinie)
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_FRANCE) != 0) {
        cyw43_up = false;                  // re-init KO : async_context absent -> ne pas poller
        printf("CYW43: re-init KO\n");
        if (++fails >= 3) {                 // 3 echecs -> reboot complet (dernier filet)
            printf("CYW43: 3 re-init KO -> REBOOT\n");
            watchdog_reboot(0, 0, 0);
        }
        return false;
    }
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
    cyw43_up = true;
    if (was_sta) {
        cyw43_arch_enable_sta_mode();
        wifi_mode_sta = true;
    } else {
        wifi_ap_start();          // l'AP fallback n'est pas perdu definitivement
        wifi_mode_sta = false;
    }
    serveur_tcp_init();
    mdns_svc_restart();   // re-annonce astra-rover.local (le pcb UDP 5353 persiste)
    // le listen HTTP 8080 est recree par httpd_min_pump() (boucle principale)
    printf("CYW43: re-init OK\n");
    fails = 0;
    return true;
}
=======
// wifi.c â€” gestion WiFi du Pico W (CYW43, lwIP poll, NO_SYS=1, tout sur core0).
// FUSION : table SSID mutable persistÃ©e (p-conf) + ssid/ip courants (p-alertes)
// + AP force BOOTSEL (p-secu) + reset mDNS/HTTP dans hard recover (p-netplus).
#include "config.h"
#include "wifi.h"
#include "cfgstore.h"  // CFG_SSID_LEN / CFG_PASS_LEN

#include "net.h"     // serveur_tcp_init, cli_pcb
#include "mdns_svc.h"   // mdns_svc_restart apres hard recover
#include "httpd_min.h"  // httpd_min_reset avant deinit
#include "led.h"
#include "motors.h"  // moteurs_stop avant une bascule STA (securite mouvement)

// Table des SSIDs modifiable en RAM (persistee en flash par cfgstore) :
// buffers initialises avec les entrees de compilation, WIFI_SSIDS[]/WIFI_PASSS[]
// pointent dessus (adresses constantes).
static char wifi_ssid_buf[WIFI_NB_SSID][CFG_SSID_LEN + 1] =
    { ROVERNET_SSID, PHONE_SSID, "SFR_3AF8", "RoverPC" };
static char wifi_pass_buf[WIFI_NB_SSID][CFG_PASS_LEN + 1] =
    { ROVERNET_PASS, PHONE_PASS, WIFI_PASS, WIFI_PASS };
const char *WIFI_SSIDS[WIFI_NB_SSID] =
    { wifi_ssid_buf[0], wifi_ssid_buf[1], wifi_ssid_buf[2], wifi_ssid_buf[3] };
static const char *WIFI_PASSS[WIFI_NB_SSID] =
    { wifi_pass_buf[0], wifi_pass_buf[1], wifi_pass_buf[2], wifi_pass_buf[3] };
static int wifi_ssid_idx = 0;

// ---- gestion persistante de la table (commandes TCP "wifi ...") ----
void wifi_cfg_defaults(void) {
    static const char *ds[WIFI_NB_SSID] = { ROVERNET_SSID, PHONE_SSID, "SFR_3AF8", "RoverPC" };
    static const char *dp[WIFI_NB_SSID] = { ROVERNET_PASS, PHONE_PASS, WIFI_PASS, WIFI_PASS };
    for (int i = 0; i < WIFI_NB_SSID; i++) wifi_cfg_set(i, ds[i], dp[i]);
}

void wifi_cfg_set(int i, const char *ssid, const char *pass) {
    if (i < 0 || i >= WIFI_NB_SSID) return;
    strncpy(wifi_ssid_buf[i], ssid ? ssid : "", CFG_SSID_LEN);
    wifi_ssid_buf[i][CFG_SSID_LEN] = 0;
    strncpy(wifi_pass_buf[i], pass ? pass : "", CFG_PASS_LEN);
    wifi_pass_buf[i][CFG_PASS_LEN] = 0;
    WIFI_SSIDS[i] = wifi_ssid_buf[i];
    WIFI_PASSS[i] = wifi_pass_buf[i];
}

void wifi_cfg_clear(int i) {
    if (i < 0 || i >= WIFI_NB_SSID) return;
    wifi_ssid_buf[i][0] = 0;
    wifi_pass_buf[i][0] = 0;
    WIFI_SSIDS[i] = wifi_ssid_buf[i];
    WIFI_PASSS[i] = wifi_pass_buf[i];
}

static int wifi_cfg_find(const char *ssid) {
    if (!ssid) return -1;
    for (int i = 0; i < WIFI_NB_SSID; i++)
        if (wifi_ssid_buf[i][0] && !strcmp(wifi_ssid_buf[i], ssid)) return i;
    return -1;
}

int wifi_cfg_add(const char *ssid, const char *pass) {
    if (!ssid || !ssid[0] || strlen(ssid) > CFG_SSID_LEN) return -1;
    if (pass && strlen(pass) > CFG_PASS_LEN) return -1;
    int ex = wifi_cfg_find(ssid);
    if (ex >= 0) { wifi_cfg_set(ex, ssid, pass ? pass : ""); return ex; }  // ssid existant -> maj du pass
    for (int i = 0; i < WIFI_NB_SSID; i++)
        if (!wifi_ssid_buf[i][0]) { wifi_cfg_set(i, ssid, pass ? pass : ""); return i; }
    return -1;   // table pleine
}

int wifi_cfg_del(const char *ssid) {
    int i = wifi_cfg_find(ssid);
    if (i < 0) return -1;
    wifi_cfg_clear(i);
    return 0;
}

const char *wifi_cfg_ssid(int i) {
    return (i >= 0 && i < WIFI_NB_SSID) ? wifi_ssid_buf[i] : NULL;
}

const char *wifi_cfg_pass(int i) {
    return (i >= 0 && i < WIFI_NB_SSID) ? wifi_pass_buf[i] : NULL;
}

bool wifi_mode_sta = true;
bool cyw43_up = false;            // true seulement apres un cyw43_arch_init reussi
bool wifi_ap_force = false;   // BOOTSEL maintenu au boot -> AP force, jamais de retry STA
uint32_t wifi_down_since = 0;
static uint32_t wifi_last_check = 0;

// ---- scan WiFi : meilleur BSSID des SSID connus (scan actif + PM off) ----
typedef struct {
    int      idx;
    int16_t  rssi;
    uint16_t channel;
    uint8_t  bssid[6];
    char     ssid_vu[33];
    unsigned count;
} wifi_best_t;

static int wifi_scan_cb(void *env, const cyw43_ev_scan_result_t *res) {
    wifi_best_t *b = (wifi_best_t *)env;
    if (!res || !res->ssid_len) return 0;
    b->count++;
#if LOG_VERBOSE
    printf("scan: ssid=%.*s ch=%2u rssi=%4d auth=%u\n",
           (int)(res->ssid_len < 32 ? res->ssid_len : 32), (const char *)res->ssid,
           (unsigned)res->channel, (int)res->rssi, (unsigned)res->auth_mode);
#endif
    char ssid_lc[33];
    size_t sl = res->ssid_len < 32 ? res->ssid_len : 32;
    for (size_t k = 0; k < sl; k++) ssid_lc[k] = (char)tolower((unsigned char)res->ssid[k]);
    ssid_lc[sl] = 0;
    int match = -1;
    for (int i = 0; i < (int)WIFI_NB_SSID; i++) {
        if (!WIFI_SSIDS[i][0]) continue;   // entree vide (wifi del)
        size_t len = strlen(WIFI_SSIDS[i]);
        if (len == res->ssid_len && memcmp(WIFI_SSIDS[i], res->ssid, len) == 0) { match = i; break; }
    }
    // fallback box SFR : prefixe strict "sfr_3af8", on exclut les hotspots publics "fon"
    if (match < 0 && WIFI_SSIDS[2][0] && strncmp(ssid_lc, "sfr_3af8", 8) == 0 && !strstr(ssid_lc, "fon")) match = 2;   // 2 = SFR_3AF8
    if (match >= 0) {
        if (b->idx < 0 || res->rssi > b->rssi) {
            b->idx = match; b->rssi = res->rssi;
            b->channel = res->channel;
            memcpy(b->bssid, res->bssid, 6);
            b->ssid_vu[0] = 0;
            size_t c = sl < 31 ? sl : 31;
            memcpy(b->ssid_vu, res->ssid, c); b->ssid_vu[c] = 0;
        }
    }
    return 0;
}

// Lance un scan, attend sa fin (borne max_ms), pompe poll + watchdog
static bool wifi_scan_run(wifi_best_t *b, uint32_t max_ms) {
    memset(b, 0, sizeof *b);
    b->idx = -1;
    cyw43_wifi_scan_options_t opts = {0};
    int err = cyw43_wifi_scan(&cyw43_state, &opts, b, wifi_scan_cb);
    if (err) { printf("WiFi: scan refuse (%d)\n", err); return false; }
    uint32_t t0 = time_us_32();
    while (cyw43_wifi_scan_active(&cyw43_state)) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();   // PHASE1 [1.4] garde N1 : pas de poll si async_context detruit
        if ((time_us_32() - t0) / 1000 >= max_ms) {
            // timeout mais escan encore actif (pas d'API d'abort) : on draine
            // jusqu'a 3 s pour que le callback ne tourne pas apres le retour
            uint32_t t1 = time_us_32();
            while (cyw43_wifi_scan_active(&cyw43_state)) {
                watchdog_update();
                if (cyw43_up) cyw43_arch_poll();   // PHASE1 [1.4] garde N1
                if ((time_us_32() - t1) / 1000 >= 3000) break;
                sleep_ms(10);
            }
            return false;
        }
        sleep_ms(10);
    }
    for (int i = 0; i < 3; i++) { watchdog_update(); if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }   // PHASE1 [1.4]
    return b->idx >= 0;
}

// Tentative STA : PM off AVANT (le PM2 par defaut fait rater des probe-responses),
// un seul scan actif pour le meilleur BSSID, puis join verrouille sur ce BSSID.
int wifi_sta_try(void) {
    watchdog_update();
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);

    static wifi_best_t best;   // static : l'env du callback de scan doit survivre au retour
    bool vu = wifi_scan_run(&best, 1500);
    printf("WiFi: scan %u resultats, cible %s (rssi %d, canal %u)\n",
           best.count, best.idx >= 0 ? WIFI_SSIDS[best.idx] : "ABSENTE",
           (int)best.rssi, (unsigned)best.channel);

    int r;
    if (vu) {
        wifi_ssid_idx = best.idx;
        const char *ssid = best.ssid_vu[0] ? best.ssid_vu : WIFI_SSIDS[best.idx];
        printf("WiFi: join BSSID sur '%s' ...\n", ssid);
        r = cyw43_arch_wifi_connect_bssid_timeout_ms(
                ssid, best.bssid, WIFI_PASSS[best.idx],
                CYW43_AUTH_WPA2_MIXED_PSK, 2500);
    } else {
        // saute les entrees vides (wifi del)
        int tries = 0;
        while (tries < WIFI_NB_SSID && !WIFI_SSIDS[wifi_ssid_idx][0]) {
            wifi_ssid_idx = (wifi_ssid_idx + 1) % (int)WIFI_NB_SSID;
            tries++;
        }
        r = cyw43_arch_wifi_connect_timeout_ms(WIFI_SSIDS[wifi_ssid_idx],
                WIFI_PASSS[wifi_ssid_idx], CYW43_AUTH_WPA2_MIXED_PSK, 2000);
    }
    if (r == 0) {
        int st = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
        printf("WiFi: join OK %s, statut lien=%d\n", WIFI_SSIDS[wifi_ssid_idx], st);
        cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
        return 1;
    }
    printf("WiFi: echec join (%d)\n", r);
    // avance au prochain SSID NON VIDE
    int tries = 0;
    do {
        wifi_ssid_idx = (wifi_ssid_idx + 1) % (int)WIFI_NB_SSID;
        tries++;
    } while (tries < WIFI_NB_SSID && !WIFI_SSIDS[wifi_ssid_idx][0]);
    return 0;
}

void wifi_ap_start(void) {
    cyw43_arch_disable_sta_mode();
    cyw43_arch_enable_ap_mode(AP_SSID, AP_PASS, CYW43_AUTH_WPA2_AES_PSK);
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);   // PM off aussi en AP
    printf("Mode AP: %s mdp %s\n", AP_SSID, AP_PASS);
    // Pomper le poll, borne, pour monter le lien AP/DHCP AVANT le serveur TCP :
    // si le 1er poll se fige (PIO SPI), aucun SYN ne serait jamais traite.
    for (int i = 0; i < 200; i++) { watchdog_update(); if (cyw43_up) cyw43_arch_poll(); sleep_ms(5); }   // PHASE1 [1.4] garde N1
    printf("AP: itf_state=0x%02x apres poll\n", (unsigned)cyw43_state.itf_state);
    wifi_last_check = time_us_32();
}

void wifi_print_ip(void) {
    char ip[24];
    wifi_ip_str(ip, sizeof ip);
    printf("IP: %s\n", ip);
}

const char *wifi_ssid_courant(void) {
    return wifi_mode_sta ? WIFI_SSIDS[wifi_ssid_idx] : AP_SSID;
}

void wifi_ip_str(char *buf, size_t n) {
    if (!netif_default) { snprintf(buf, n, "0.0.0.0"); return; }
    const ip4_addr_t *ip = netif_ip4_addr(netif_default);
    snprintf(buf, n, "%s", ip ? ip4addr_ntoa(ip) : "0.0.0.0");
}

void wifi_keepalive(void) {
    uint32_t now = time_us_32();
    if (wifi_mode_sta) {
        if ((int32_t)(now - wifi_last_check) < 5000000) return;   // toutes les 5 s
        wifi_last_check = now;
        bool up = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP;
        if (up) { wifi_down_since = 0; return; }
        if (wifi_down_since == 0) wifi_down_since = now;
        else if ((int32_t)(now - wifi_down_since) > 60000000) {
            printf("WiFi down depuis 60 s -> REBOOT (CYW43 probablement mort)\n");
            for (int i = 0; i < 20; i++) { if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }   // PHASE1 [1.4] garde N1
            watchdog_reboot(0, 0, 0);
        }
        printf("WiFi perdu -> reconnexion auto...\n");
        if (cli_pcb) client_perdu();   // ferme proprement + reset etat (telemetry, OTA, moteurs)
        cyw43_arch_disable_sta_mode();
        for (int k = 0; k < 30; k++) { if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }   // PHASE1 [1.4] garde N1
        cyw43_arch_enable_sta_mode();
        watchdog_update();
        led_state = LED_WIFI_TRY;
        if (wifi_sta_try()) {
            wifi_down_since = 0; wifi_print_ip();
            led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
            return;
        }
        wifi_last_check = time_us_32() + 10000000;   // +10 s avant re-essai
    } else {
        // mode AP : reteste le STA toutes les 30 s, jamais pendant un client TCP
        // ni quand un poste est associe a l'AP (sinon il perd le reseau)
        // AP force (BOOTSEL au boot = mode config securise) : on ne retente JAMAIS le STA
        if (wifi_ap_force) return;
        if (cli_pcb) return;
        // avec macs=NULL, ap_get_stas renvoie maxassoc (>0 toujours) : il faut
        // un vrai buffer en entree (capacite) pour lire les STAs reellement associes
        uint8_t stas[6 * 8];
        int num_stas = 8;
        cyw43_wifi_ap_get_stas(&cyw43_state, &num_stas, stas);   // void : num_stas en sortie
        if (num_stas > 0) return;
        if ((int32_t)(now - wifi_last_check) < 30000000) return;
        wifi_last_check = now;
        printf("Mode AP: tentative STA...\n");
        moteurs_stop();                 // securite : pas de mouvement pendant la bascule
        cyw43_arch_disable_ap_mode();
        cyw43_arch_enable_sta_mode();
        watchdog_update();
        led_state = LED_WIFI_TRY;
        if (wifi_sta_try()) {
            wifi_mode_sta = true;
            wifi_down_since = 0;
            wifi_print_ip();
            led_state = LED_WIFI_OK;
        } else {
            cyw43_arch_disable_sta_mode();
            wifi_ap_start();
            wifi_last_check = time_us_32() + 30000000;
            led_state = LED_AP;
        }
    }
}

bool wifi_init(void) {
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_FRANCE) != 0) return false;
    cyw43_up = true;
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);   // PM off des le boot
    return true;
}

void wifi_touch_last_check(void) { wifi_last_check = time_us_32(); }

// RSSI du lien STA en dBm (ex. -52) ; 0 si mode AP ou non connecte.
int wifi_rssi_dbm(void) {
    if (!wifi_mode_sta || !cyw43_up) return 0;
    int32_t r = 0;
    if (cyw43_wifi_get_rssi(&cyw43_state, &r) != 0) return 0;
    return (int)r;
}

// Hard reset du CYW43 SANS reboot du RP2040 : deinit complet + pulse WL_REG_ON +
// re-init (re-telecharge le firmware 43439). A appeler depuis la boucle principale.
bool wifi_hard_recover(void) {
    static int fails = 0;
    bool was_sta = wifi_mode_sta;   // on restaure le mode d'avant (STA ou AP)
    printf("CYW43: hard reset (WL_REG_ON) + reinit...\n");
    watchdog_update();
    if (srv_pcb) {
        tcp_accept(srv_pcb, NULL);                             // detache le callback avant close
        if (tcp_close(srv_pcb) != ERR_OK) tcp_abort(srv_pcb);  // ferme le listen proprement
        srv_pcb = NULL;                                         // sinon port 4242 reste bindÃ©
    }
    httpd_min_reset();   // idem pour le listen HTTP 8080 (sinon port reste bindÃ©)
    client_perdu();
    // guard : ne deinit que si le driver est initialise (sinon HardFault au 2e appel)
    if (cyw43_arch_async_context()) cyw43_arch_deinit();
    cyw43_up = false;   // async_context detruit : plus aucun cyw43_arch_poll() nulle part
    watchdog_update();
    sleep_ms(50);
    gpio_init(CYW43_PIN_WL_REG_ON); gpio_set_dir(CYW43_PIN_WL_REG_ON, GPIO_OUT);
    gpio_put(CYW43_PIN_WL_REG_ON, 0); sleep_ms(100);   // pulse long anti latch-up
    watchdog_update();
    gpio_put(CYW43_PIN_WL_REG_ON, 1); sleep_ms(300);
    watchdog_update();
    cyw43_pio_fatal = false;               // clear AVANT le re-init (sinon boucle infinie)
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_FRANCE) != 0) {
        cyw43_up = false;                  // re-init KO : async_context absent -> ne pas poller
        printf("CYW43: re-init KO\n");
        if (++fails >= 3) {                 // 3 echecs -> reboot complet (dernier filet)
            printf("CYW43: 3 re-init KO -> REBOOT\n");
            watchdog_reboot(0, 0, 0);
        }
        return false;
    }
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
    cyw43_up = true;
    if (was_sta) {
        cyw43_arch_enable_sta_mode();
        wifi_mode_sta = true;
    } else {
        wifi_ap_start();          // l'AP fallback n'est pas perdu definitivement
        wifi_mode_sta = false;
    }
    serveur_tcp_init();
    mdns_svc_restart();   // re-annonce astra-rover.local (le pcb UDP 5353 persiste)
    // le listen HTTP 8080 est recree par httpd_min_pump() (boucle principale)
    printf("CYW43: re-init OK\n");
    fails = 0;
    return true;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
