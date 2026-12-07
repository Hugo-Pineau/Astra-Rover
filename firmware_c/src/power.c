<<<<<<< HEAD
// power.c â€” basse consommation / power-save CYW43 / sleep logiciel (chantier q-lowpower).
//
// Pourquoi un SLEEP LOGICIEL et pas un dormant XOSC reel (xosc_dormant) :
//  - pico-sdk 2.1.1 n'a PLUS les helpers sleep_goto_dormant_until_* (pico_sleep a disparu
//    en 2.x) : le dormant nu = xosc_dormant() + gpio_set_dormant_irq_enabled(), avec
//    reconfiguration manuelle des horloges (clk_ref -> ROSC pour un reveil RTC),
//    desarmement du watchdog (watchdog_disable) et SURTOUT un power-cycle du CYW43
//    (WL_REG_ON) sinon son IRQ host-wake reveille la carte en permanence ;
//  - or CALIBRAGE.md 5c documente des FREEZES du CYW43 lies au power-save/power-cycle
//    sur ce rover, et RAPPORT_BUGS.md (B7/B9) montre qu'un cyw43_arch_deinit/re-init
//    rate peut laisser le driver dans un etat dangereux ;
//  - un dormant reel non teste sur materiel = risque de rover injoignable (le watchdog
//    8 s ne joue plus pendant le dormant).
//  => "sleep <s>" livre ici = boucle sleep_ms + PM max + CPU ralenti + core1 parque EN RAM,
//     watchdog et cyw43_arch_poll() nourris en permanence, reveil sur timer / commande /
//     client / BOOTSEL / front VBUS, restauration complete au reveil. OPT-IN (desactive
//     par defaut). Un vrai dormant reste possible plus tard en remettant un power-cycle
//     CYW43 + reboot au reveil, mais UNIQUEMENT apres tests materiel.
//
// Regles : tout tourne sur core0 dans la boucle principale (serveur_tcp) via power_poll()
// (1 Hz) et power_do_sleep() â€” JAMAIS dans un callback lwIP. power_touch() n'est appele
// que depuis cmd_handle_line / tcp_accept_cb (pose un volatile, pattern req_* etabli).
#include "config.h"
#include "power.h"
#include "wifi.h"      // cyw43_up
#include "net.h"       // net_any_client, net_move_busy, cli_pcb
#include "motors.h"    // get_cons, moteurs_stop, core1_pause/core1_parked
#include "odo.h"       // odo_abort
#include "cfgstore.h"  // cfg.powersave / cfg.powersave_auto
#include "led.h"       // led_state, led_alert, LED_OFF
#include "ble.h"       // ble_poll (ROVER_BLE)
#include "httpd_min.h" // httpd_min_pump
#include "bootsel.h"   // bootsel_button, bootsel_poll
#include "hardware/clocks.h"  // set_sys_clock_khz

// boards/pico_w.h definit CYW43_WL_GPIO_VBUS_PIN=2 (GPIO du CYW43 lisant VBUS) ;
// sur Pico W GP24 appartient au CYW43 (WL_DATA_OUT), PAS au pad VBUS (contrairement
// au Pico nu) -> on lit VBUS via cyw43_gpio_get(CYW43_WL_GPIO_VBUS_PIN).
#ifndef CYW43_WL_GPIO_VBUS_PIN
#define CYW43_WL_GPIO_VBUS_PIN 2
#endif

static int applied_mode = -1;                  // dernier mode applique au CYW43 (-1 = inconnu)
static int auto_active = 0;                    // 1 = PM auto (PERFORMANCE_PM batterie+idle) actif
static volatile uint32_t last_activity_us = 0; // derniere commande / connexion (tout canal)
static int vbus_cache = 0;                     // derniere lecture VBUS valide
static volatile int sleeping = 0;
static volatile uint32_t sleep_end_us = 0;

// ----------------------------- fonctions pures (tests host) -----------------------------

const char *ps_mode_str(int m) {
    switch (m) {
    case PS_MIN:  return "min";
    case PS_PERF: return "perf";
    default:      return "off";
    }
}

// 1 si le mode auto doit engager PERFORMANCE_PM maintenant (batterie + inactif + au repos).
// Toutes les entrees sont des instantanes : fonction pure, testable en host.
int ps_auto_engage(int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy) {
    if (!auto_en) return 0;                                   // auto desactive (defaut)
    if (vbus) return 0;                                       // sur USB : jamais
    if (clients) return 0;                                    // un client TCP/BLE est connecte
    if ((int32_t)(now_us - last_act_us) <= (int32_t)(POWERSAVE_IDLE_S * 1000000u)) return 0;  // activite < 30 s
    if (!cons_nulle) return 0;                                // consigne moteur non nulle
    if (busy) return 0;                                       // go/turn/OTA en cours
    return 1;
}

int ps_select_mode(int cfg_mode, int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy) {
    if (ps_auto_engage(auto_en, vbus, clients, now_us, last_act_us, cons_nulle, busy))
        return PS_PERF;
    return cfg_mode;
}

// ----------------------------- VBUS -----------------------------

// 1 = VBUS present (alimentation USB), 0 = batterie.
// Lecture via une GPIO du CYW43 (Pico W) ; si le driver est down, derniere valeur connue.
static int power_read_vbus_impl(void) {
    if (!cyw43_up) return vbus_cache;              // driver down : on garde la derniere valeur
    bool v = false;
    if (cyw43_gpio_get(&cyw43_state, CYW43_WL_GPIO_VBUS_PIN, &v) == 0)
        return v ? 1 : 0;
    return vbus_cache;                             // erreur de lecture : idem
}

int power_vbus(void) { return vbus_cache; }

// ----------------------------- PM CYW43 -----------------------------

static uint32_t ps_pm_value(int m) {
    switch (m) {
    case PS_MIN:  return CYW43_AGGRESSIVE_PM;    // PM1 : conso mini (risque freeze 5c)
    case PS_PERF: return CYW43_PERFORMANCE_PM;   // PM2 : PM "preferred" du chip (CYW43_DEFAULT_PM)
    default:      return CYW43_NONE_PM;          // off : pas de PM (defaut, securite CALIBRAGE 5c)
    }
}

// Applique le mode au CYW43 (ioctl SDIO, court) ; appele depuis la boucle principale.
void power_set_mode(int m) {
    if (m < PS_OFF || m > PS_PERF) m = PS_OFF;
    applied_mode = m;
    if (!cyw43_up) return;                        // driver down : on retiendra le mode pour plus tard
    cyw43_wifi_pm(&cyw43_state, ps_pm_value(m));
}

void power_invalidate(void) { applied_mode = -1; }

int power_pm_mode(void) { return applied_mode < 0 ? (int)cfg.powersave : applied_mode; }
int power_auto_active(void) { return auto_active; }

const char *power_pm_str(void) {
    static char b[16];
    int m = power_pm_mode();
    if (auto_active && m == PS_PERF) { snprintf(b, sizeof b, "perf(auto)"); return b; }
    snprintf(b, sizeof b, "%s", ps_mode_str(m));
    return b;
}

// ----------------------------- activite / auto -----------------------------

void power_touch(void) { last_activity_us = time_us_32(); }
uint32_t power_last_activity(void) { return last_activity_us; }

void power_init(void) {
    last_activity_us = time_us_32();
    vbus_cache = power_read_vbus_impl();
    applied_mode = -1;
    auto_active = 0;
    power_set_mode((int)cfg.powersave);          // defaut off = NONE_PM (identique a avant)
    printf("POWER: vbus=%d powersave=%s auto=%d (PM CYW43 opt-in, CALIBRAGE 5c)\n",
           vbus_cache, ps_mode_str((int)cfg.powersave), (int)cfg.powersave_auto);
}

// Poll 1 Hz depuis la boucle principale : relit VBUS + machine a etats auto.
void power_poll(void) {
    uint32_t now = time_us_32();
    vbus_cache = power_read_vbus_impl();
    int clients = net_any_client();
    int32_t c[4];
    get_cons(c);
    int cons_nulle = !(c[0] || c[1] || c[2] || c[3]);
    int busy = net_move_busy();                   // go/turn/OTA en cours
    int want = ps_select_mode((int)cfg.powersave, (int)cfg.powersave_auto,
                              vbus_cache, clients, now, last_activity_us,
                              cons_nulle, busy);
    int was_auto = auto_active;
    auto_active = (want == PS_PERF && (int)cfg.powersave != PS_PERF);
    if (want != applied_mode) {
        printf("POWER: PM %s -> %s%s (vbus=%d clients=%d idle=%lds)\n",
               ps_mode_str(applied_mode < 0 ? (int)cfg.powersave : applied_mode),
               ps_mode_str(want), auto_active ? " (auto)" : "",
               vbus_cache, clients, (long)((now - last_activity_us) / 1000000u));
    }
    (void)was_auto;
    power_set_mode(want);                         // re-assert a chaque poll (1 ioctl/s, negligeable) :
                                                  // repare aussi un hard recover WiFi (PM retombe a NONE)
}

// ----------------------------- sleep logiciel -----------------------------

int power_sleeping(void) { return sleeping; }
uint32_t power_sleep_remaining(void) {
    if (!sleeping) return 0;
    uint32_t now = time_us_32();
    return (int32_t)(sleep_end_us - now) > 0 ? (sleep_end_us - now) / 1000000u + 1 : 0;
}

// Sleep logiciel s secondes. BLOQUANT : appele UNIQUEMENT depuis la boucle principale
// core0 (serveur_tcp), jamais un callback lwIP. Pendant le sleep :
//   - moteurs stop + core1 parque EN RAM (core1_spin, __wfe) : aucun mouvement possible
//     meme si une commande "move" arrive (elle est parsee mais core1 ne l'applique pas) ;
//   - PM max (AGGRESSIVE_PM) sur le CYW43 ; CPU ralenti ; LED off ;
//   - watchdog 8 s nourri a chaque tour + cyw43_arch_poll() pompe (le reseau reste vivant,
//     les commandes recues reveillent le sleep) ;
// Reveil : timer (s ecoulees), commande recue, connexion client, BOOTSEL, front VBUS.
// Au reveil : horloge restauree, core1 reveille, moteurs remis a 0, PM cfg re-applique.
int power_do_sleep(uint32_t s) {
    uint32_t t0 = time_us_32();
    uint32_t end = t0 + s * 1000000u;
    int prev_led = led_state, prev_alert = led_alert;
    int prev_mode = power_pm_mode();

    moteurs_stop();
    odo_abort = 1;

    // park core1 EN RAM (handshake identique au park flash) : I2C0 gele, aucun mouvement
    core1_pause = 1;
    __compiler_memory_barrier();
    uint32_t tp = time_us_32();
    while (!core1_parked && (int32_t)(time_us_32() - tp) < 200000) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();
        sleep_us(200);
    }

    sleeping = 1;
    sleep_end_us = end;
    power_set_mode(PS_MIN);                       // PM max pendant le sleep
    set_sys_clock_khz(POWER_SLEEP_CPU_KHZ, true); // CPU ralenti (I2C gele : pas d'impact bus)
    led_state = LED_OFF;
    led_alert = 0;
    printf("SLEEP %lu s : PM max (AGGRESSIVE_PM), cpu=%d kHz, core1 parque, LED off\n",
           (unsigned long)s, POWER_SLEEP_CPU_KHZ);

    int reason = 0;
    uint32_t last_act = last_activity_us;
    int last_vbus = vbus_cache;
    bool last_cli = (cli_pcb != NULL);
    while ((int32_t)(end - time_us_32()) > 0) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();         // pompe lwIP + btstack : les RX reveillent
        console_usb_poll();                       // console USB -> cmd_handle_line -> power_touch
        bootsel_poll();
        if (last_activity_us != last_act)  { reason = WAKE_CMD;     break; }
        if ((cli_pcb != NULL) != last_cli) { reason = WAKE_CLIENT;  break; }
        if (bootsel_button())              { reason = WAKE_BOOTSEL; break; }
        int v = power_read_vbus_impl();
        if (v != last_vbus)                { vbus_cache = v; reason = WAKE_VBUS; break; }
        tx_flush();
#if ROVER_BLE
        ble_poll();
#endif
        httpd_min_pump();
        led_update();
        sleep_ms(20);
    }
    if (!reason) reason = WAKE_TIMER;

    // ---- restauration complete ----
    set_sys_clock_khz(POWER_CPU_KHZ, true);       // horloge normale
    moteurs_stop();                               // une commande "move" recue pendant le
                                                  // sleep ne doit PAS faire repartir le rover
    core1_pause = 0;                              // reveil de core1 (revient en flash, applique 0)
    __compiler_memory_barrier();
    __sev();
    power_set_mode(prev_mode >= 0 ? prev_mode : (int)cfg.powersave);
    led_state = prev_led;
    led_alert = prev_alert;
    sleeping = 0;
    printf("WAKE reason=%d apres %lu s (vbus=%d pm=%s)\n",
           reason, (unsigned long)((time_us_32() - t0) / 1000000u), vbus_cache, power_pm_str());
    return reason;
}
=======
// power.c â€” basse consommation / power-save CYW43 / sleep logiciel (chantier q-lowpower).
//
// Pourquoi un SLEEP LOGICIEL et pas un dormant XOSC reel (xosc_dormant) :
//  - pico-sdk 2.1.1 n'a PLUS les helpers sleep_goto_dormant_until_* (pico_sleep a disparu
//    en 2.x) : le dormant nu = xosc_dormant() + gpio_set_dormant_irq_enabled(), avec
//    reconfiguration manuelle des horloges (clk_ref -> ROSC pour un reveil RTC),
//    desarmement du watchdog (watchdog_disable) et SURTOUT un power-cycle du CYW43
//    (WL_REG_ON) sinon son IRQ host-wake reveille la carte en permanence ;
//  - or CALIBRAGE.md 5c documente des FREEZES du CYW43 lies au power-save/power-cycle
//    sur ce rover, et RAPPORT_BUGS.md (B7/B9) montre qu'un cyw43_arch_deinit/re-init
//    rate peut laisser le driver dans un etat dangereux ;
//  - un dormant reel non teste sur materiel = risque de rover injoignable (le watchdog
//    8 s ne joue plus pendant le dormant).
//  => "sleep <s>" livre ici = boucle sleep_ms + PM max + CPU ralenti + core1 parque EN RAM,
//     watchdog et cyw43_arch_poll() nourris en permanence, reveil sur timer / commande /
//     client / BOOTSEL / front VBUS, restauration complete au reveil. OPT-IN (desactive
//     par defaut). Un vrai dormant reste possible plus tard en remettant un power-cycle
//     CYW43 + reboot au reveil, mais UNIQUEMENT apres tests materiel.
//
// Regles : tout tourne sur core0 dans la boucle principale (serveur_tcp) via power_poll()
// (1 Hz) et power_do_sleep() â€” JAMAIS dans un callback lwIP. power_touch() n'est appele
// que depuis cmd_handle_line / tcp_accept_cb (pose un volatile, pattern req_* etabli).
#include "config.h"
#include "power.h"
#include "wifi.h"      // cyw43_up
#include "net.h"       // net_any_client, net_move_busy, cli_pcb
#include "motors.h"    // get_cons, moteurs_stop, core1_pause/core1_parked
#include "odo.h"       // odo_abort
#include "cfgstore.h"  // cfg.powersave / cfg.powersave_auto
#include "led.h"       // led_state, led_alert, LED_OFF
#include "ble.h"       // ble_poll (ROVER_BLE)
#include "httpd_min.h" // httpd_min_pump
#include "bootsel.h"   // bootsel_button, bootsel_poll
#include "hardware/clocks.h"  // set_sys_clock_khz

// boards/pico_w.h definit CYW43_WL_GPIO_VBUS_PIN=2 (GPIO du CYW43 lisant VBUS) ;
// sur Pico W GP24 appartient au CYW43 (WL_DATA_OUT), PAS au pad VBUS (contrairement
// au Pico nu) -> on lit VBUS via cyw43_gpio_get(CYW43_WL_GPIO_VBUS_PIN).
#ifndef CYW43_WL_GPIO_VBUS_PIN
#define CYW43_WL_GPIO_VBUS_PIN 2
#endif

static int applied_mode = -1;                  // dernier mode applique au CYW43 (-1 = inconnu)
static int auto_active = 0;                    // 1 = PM auto (PERFORMANCE_PM batterie+idle) actif
static volatile uint32_t last_activity_us = 0; // derniere commande / connexion (tout canal)
static int vbus_cache = 0;                     // derniere lecture VBUS valide
static volatile int sleeping = 0;
static volatile uint32_t sleep_end_us = 0;

// ----------------------------- fonctions pures (tests host) -----------------------------

const char *ps_mode_str(int m) {
    switch (m) {
    case PS_MIN:  return "min";
    case PS_PERF: return "perf";
    default:      return "off";
    }
}

// 1 si le mode auto doit engager PERFORMANCE_PM maintenant (batterie + inactif + au repos).
// Toutes les entrees sont des instantanes : fonction pure, testable en host.
int ps_auto_engage(int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy) {
    if (!auto_en) return 0;                                   // auto desactive (defaut)
    if (vbus) return 0;                                       // sur USB : jamais
    if (clients) return 0;                                    // un client TCP/BLE est connecte
    if ((int32_t)(now_us - last_act_us) <= (int32_t)(POWERSAVE_IDLE_S * 1000000u)) return 0;  // activite < 30 s
    if (!cons_nulle) return 0;                                // consigne moteur non nulle
    if (busy) return 0;                                       // go/turn/OTA en cours
    return 1;
}

int ps_select_mode(int cfg_mode, int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy) {
    if (ps_auto_engage(auto_en, vbus, clients, now_us, last_act_us, cons_nulle, busy))
        return PS_PERF;
    return cfg_mode;
}

// ----------------------------- VBUS -----------------------------

// 1 = VBUS present (alimentation USB), 0 = batterie.
// Lecture via une GPIO du CYW43 (Pico W) ; si le driver est down, derniere valeur connue.
static int power_read_vbus_impl(void) {
    if (!cyw43_up) return vbus_cache;              // driver down : on garde la derniere valeur
    bool v = false;
    if (cyw43_gpio_get(&cyw43_state, CYW43_WL_GPIO_VBUS_PIN, &v) == 0)
        return v ? 1 : 0;
    return vbus_cache;                             // erreur de lecture : idem
}

int power_vbus(void) { return vbus_cache; }

// ----------------------------- PM CYW43 -----------------------------

static uint32_t ps_pm_value(int m) {
    switch (m) {
    case PS_MIN:  return CYW43_AGGRESSIVE_PM;    // PM1 : conso mini (risque freeze 5c)
    case PS_PERF: return CYW43_PERFORMANCE_PM;   // PM2 : PM "preferred" du chip (CYW43_DEFAULT_PM)
    default:      return CYW43_NONE_PM;          // off : pas de PM (defaut, securite CALIBRAGE 5c)
    }
}

// Applique le mode au CYW43 (ioctl SDIO, court) ; appele depuis la boucle principale.
void power_set_mode(int m) {
    if (m < PS_OFF || m > PS_PERF) m = PS_OFF;
    applied_mode = m;
    if (!cyw43_up) return;                        // driver down : on retiendra le mode pour plus tard
    cyw43_wifi_pm(&cyw43_state, ps_pm_value(m));
}

void power_invalidate(void) { applied_mode = -1; }

int power_pm_mode(void) { return applied_mode < 0 ? (int)cfg.powersave : applied_mode; }
int power_auto_active(void) { return auto_active; }

const char *power_pm_str(void) {
    static char b[16];
    int m = power_pm_mode();
    if (auto_active && m == PS_PERF) { snprintf(b, sizeof b, "perf(auto)"); return b; }
    snprintf(b, sizeof b, "%s", ps_mode_str(m));
    return b;
}

// ----------------------------- activite / auto -----------------------------

void power_touch(void) { last_activity_us = time_us_32(); }
uint32_t power_last_activity(void) { return last_activity_us; }

void power_init(void) {
    last_activity_us = time_us_32();
    vbus_cache = power_read_vbus_impl();
    applied_mode = -1;
    auto_active = 0;
    power_set_mode((int)cfg.powersave);          // defaut off = NONE_PM (identique a avant)
    printf("POWER: vbus=%d powersave=%s auto=%d (PM CYW43 opt-in, CALIBRAGE 5c)\n",
           vbus_cache, ps_mode_str((int)cfg.powersave), (int)cfg.powersave_auto);
}

// Poll 1 Hz depuis la boucle principale : relit VBUS + machine a etats auto.
void power_poll(void) {
    uint32_t now = time_us_32();
    vbus_cache = power_read_vbus_impl();
    int clients = net_any_client();
    int32_t c[4];
    get_cons(c);
    int cons_nulle = !(c[0] || c[1] || c[2] || c[3]);
    int busy = net_move_busy();                   // go/turn/OTA en cours
    int want = ps_select_mode((int)cfg.powersave, (int)cfg.powersave_auto,
                              vbus_cache, clients, now, last_activity_us,
                              cons_nulle, busy);
    int was_auto = auto_active;
    auto_active = (want == PS_PERF && (int)cfg.powersave != PS_PERF);
    if (want != applied_mode) {
        printf("POWER: PM %s -> %s%s (vbus=%d clients=%d idle=%lds)\n",
               ps_mode_str(applied_mode < 0 ? (int)cfg.powersave : applied_mode),
               ps_mode_str(want), auto_active ? " (auto)" : "",
               vbus_cache, clients, (long)((now - last_activity_us) / 1000000u));
    }
    (void)was_auto;
    power_set_mode(want);                         // re-assert a chaque poll (1 ioctl/s, negligeable) :
                                                  // repare aussi un hard recover WiFi (PM retombe a NONE)
}

// ----------------------------- sleep logiciel -----------------------------

int power_sleeping(void) { return sleeping; }
uint32_t power_sleep_remaining(void) {
    if (!sleeping) return 0;
    uint32_t now = time_us_32();
    return (int32_t)(sleep_end_us - now) > 0 ? (sleep_end_us - now) / 1000000u + 1 : 0;
}

// Sleep logiciel s secondes. BLOQUANT : appele UNIQUEMENT depuis la boucle principale
// core0 (serveur_tcp), jamais un callback lwIP. Pendant le sleep :
//   - moteurs stop + core1 parque EN RAM (core1_spin, __wfe) : aucun mouvement possible
//     meme si une commande "move" arrive (elle est parsee mais core1 ne l'applique pas) ;
//   - PM max (AGGRESSIVE_PM) sur le CYW43 ; CPU ralenti ; LED off ;
//   - watchdog 8 s nourri a chaque tour + cyw43_arch_poll() pompe (le reseau reste vivant,
//     les commandes recues reveillent le sleep) ;
// Reveil : timer (s ecoulees), commande recue, connexion client, BOOTSEL, front VBUS.
// Au reveil : horloge restauree, core1 reveille, moteurs remis a 0, PM cfg re-applique.
int power_do_sleep(uint32_t s) {
    uint32_t t0 = time_us_32();
    uint32_t end = t0 + s * 1000000u;
    int prev_led = led_state, prev_alert = led_alert;
    int prev_mode = power_pm_mode();

    moteurs_stop();
    odo_abort = 1;

    // park core1 EN RAM (handshake identique au park flash) : I2C0 gele, aucun mouvement
    core1_pause = 1;
    __compiler_memory_barrier();
    uint32_t tp = time_us_32();
    while (!core1_parked && (int32_t)(time_us_32() - tp) < 200000) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();
        sleep_us(200);
    }

    sleeping = 1;
    sleep_end_us = end;
    power_set_mode(PS_MIN);                       // PM max pendant le sleep
    set_sys_clock_khz(POWER_SLEEP_CPU_KHZ, true); // CPU ralenti (I2C gele : pas d'impact bus)
    led_state = LED_OFF;
    led_alert = 0;
    printf("SLEEP %lu s : PM max (AGGRESSIVE_PM), cpu=%d kHz, core1 parque, LED off\n",
           (unsigned long)s, POWER_SLEEP_CPU_KHZ);

    int reason = 0;
    uint32_t last_act = last_activity_us;
    int last_vbus = vbus_cache;
    bool last_cli = (cli_pcb != NULL);
    while ((int32_t)(end - time_us_32()) > 0) {
        watchdog_update();
        if (cyw43_up) cyw43_arch_poll();         // pompe lwIP + btstack : les RX reveillent
        console_usb_poll();                       // console USB -> cmd_handle_line -> power_touch
        bootsel_poll();
        if (last_activity_us != last_act)  { reason = WAKE_CMD;     break; }
        if ((cli_pcb != NULL) != last_cli) { reason = WAKE_CLIENT;  break; }
        if (bootsel_button())              { reason = WAKE_BOOTSEL; break; }
        int v = power_read_vbus_impl();
        if (v != last_vbus)                { vbus_cache = v; reason = WAKE_VBUS; break; }
        tx_flush();
#if ROVER_BLE
        ble_poll();
#endif
        httpd_min_pump();
        led_update();
        sleep_ms(20);
    }
    if (!reason) reason = WAKE_TIMER;

    // ---- restauration complete ----
    set_sys_clock_khz(POWER_CPU_KHZ, true);       // horloge normale
    moteurs_stop();                               // une commande "move" recue pendant le
                                                  // sleep ne doit PAS faire repartir le rover
    core1_pause = 0;                              // reveil de core1 (revient en flash, applique 0)
    __compiler_memory_barrier();
    __sev();
    power_set_mode(prev_mode >= 0 ? prev_mode : (int)cfg.powersave);
    led_state = prev_led;
    led_alert = prev_alert;
    sleeping = 0;
    printf("WAKE reason=%d apres %lu s (vbus=%d pm=%s)\n",
           reason, (unsigned long)((time_us_32() - t0) / 1000000u), vbus_cache, power_pm_str());
    return reason;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
