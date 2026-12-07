/*
 * diag.c - isole l'etape ou un Pico W (RP2040) s'arrete au demarrage. pico-sdk 2.x
 *
 * Principe
 *  - Le watchdog est arme AVANT tout. Si une etape se bloque, la carte reboote
 *    toute seule apres WD_MS et le boot suivant affiche le dernier stade atteint
 *    (watchdog scratch[0] : survit a un reset watchdog, scratch 0-3 sont libres).
 *  - On attend que le terminal soit connecte (DTR leve) avant le 1er printf :
 *    stdio_usb jette silencieusement tout ce qui est emis avant.
 *  - Heartbeat chaque seconde : on peut ouvrir le terminal a n'importe quel moment.
 *
 * NB : ne definis PAS PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS avec un watchdog arme
 *      (stdio_init_all() bloquerait sans nourrir le watchdog).
 */
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "pico/cyw43_arch.h"
#include "hardware/watchdog.h"

#define WD_MS        8000u          // max RP2040 = 8388 ms ; > duree normale du bring-up (~1-2 s)
#define STAGE_MAGIC  0xD1A60000u    // evite de relire un scratch[0] laisse par un autre firmware

enum {
    ST_BOOT = 1,    // main() demarre
    ST_USB,         // terminal connecte (ou timeout 20 s)
    ST_BEFORE_INIT, // juste avant cyw43_arch_init()
    ST_AFTER_INIT,  // cyw43_arch_init() est revenu
    ST_BEFORE_AP,   // juste avant enable_ap_mode() = 1er vrai acces a la puce (PIO/DMA/SPI)
    ST_AFTER_AP,    // enable_ap_mode() est revenu
    ST_LOOP         // boucle principale
};

static const char *const ST_NAME[] = {
    "?", "boot", "usb", "avant cyw43_arch_init", "apres cyw43_arch_init",
    "avant enable_ap_mode (bring-up de la puce)", "apres enable_ap_mode", "boucle"
};

static void stage(uint32_t s) {
    watchdog_hw->scratch[0] = STAGE_MAGIC | s;
    watchdog_update();
}

static unsigned long ms_since(uint32_t t0_us) {
    return (unsigned long)((time_us_32() - t0_us) / 1000u);
}

int main(void) {
    // 1) Lire la cause du boot AVANT de re-armer le watchdog
    uint32_t prev   = watchdog_hw->scratch[0];
    bool     was_wd = watchdog_enable_caused_reboot();
    watchdog_hw->scratch[0] = 0;

    watchdog_enable(WD_MS, true);
    stage(ST_BOOT);

    // 2) USB : attendre un terminal (en nourrissant le watchdog)
    stdio_init_all();
    absolute_time_t until = make_timeout_time_ms(20000);
    while (!stdio_usb_connected() && !time_reached(until)) {
        watchdog_update();
        sleep_ms(50);
    }
    sleep_ms(300);                  // certains terminaux perdent les premiers octets
    stage(ST_USB);

    printf("\n=== diag Pico W ===  usb_connected=%d\n", (int)stdio_usb_connected());
    if (was_wd && (prev & 0xFFFF0000u) == STAGE_MAGIC) {
        uint32_t s = prev & 0xFFFFu;
        printf("!!! REBOOT WATCHDOG - dernier stade atteint = %u (%s)\n",
               (unsigned)s, s < count_of(ST_NAME) ? ST_NAME[s] : "?");
    }

    // 3) cyw43_arch_init() : n'accede PAS au bus SPI, il prepare les structures du driver
    stage(ST_BEFORE_INIT);
    uint32_t t0 = time_us_32();
    int rc = cyw43_arch_init();
    stage(ST_AFTER_INIT);
    printf("cyw43_arch_init -> rc=%d en %lu ms\n", rc, ms_since(t0));

    // 4) Le vrai bring-up (power-on, PIO SPI, DMA, firmware ~230 Ko) se fait ICI.
    //    enable_ap_mode() est void : en cas d'echec il ne dit RIEN -> on teste itf_state.
    bool ap_up = false;
    if (rc == 0) {
        stage(ST_BEFORE_AP);
        t0 = time_us_32();
        cyw43_arch_enable_ap_mode("PICO-DIAG", "diag12345", CYW43_AUTH_WPA2_AES_PSK);
        ap_up = (cyw43_state.itf_state & (1u << CYW43_ITF_AP)) != 0;
        stage(ST_AFTER_AP);
        printf("enable_ap_mode -> %s en %lu ms (itf_state=0x%02x)\n",
               ap_up ? "OK : SSID PICO-DIAG diffuse" : "ECHEC SILENCIEUX : puce non initialisee",
               ms_since(t0), (unsigned)cyw43_state.itf_state);
    }

    // 5) Boucle : LED = GPIO0 du CYW43 (PAS le GP25 du RP2040, qui est le CS du CYW43)
    bool led = false;
    for (;;) {
        stage(ST_LOOP);
#if PICO_CYW43_ARCH_POLL
        cyw43_arch_poll();          // variante lwip_poll uniquement
#endif
        if (ap_up) {
            led = !led;
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led);
        }
        printf("alive %lu ms  rc=%d  ap_up=%d\n",
               (unsigned long)to_ms_since_boot(get_absolute_time()), rc, (int)ap_up);
        sleep_ms(1000);
    }
}
