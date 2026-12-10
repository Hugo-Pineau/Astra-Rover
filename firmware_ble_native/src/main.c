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
//              mot <c0..c3>, speed [pct], bat, help, reboot.
// ============================================================================
#include "config.h"
#include "motors.h"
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

    uint32_t last_hb = 0;
    bool bat_warned = false;

    while (true) {
        watchdog_update();
        core0_heartbeat++;

        ble_events_poll();
        ble_rx_poll();            // commandes BLE -> moteurs/reponses
        usb_console_poll();       // console locale
        motors_deadman_check();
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
