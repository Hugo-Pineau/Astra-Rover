<<<<<<< HEAD
// net.h â€” serveur TCP raw lwIP (port 4242) + protocole texte '\n' + canal BLE (ble.c)
//          + console locale USB CDC + canal TLS 4243 optionnel (tls.c, ROVER_TLS=ON)
//          + securite d'acces (lockout, rate-limit partagÃ©s sur tous les canaux distants).
// Toutes les callbacks lwIP tournent sur core0 via cyw43_arch_poll() (mode poll).
// FUSION _work/integration2 : le parser de commandes est source-agnostique :
// cmd_handle_line(line, src) avec 4 sources (TCP / BLE / USB console / TLS).
#pragma once
#include <stdint.h>
#include "lwip/tcp.h"

// sources de lignes de commandes (TCP 4242 / BLE NUS / console USB CDC locale /
// TCP chiffrÃ© TLS 4243 si ROVER_TLS=ON)
enum { SRC_TCP = 0, SRC_BLE = 1, SRC_USB = 2, SRC_TLS = 3, NB_SRC = 4 };

extern struct tcp_pcb *srv_pcb;    // listen pcb
extern struct tcp_pcb *cli_pcb;    // client courant (unique)
extern volatile int req_reboot;    // 0=rien, 1=watchdog_reboot, 2=reset_usb_boot (BOOTSEL)

void serveur_tcp_init(void);       // cree listen 4242 (retry gere par l'appelant)
void serveur_tcp(void);            // boucle infinie core0

// Parser commun TCP/BLE/USB : pose cur_src=src (sticky) pendant le traitement pour
// que send_line() route les reponses vers la bonne source (fifo TCP, notify BLE,
// ou printf USB). "Sticky" : les reponses DIFFEREES de la boucle principale
// (req_dist, req_bias_cal, ota pendant un flash, go/turn...) partent aussi vers
// la source de la derniere commande recue (les commandes sont serialisees sur core0).
void cmd_handle_line(char *line, int src);

// Execute une ligne de commande comme si elle venait de la source courante
// (rejeu de macro) : boucle principale UNIQUEMENT, jamais un callback lwIP.
void net_exec_line(char *line);

// 1 si au moins un canal distant est connecte (TCP ou BLE ou TLS) â€” pour odo go/turn.
int net_any_client(void);

// q-lowpower : 1 si un go/turn/OTA est en cours ou en attente (machine a etats power-save).
int net_move_busy(void);

void send_line(const char *s);     // vers la source courante (jamais de tcp_write en callback)
void send_line_all(const char *s); // fan-out telemetrie "tl ..." : fifo TCP si client TCP,
                                   // notify BLE si central BLE connecte ET auth, (pas la console USB)

void tx_flush(void);               // vide la fifo TX vers le client TCP (boucle principale)

void client_perdu(void);           // ferme proprement le client TCP courant
void client_oublie(void);          // reset etat client TCP SANS toucher au pcb (deja desalloue)

// ---- console locale USB CDC + arret d'urgence BOOTSEL (p-secu) ----
void console_usb_poll(void);       // lit les lignes stdin (USB CDC) -> cmd_handle_line(.., SRC_USB)
void bootsel_poll(void);           // BOOTSEL > BOOTSEL_HOLD_MS -> arret d'urgence moteurs

// ---- etat du canal BLE (utilise par ble.c) ----
void net_ble_reset(void);          // reset auth/flags BLE (connexion ou deconnexion BLE)
int  net_ble_consume_drop(void);   // 1 (une fois) si "err auth" BLE -> deconnexion apres flush

// ---- wrapper rate-limit generique (TCP plain, TLS, BLE) ----
// Applique rate_allow(src) puis cmd_handle_line(line, src) ; "err rate" sinon.
// Utilise par tls.c (SRC_TLS) comme handle_line_tcp l'est pour SRC_TCP (static).
void net_handle_line_remote(char *line, int src);

// 1 si une reception OTA ("flash <len>"/"flashs <len> <sig>") est en attente de
// traitement dans la boucle principale : le canal qui la recoit doit stage le
// binaire qui suit.
int net_req_ota_pending(void);

// ---- etat du canal TLS (utilise par tls.c, ROVER_TLS=1 uniquement) ----
#if defined(ROVER_TLS) && ROVER_TLS
void net_tls_reset(void);          // reset auth/flags TLS (connexion/deconnexion TLS)
int  net_tls_consume_drop(void);   // 1 (une fois) si "err auth" TLS -> deconnexion apres flush
void net_tls_accepted(void);       // pose cur_src=SRC_TLS + reset + envoie "hello"
#endif
=======
// net.h â€” serveur TCP raw lwIP (port 4242) + protocole texte '\n' + canal BLE (ble.c)
//          + console locale USB CDC + canal TLS 4243 optionnel (tls.c, ROVER_TLS=ON)
//          + securite d'acces (lockout, rate-limit partagÃ©s sur tous les canaux distants).
// Toutes les callbacks lwIP tournent sur core0 via cyw43_arch_poll() (mode poll).
// FUSION _work/integration2 : le parser de commandes est source-agnostique :
// cmd_handle_line(line, src) avec 4 sources (TCP / BLE / USB console / TLS).
#pragma once
#include <stdint.h>
#include "lwip/tcp.h"

// sources de lignes de commandes (TCP 4242 / BLE NUS / console USB CDC locale /
// TCP chiffrÃ© TLS 4243 si ROVER_TLS=ON)
enum { SRC_TCP = 0, SRC_BLE = 1, SRC_USB = 2, SRC_TLS = 3, NB_SRC = 4 };

extern struct tcp_pcb *srv_pcb;    // listen pcb
extern struct tcp_pcb *cli_pcb;    // client courant (unique)
extern volatile int req_reboot;    // 0=rien, 1=watchdog_reboot, 2=reset_usb_boot (BOOTSEL)

void serveur_tcp_init(void);       // cree listen 4242 (retry gere par l'appelant)
void serveur_tcp(void);            // boucle infinie core0

// Parser commun TCP/BLE/USB : pose cur_src=src (sticky) pendant le traitement pour
// que send_line() route les reponses vers la bonne source (fifo TCP, notify BLE,
// ou printf USB). "Sticky" : les reponses DIFFEREES de la boucle principale
// (req_dist, req_bias_cal, ota pendant un flash, go/turn...) partent aussi vers
// la source de la derniere commande recue (les commandes sont serialisees sur core0).
void cmd_handle_line(char *line, int src);

// Execute une ligne de commande comme si elle venait de la source courante
// (rejeu de macro) : boucle principale UNIQUEMENT, jamais un callback lwIP.
void net_exec_line(char *line);

// 1 si au moins un canal distant est connecte (TCP ou BLE ou TLS) â€” pour odo go/turn.
int net_any_client(void);

// q-lowpower : 1 si un go/turn/OTA est en cours ou en attente (machine a etats power-save).
int net_move_busy(void);

void send_line(const char *s);     // vers la source courante (jamais de tcp_write en callback)
void send_line_all(const char *s); // fan-out telemetrie "tl ..." : fifo TCP si client TCP,
                                   // notify BLE si central BLE connecte ET auth, (pas la console USB)

void tx_flush(void);               // vide la fifo TX vers le client TCP (boucle principale)

void client_perdu(void);           // ferme proprement le client TCP courant
void client_oublie(void);          // reset etat client TCP SANS toucher au pcb (deja desalloue)

// ---- console locale USB CDC + arret d'urgence BOOTSEL (p-secu) ----
void console_usb_poll(void);       // lit les lignes stdin (USB CDC) -> cmd_handle_line(.., SRC_USB)
void bootsel_poll(void);           // BOOTSEL > BOOTSEL_HOLD_MS -> arret d'urgence moteurs

// ---- etat du canal BLE (utilise par ble.c) ----
void net_ble_reset(void);          // reset auth/flags BLE (connexion ou deconnexion BLE)
int  net_ble_consume_drop(void);   // 1 (une fois) si "err auth" BLE -> deconnexion apres flush

// ---- wrapper rate-limit generique (TCP plain, TLS, BLE) ----
// Applique rate_allow(src) puis cmd_handle_line(line, src) ; "err rate" sinon.
// Utilise par tls.c (SRC_TLS) comme handle_line_tcp l'est pour SRC_TCP (static).
void net_handle_line_remote(char *line, int src);

// 1 si une reception OTA ("flash <len>"/"flashs <len> <sig>") est en attente de
// traitement dans la boucle principale : le canal qui la recoit doit stage le
// binaire qui suit.
int net_req_ota_pending(void);

// ---- etat du canal TLS (utilise par tls.c, ROVER_TLS=1 uniquement) ----
#if defined(ROVER_TLS) && ROVER_TLS
void net_tls_reset(void);          // reset auth/flags TLS (connexion/deconnexion TLS)
int  net_tls_consume_drop(void);   // 1 (une fois) si "err auth" TLS -> deconnexion apres flush
void net_tls_accepted(void);       // pose cur_src=SRC_TLS + reset + envoie "hello"
#endif
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
