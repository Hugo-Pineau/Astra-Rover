// ble_link.h — pont Nordic UART Service (NUS) pour firmware_ble_native.
//
// Contexte d'exécution (pico_cyw43_arch_none = threadsafe_background) :
// TOUS les handlers btstack (connexions, données RX, CAN_SEND_NOW, timer)
// tournent dans le contexte async_context du SDK (basse priorité IRQ), PAS
// dans la boucle principale. Règles :
//  - le main ne touche AUCUNE API btstack directement ;
//  - les échanges se font par anneaux single-producer/single-consumer :
//      RX : btstack -> main (lignes terminées),       ble_link_pop_line()
//      TX : main -> btstack (pump sur CAN_SEND_NOW),  ble_send_line()
//      EV : btstack -> main (journal),                 ble_link_pop_event()
//  - l'advertising est ré-armé à CHAQUE déconnexion (bug du firmware_c_ble :
//    sans cela il restait muet jusqu'au prochain reset).
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// Événements (consommés par la boucle principale, qui les imprime)
typedef enum {
    BLE_EV_CONN = 1,     // a = con handle ; b = interval ms x10
    BLE_EV_DISC,         // a = raison HCI
    BLE_EV_MTU,          // a = MTU négocié
    BLE_EV_CCCD_ON,      // notifications activées par le central
    BLE_EV_CCCD_OFF,
} ble_event_t;

void ble_link_init(void);                 // après cyw43_arch_init()
bool ble_link_connected(void);
bool ble_link_notify_on(void);
void ble_send_line(const char *s);       // file TX (appels depuis le main)
int  ble_link_tx_free(void);             // places libres file TX (0..N-1) : pour sauter
                                        // une emission periodique ('tl') si presque pleine
int  ble_link_pop_line(char *dst, size_t n);   // 1 = ligne copiée, 0 = rien
int  ble_link_pop_event(ble_event_t *ev, uint32_t *a, uint32_t *b);
void ble_link_request_disconnect(void);   // ex : après "err auth" (main)
