<<<<<<< HEAD
// power.h â€” basse consommation / power-save CYW43 / sleep (chantier q-lowpower).
//
//  - Detection alimentation : VBUS present (USB) vs batterie. Sur Pico W, GP24 est
//    pris par le CYW43 (WL_DATA_OUT) : le pad VBUS se lit sur une GPIO DU CYW43,
//    CYW43_WL_GPIO_VBUS_PIN (=2, voir boards/pico_w.h) via cyw43_gpio_get().
//    -> power_vbus() : 1 = VBUS present (USB), 0 = batterie.
//
//  - Power-save CYW43 OPT-IN (CALIBRAGE.md 5c : les PM du CYW43 ont cause des freezes
//    connus sur ce rover ; le defaut reste "off" = CYW43_NONE_PM, comportement actuel) :
//      powersave off -> CYW43_NONE_PM       (pas de PM, securite max)
//      powersave min -> CYW43_AGGRESSIVE_PM (PM1, conso mini, debit reduit)
//      powersave perf-> CYW43_PERFORMANCE_PM(PM2, PM "preferred" du chip, sauve quand idle)
//    SDK 2.1.1 : il n'existe PAS de CYW43_NO_PM/CYW43_MIN_PM (noms d'anciens SDK) ;
//    les constantes reelles sont CYW43_NONE_PM / CYW43_AGGRESSIVE_PM / CYW43_PERFORMANCE_PM
//    (lib/cyw43-driver/src/cyw43.h:643-653).
//
//  - Mode auto (cfg "powersave_auto" 0|1, defaut 0) : si vbus=0 (batterie) ET aucun
//    client TCP/BLE connecte ET aucune activite (commande) depuis > POWERSAVE_IDLE_S
//    ET consignes moteurs nulles ET pas de go/turn/OTA en cours -> PM PERFORMANCE ;
//    des qu'une commande arrive ou qu'un client se connecte -> retour au mode cfg.
//    Logique dans power_poll(), appelee toutes les 1 s depuis la boucle principale
//    (serveur_tcp) â€” JAMAIS dans un callback lwIP.
//
//  - "sleep <s>" (1..3600, opt-in, desactive par defaut) : SLEEP LOGICIEL (pas de dormant
//    XOSC) â€” voir power.c pour le pourquoi (SDK 2.1.1 n'a plus sleep_goto_dormant_until_* ;
//    le dormant reel exige un power-cycle du CYW43, source de freezes connus 5c, et un
//    desarmement du watchdog). Ici : moteurs stop + core1 parque EN RAM, PM max,
//    CPU ralenti a POWER_SLEEP_CPU_KHZ, LED off ; la boucle continue de pomper
//    cyw43_arch_poll() + watchdog nourri ; reveil sur timer, commande, client,
//    BOOTSEL ou front VBUS. Au reveil : restauration complete (horloge, PM cfg, core1).
#pragma once
#include <stdint.h>
#include <stdbool.h>

// modes power-save (persistÃ©s dans cfg.powersave)
enum { PS_OFF = 0, PS_MIN = 1, PS_PERF = 2 };   // off=NONE_PM, min=AGGRESSIVE_PM, perf=PERFORMANCE_PM

// raisons de reveil de "sleep <s>"
enum { WAKE_TIMER = 1, WAKE_CMD = 2, WAKE_CLIENT = 3, WAKE_BOOTSEL = 4, WAKE_VBUS = 5 };

// ---- etat ----
void power_init(void);            // apres wifi_init() reussi : vbus + applique cfg.powersave
int  power_vbus(void);            // 1 = VBUS present (USB), 0 = batterie (cache si CYW43 down)
int  power_pm_mode(void);         // mode applique courant (PS_*)
int  power_auto_active(void);     // 1 = le mode auto (PERFORMANCE_PM sur batterie idle) est actif
const char *power_pm_str(void);   // "off" | "min" | "perf" | "perf(auto)" (pour status)
const char *ps_mode_str(int m);   // "off" | "min" | "perf" (pour reponses de commandes)

// applique un mode PM au CYW43 (no-op si cyw43 down) ; appele par power_poll et "powersave"
void power_set_mode(int m);
void power_invalidate(void);      // force la re-application au prochain power_poll (ex: apres hard recover)

// a appeler a chaque commande recue (cmd_handle_line) et a chaque connexion client :
// fait "vivre" le rover pour le mode auto (retour au mode cfg immediat)
void power_touch(void);
uint32_t power_last_activity(void);

// poll 1 Hz depuis la boucle principale : vbus + machine a etats auto
void power_poll(void);

// sleep logiciel s secondes (1..3600) â€” BLOQUANT, appele UNIQUEMENT depuis la boucle
// principale (jamais un callback lwIP) ; watchdog + cyw43_arch_poll nourris pendant.
// Retourne la raison du reveil (WAKE_*).
int  power_do_sleep(uint32_t s);
int  power_sleeping(void);        // 1 si un sleep est en cours
uint32_t power_sleep_remaining(void);  // secondes restantes (0 si pas de sleep)

// ---- machine a etats AUTO, fonctions pures (testees en host avec mocks) ----
// 1 si le mode auto doit passer en PERFORMANCE_PM maintenant, 0 sinon.
int ps_auto_engage(int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy);
// mode a appliquer : PS_PERF si auto engage, sinon cfg_mode.
int ps_select_mode(int cfg_mode, int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy);
=======
// power.h â€” basse consommation / power-save CYW43 / sleep (chantier q-lowpower).
//
//  - Detection alimentation : VBUS present (USB) vs batterie. Sur Pico W, GP24 est
//    pris par le CYW43 (WL_DATA_OUT) : le pad VBUS se lit sur une GPIO DU CYW43,
//    CYW43_WL_GPIO_VBUS_PIN (=2, voir boards/pico_w.h) via cyw43_gpio_get().
//    -> power_vbus() : 1 = VBUS present (USB), 0 = batterie.
//
//  - Power-save CYW43 OPT-IN (CALIBRAGE.md 5c : les PM du CYW43 ont cause des freezes
//    connus sur ce rover ; le defaut reste "off" = CYW43_NONE_PM, comportement actuel) :
//      powersave off -> CYW43_NONE_PM       (pas de PM, securite max)
//      powersave min -> CYW43_AGGRESSIVE_PM (PM1, conso mini, debit reduit)
//      powersave perf-> CYW43_PERFORMANCE_PM(PM2, PM "preferred" du chip, sauve quand idle)
//    SDK 2.1.1 : il n'existe PAS de CYW43_NO_PM/CYW43_MIN_PM (noms d'anciens SDK) ;
//    les constantes reelles sont CYW43_NONE_PM / CYW43_AGGRESSIVE_PM / CYW43_PERFORMANCE_PM
//    (lib/cyw43-driver/src/cyw43.h:643-653).
//
//  - Mode auto (cfg "powersave_auto" 0|1, defaut 0) : si vbus=0 (batterie) ET aucun
//    client TCP/BLE connecte ET aucune activite (commande) depuis > POWERSAVE_IDLE_S
//    ET consignes moteurs nulles ET pas de go/turn/OTA en cours -> PM PERFORMANCE ;
//    des qu'une commande arrive ou qu'un client se connecte -> retour au mode cfg.
//    Logique dans power_poll(), appelee toutes les 1 s depuis la boucle principale
//    (serveur_tcp) â€” JAMAIS dans un callback lwIP.
//
//  - "sleep <s>" (1..3600, opt-in, desactive par defaut) : SLEEP LOGICIEL (pas de dormant
//    XOSC) â€” voir power.c pour le pourquoi (SDK 2.1.1 n'a plus sleep_goto_dormant_until_* ;
//    le dormant reel exige un power-cycle du CYW43, source de freezes connus 5c, et un
//    desarmement du watchdog). Ici : moteurs stop + core1 parque EN RAM, PM max,
//    CPU ralenti a POWER_SLEEP_CPU_KHZ, LED off ; la boucle continue de pomper
//    cyw43_arch_poll() + watchdog nourri ; reveil sur timer, commande, client,
//    BOOTSEL ou front VBUS. Au reveil : restauration complete (horloge, PM cfg, core1).
#pragma once
#include <stdint.h>
#include <stdbool.h>

// modes power-save (persistÃ©s dans cfg.powersave)
enum { PS_OFF = 0, PS_MIN = 1, PS_PERF = 2 };   // off=NONE_PM, min=AGGRESSIVE_PM, perf=PERFORMANCE_PM

// raisons de reveil de "sleep <s>"
enum { WAKE_TIMER = 1, WAKE_CMD = 2, WAKE_CLIENT = 3, WAKE_BOOTSEL = 4, WAKE_VBUS = 5 };

// ---- etat ----
void power_init(void);            // apres wifi_init() reussi : vbus + applique cfg.powersave
int  power_vbus(void);            // 1 = VBUS present (USB), 0 = batterie (cache si CYW43 down)
int  power_pm_mode(void);         // mode applique courant (PS_*)
int  power_auto_active(void);     // 1 = le mode auto (PERFORMANCE_PM sur batterie idle) est actif
const char *power_pm_str(void);   // "off" | "min" | "perf" | "perf(auto)" (pour status)
const char *ps_mode_str(int m);   // "off" | "min" | "perf" (pour reponses de commandes)

// applique un mode PM au CYW43 (no-op si cyw43 down) ; appele par power_poll et "powersave"
void power_set_mode(int m);
void power_invalidate(void);      // force la re-application au prochain power_poll (ex: apres hard recover)

// a appeler a chaque commande recue (cmd_handle_line) et a chaque connexion client :
// fait "vivre" le rover pour le mode auto (retour au mode cfg immediat)
void power_touch(void);
uint32_t power_last_activity(void);

// poll 1 Hz depuis la boucle principale : vbus + machine a etats auto
void power_poll(void);

// sleep logiciel s secondes (1..3600) â€” BLOQUANT, appele UNIQUEMENT depuis la boucle
// principale (jamais un callback lwIP) ; watchdog + cyw43_arch_poll nourris pendant.
// Retourne la raison du reveil (WAKE_*).
int  power_do_sleep(uint32_t s);
int  power_sleeping(void);        // 1 si un sleep est en cours
uint32_t power_sleep_remaining(void);  // secondes restantes (0 si pas de sleep)

// ---- machine a etats AUTO, fonctions pures (testees en host avec mocks) ----
// 1 si le mode auto doit passer en PERFORMANCE_PM maintenant, 0 sinon.
int ps_auto_engage(int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy);
// mode a appliquer : PS_PERF si auto engage, sinon cfg_mode.
int ps_select_mode(int cfg_mode, int auto_en, int vbus, int clients,
                   uint32_t now_us, uint32_t last_act_us,
                   int cons_nulle, int busy);
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
