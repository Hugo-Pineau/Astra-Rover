<<<<<<< HEAD
// wifi.h â€” WiFi CYW43 : STA (scan + join BSSID, WPA2 mixed, PM off), fallback AP,
// keepalive, hard reset du chip (WL_REG_ON) sans reboot du RP2040.
// FUSION : table SSID persistante (p-conf), ssid/ip courants (p-alertes),
// AP force BOOTSEL (p-secu), reset mDNS/HTTP dans hard recover (p-netplus).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

extern bool wifi_mode_sta;        // true = STA, false = AP fallback
extern bool wifi_ap_force;        // true = AP "RoverAP" force (BOOTSEL au boot) : pas de retry STA
extern uint32_t wifi_down_since;  // 0 = link OK, sinon timestamp du debut de panne
extern bool cyw43_up;             // false = async_context detruit : NE PAS cyw43_arch_poll()
int  wifi_rssi_dbm(void);         // RSSI STA en dBm (negatif), 0 si AP/non connecte

bool wifi_init(void);             // cyw43_arch_init_with_country(FRANCE) + PM off
int  wifi_sta_try(void);          // une tentative STA (scan + join BSSID) ; 0/1
void wifi_ap_start(void);         // mode AP RoverAP (avec poll pompe borne)
void wifi_print_ip(void);

// SSID courant (STA : dernier SSID joint ; AP : AP_SSID) â€” pour la commande "status" / status.json
const char *wifi_ssid_courant(void);
// Adresse IPv4 courante en texte ("0.0.0.0" si netif absente) â€” pour "status" / status.json
void wifi_ip_str(char *buf, size_t n);

// ---- table des SSIDs persistante (cfgstore, p-conf) ----
// WIFI_SSIDS[]/WIFI_PASSS pointent sur des buffers modifiables (wifi.c) :
// wifi_cfg_defaults() remet les entrees de compilation, wifi_cfg_set/clear/add/del
// modifient la table en RAM (persistee en flash par "conf save" / "wifi add|del").
void wifi_cfg_defaults(void);
void wifi_cfg_set(int i, const char *ssid, const char *pass); // i in [0..WIFI_NB_SSID-1]
void wifi_cfg_clear(int i);                                   // entree vide (ssid[0]=0)
int  wifi_cfg_add(const char *ssid, const char *pass);        // index >= 0, -1 si plein/args KO ; ssid existant -> maj pass
int  wifi_cfg_del(const char *ssid);                          // 0 ok, -1 introuvable
const char *wifi_cfg_ssid(int i);                             // NULL si i hors bornes
const char *wifi_cfg_pass(int i);

void wifi_keepalive(void);        // a appeler regulierement depuis la boucle principale
void wifi_touch_last_check(void); // reset du timer de re-essai STA (apres hard recover)
bool wifi_hard_recover(void);     // deinit + pulse WL_REG_ON + re-init ; false si KO
=======
// wifi.h â€” WiFi CYW43 : STA (scan + join BSSID, WPA2 mixed, PM off), fallback AP,
// keepalive, hard reset du chip (WL_REG_ON) sans reboot du RP2040.
// FUSION : table SSID persistante (p-conf), ssid/ip courants (p-alertes),
// AP force BOOTSEL (p-secu), reset mDNS/HTTP dans hard recover (p-netplus).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

extern bool wifi_mode_sta;        // true = STA, false = AP fallback
extern bool wifi_ap_force;        // true = AP "RoverAP" force (BOOTSEL au boot) : pas de retry STA
extern uint32_t wifi_down_since;  // 0 = link OK, sinon timestamp du debut de panne
extern bool cyw43_up;             // false = async_context detruit : NE PAS cyw43_arch_poll()
int  wifi_rssi_dbm(void);         // RSSI STA en dBm (negatif), 0 si AP/non connecte

bool wifi_init(void);             // cyw43_arch_init_with_country(FRANCE) + PM off
int  wifi_sta_try(void);          // une tentative STA (scan + join BSSID) ; 0/1
void wifi_ap_start(void);         // mode AP RoverAP (avec poll pompe borne)
void wifi_print_ip(void);

// SSID courant (STA : dernier SSID joint ; AP : AP_SSID) â€” pour la commande "status" / status.json
const char *wifi_ssid_courant(void);
// Adresse IPv4 courante en texte ("0.0.0.0" si netif absente) â€” pour "status" / status.json
void wifi_ip_str(char *buf, size_t n);

// ---- table des SSIDs persistante (cfgstore, p-conf) ----
// WIFI_SSIDS[]/WIFI_PASSS pointent sur des buffers modifiables (wifi.c) :
// wifi_cfg_defaults() remet les entrees de compilation, wifi_cfg_set/clear/add/del
// modifient la table en RAM (persistee en flash par "conf save" / "wifi add|del").
void wifi_cfg_defaults(void);
void wifi_cfg_set(int i, const char *ssid, const char *pass); // i in [0..WIFI_NB_SSID-1]
void wifi_cfg_clear(int i);                                   // entree vide (ssid[0]=0)
int  wifi_cfg_add(const char *ssid, const char *pass);        // index >= 0, -1 si plein/args KO ; ssid existant -> maj pass
int  wifi_cfg_del(const char *ssid);                          // 0 ok, -1 introuvable
const char *wifi_cfg_ssid(int i);                             // NULL si i hors bornes
const char *wifi_cfg_pass(int i);

void wifi_keepalive(void);        // a appeler regulierement depuis la boucle principale
void wifi_touch_last_check(void); // reset du timer de re-essai STA (apres hard recover)
bool wifi_hard_recover(void);     // deinit + pulse WL_REG_ON + re-init ; false si KO
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
