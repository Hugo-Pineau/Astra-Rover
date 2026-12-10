// ble.h — canal BLE principal (Nordic UART Service) sur le CYW43, via pico_btstack.
//
// VARIANTE firmware_c_ble : le lien nominal passe par le BLE
//   PC -> Tailscale -> telephone (relais) -> BLE -> rover
// d'ou trois reglages qui n'existent pas dans firmware_c :
//   - ATT MTU 247 (244 octets utiles par notification) : refuse d'avance le
//     "MTU 23 -> 20 o/notify" qui plafonne le debit a 3-6 Ko/s ;
//   - trame TX = min(MTU negocie, 247) - 3, fragmentation dans ble_frag.c ;
//   - connection interval court demande au master (7,5-15 ms, config.h) ;
//   - telemetrie "tl" a 10 Hz sur BLE (net.c) et rate-limit identique a TCP.
//
// En NO_SYS=1 (poll), cyw43_arch_poll() pompe AUSSI btstack : pico_btstack_cyw43
// branche le run loop btstack sur le MEME async_context que pico_cyw43_arch_lwip_poll
// (btstack_run_loop_async_context). Il n'y a donc PAS de run loop btstack separe a
// appeler : la boucle principale continue d'appeler cyw43_arch_poll(), et ble_poll()
// ne s'occupe que de vider la fifo TX vers les notifications.
//
// Compile uniquement si ROVER_BLE=1 (option CMake, ON par defaut ; -DROVER_BLE=OFF
// desactive tout le BLE si btstack ne link pas).
#pragma once

#ifndef ROVER_BLE
#define ROVER_BLE 0
#endif

#if ROVER_BLE

#include <stdint.h>

// A appeler UNE fois apres wifi_init() reussi (cyw43_arch_init a alors deja
// branche btstack_cyw43_init -> hci_init(hci_transport_cyw43_instance())).
// Pose aussi l2cap_set_max_le_mtu(BLE_ATT_MTU_MAX) et la plage de connection
// interval acceptee (7,5-3200 x 1,25 ms).
void ble_init(void);

// A appeler a chaque tour de la boucle principale core0 (non bloquant) : flush
// des reponses en attente vers la characteristic TX (notify) et deconnexion
// apres "err auth". Demande aussi le connection interval court a la connexion.
void ble_poll(void);

// Empile une ligne vers le client BLE (envoyee en notify TX au prochain
// ATT_EVENT_CAN_SEND_NOW). File BLE_TX_FIFO_N x BLE_TX_LINE_MAX (config.h) :
// une ligne <= 244 o part en UNE notification a MTU 247, au-dela elle est
// fragmentee par ble_tx_pump (ble_frag.c).
void ble_send_line(const char *s);

// 1 si un central BLE est connecte.
int ble_is_connected(void);

// MTU ATT effectivement negocie (23 tant que le central n'a pas fait
// ATT_EXCHANGE_MTU_REQUEST ; 247 apres). 0 si aucun central connecte.
// Diagnostique : "BLE: MTU=247 notifications 244 o".
uint16_t ble_mtu(void);

#endif
