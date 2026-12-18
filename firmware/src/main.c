// ============================================================================
//  ROVER ASTRA — firmware_ble_native : réécriture 100% BLE, minimale.
//
//  Chaîne visée (CONNEXION_BLE.md) :
//    PC (client_pc.py :14243) -> rover_ble_relay.py -> Tailscale ->
//    téléphone (BleRelay.kt, GATT NUS) -> BLE -> Pico W (ce firmware)
//
//  Architecture (dépouillée des héritages WiFi qui causaient les wd=1) :
//    - pico_cyw43_arch_none (threadsafe_background) : le SDK pilote BTstack
//      dans son propre contexte ; le main n'appelle JAMAIS cyw43_arch_poll().
//    - core0 : boucle courte non bloquante — consomme les lignes RX BLE,
//      traite les commandes, dead-man, console USB, watchdog, LED 1 Hz.
//    - core1 : boucle moteurs 100 Hz (rampe + I2C Yahboom + dead-man
//      heartbeat core0) ; ne nourrit le watchdog que si core0 vit.
//    - AUCUN lwIP/TCP/mDNS/HTTP/OTA/blackbox/macro/cfgstore.
//
//  Commandes : auth <token>, ping, status, stop, move <vx> <vy> <w>,
//              mot <c0..c3>, speed [pct], bat, dist, odo, scan, help, reboot.
//  Telemetrie autonome : ligne 'tl ...' toutes les TL_PERIODE_MS (core0, non
//              bloquante, prefixe 'tl ' route par le PC vers le flux SSE) ;
//              odometrie encodeurs lue dans core1 (odo.c, registres 0x20+i).
// ============================================================================
#include "config.h"
#include "motors.h"
#include "sonar.h"
#include "odo.h"
#include "ble_link.h"
#include "cmd.h"

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/cyw43_arch.h"
#include "hardware/watchdog.h"

// LED du module CYW43 : clignote 1 Hz quand la boucle vit, fixe éteinte sinon.
static void led_heartbeat(void) {
    static uint32_t last = 0;
    static int on = 0;
    uint32_t now = time_us_32();
    if ((int32_t)(now - last) >= 500000) {
        last = now;
        on = !on;
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
    }
}

// console USB locale : memes commandes que le BLE, sans auth (confiance physique)
// NB: getchar_timeout_us() rend PICO_ERROR_TIMEOUT quand il n'y a rien (PICO_ERROR_NO_DATA
// est une AUTRE erreur) : comparer a la mauvaise constante figeait la boucle ici
// (garbage 0xFF + "err unknown" sur toute commande, voir session du 10/12).
static void usb_console_poll(void) {
    static char acc[256];
    static size_t len = 0;
    int c;
    while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (c == '\r') continue;
        if (c == '\n') {
            acc[len] = 0;
            if (len) cmd_handle_line(acc, CMD_SRC_USB);
            len = 0;
        } else if (len < sizeof acc - 1) {
            acc[len++] = (char)c;
        } else {
            len = 0;
        }
    }
}

static void ble_events_poll(void) {
    ble_event_t ev;
    uint32_t a, b;
    while (ble_link_pop_event(&ev, &a, &b)) {
        switch (ev) {
            case BLE_EV_CONN:
                printf("BLE: connecte con=0x%04lx\n", (unsigned long)a);
                ble_send_line("hello\n");   // le client doit repondre "auth <token>"
                break;
            case BLE_EV_DISC:
                printf("BLE: deconnecte raison=0x%02lx\n", (unsigned long)a);
                cmd_reset_auth();
                moteurs_stop();             // securite : plus de client -> moteurs a 0
                break;
            case BLE_EV_MTU:
                printf("BLE: MTU negocie=%lu (%lu o/notif)\n",
                       (unsigned long)a, (unsigned long)(a >= 3 ? a - 3 : 0));
                break;
            case BLE_EV_CCCD_ON:
                printf("BLE: notifications ON\n");
                break;
            case BLE_EV_CCCD_OFF:
                printf("BLE: notifications OFF\n");
                break;
        }
    }
}

static void ble_rx_poll(void) {
    char line[BLE_TX_LINE_MAX];
    while (ble_link_pop_line(line, sizeof line))
        cmd_handle_line(line, CMD_SRC_BLE);
}

// Journal odometrie : core1 ne printf pas (stdio USB non sur entre les cores) ;
// il depose un code dans odo_take_log(), core0 l'imprime (une seule fois).
static void odo_log_poll(void) {
    int c = odo_take_log();
    if (c == 1) printf("odo: lecture encodeurs KO (I2C) -> dist figee\n");
    else if (c == 2) printf("odo: encodeurs lisent 0 apres mouvement (carte sans encodeurs ?) -> dist figee\n");
}

// Telemetrie autonome 'tl' : une ligne toutes les TL_PERIODE_MS, EN PARALLELE
// des commandes recues (jamais en reponse a une commande). Non bloquante :
// aucun I2C ici (bat = cache core1, dist = derniere mesure sonar, odo =
// compteurs en memoire) et on saute l'emission si la file TX a moins de 2
// places (on garde de la place pour les reponses de commandes).
// Format : "tl bat=<V> dist=<cm> odo=<m> c0=<t> c1=<t> c2=<t> c3=<t> v=<m/s>"
// Convention capteur KO : -1 (bat=-1.0, dist=-1), comme les commandes bat/dist.
static void tl_poll(void) {
    static uint32_t last = 0;
    uint32_t now = time_us_32();
    if ((int32_t)(now - last) < (int32_t)(TL_PERIODE_MS * 1000u)) return;
    last = now;
    if (!ble_link_connected() || !ble_link_notify_on()) return;  // pas de client
    if (ble_link_tx_free() < 2) return;   // file TX presque pleine : on saute

    int32_t c[4];
    odo_get(c);
    float bat = lire_batterie_cachee_v();
    float d   = sonar_derniere_dist();
    // dist calculee sur le MEME snapshot c[] (correctif review P2.2)
    double s = 0.0;
    for (int i = 0; i < 4; i++) s += (c[i] < 0) ? -(double)c[i] : (double)c[i];
    float dist_m = (float)(s / 4.0 * ODO_M_PAR_TICK);
    char line[160];
    snprintf(line, sizeof line,
             "tl bat=%.1f dist=%ld odo=%.3f c0=%ld c1=%ld c2=%ld c3=%ld v=%.2f\n",
             (double)bat, (d < 0) ? -1L : (long)(d + 0.5f), (double)dist_m,
             (long)c[0], (long)c[1], (long)c[2], (long)c[3],
             (double)odo_vitesse_m_s());
    ble_send_line(line);
}

int main(void) {
    stdio_init_all();
    {   // attend que le PC ouvre le port COM (max 3 s) : capte le debut du boot
        absolute_time_t t = make_timeout_time_ms(3000);
        while (!stdio_usb_connected() && !time_reached(t)) sleep_ms(50);
    }
    printf("reset cause: wd=%d\n", (int)watchdog_enable_caused_reboot());
    printf("=== BOOT rover_fw (BLE natif) ===\n");
    printf("FW build %s %s\n", __DATE__, __TIME__);

    watchdog_enable(8388, 1);
    watchdog_update();

    motors_hw_init();
    printf("I2C moteurs OK (Yahboom 0x26)\n");

    sonar_hw_init();
    printf("SRF05 TRIG=GP%d ECHO=GP%d servo=GP%d OK\n", PIN_TRIG, PIN_ECHO, PIN_SERVO);

    if (cyw43_arch_init_with_country(CYW43_COUNTRY_FRANCE) != 0) {
        printf("CYW43 init FAILED\n");
        while (1) { tight_loop_contents(); }   // le watchdog resettera
    }
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
    printf("CYW43 init OK (arch threadsafe_background, pas de WiFi)\n");

    ble_link_init();
    printf("BLE: NUS init, annonce \"%s\" MTU cible %u\n",
           BLE_ADV_NAME, (unsigned)BLE_ATT_MTU_MAX);

    core0_heartbeat = 1;
    dernier_move = time_us_32();
    multicore_launch_core1(core1_moteurs);
    printf("core1 lance (moteurs 100 Hz)\n");
#if ODO_ENABLE
    printf("odo: encodeurs ON (core1 toutes les %d ms, %d ticks/tour, diametre %.3f m)\n",
           ODO_PERIODE_MS, ODO_TICKS_PAR_TOUR, (double)ODO_DIAMETRE_ROUE_M);
#else
    printf("odo: encodeurs OFF (ODO_ENABLE=0)\n");
#endif
    printf("telemetrie 'tl' toutes les %d ms (core0)\n", TL_PERIODE_MS);

    uint32_t last_hb = 0;
    bool bat_warned = false;

    while (true) {
        watchdog_update();
        core0_heartbeat++;

        ble_events_poll();
        ble_rx_poll();            // commandes BLE -> moteurs/reponses
        usb_console_poll();       // console locale
        motors_deadman_check();
        sonar_poll();             // anti-collision : stop auto si obstacle < 10 cm
        scan_step();              // balayage ultrason en cours -> "pt ..." (non bloquant)
        odo_log_poll();           // log odo demande par core1 (une seule fois)
        tl_poll();                // telemetrie autonome 'tl' (non bloquante)
        led_heartbeat();

        {   // batterie : warn une seule fois sous 6.8 V (a la louche 2S)
            uint32_t now = time_us_32();
            if ((int32_t)(now - last_hb) >= 5000000) {
                last_hb = now;
                float v = lire_batterie_v();
                if (v > 0 && v < 6.8f && !bat_warned) {
                    bat_warned = true;
                    printf("WARN bat_low %.1f V (< 6.8)\n", v);
                }
                printf("hb up=%lus c1=%lu ble=%d\n",
                       (unsigned long)(now / 1000000),
                       (unsigned long)core1_loops,
                       ble_link_connected() ? 1 : 0);
            }
        }

        if (cmd_take_reboot()) {
            printf("reboot demande\n");
            sleep_ms(200);        // laisse partir la reponse BLE (timer btstack)
            watchdog_reboot(0, 0, 0);
        }
    }
}
