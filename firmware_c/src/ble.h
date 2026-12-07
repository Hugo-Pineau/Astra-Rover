<<<<<<< HEAD
// ble.h â€” canal de secours BLE (Nordic UART Service) sur le CYW43, via pico_btstack.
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

// A appeler UNE fois apres wifi_init() reussi (cyw43_arch_init a alors deja
// branche btstack_cyw43_init -> hci_init(hci_transport_cyw43_instance())).
void ble_init(void);

// A appeler a chaque tour de la boucle principale core0 (non bloquant) :
// flush des reponses en attente vers la characteristic TX (notify) et
// deconnexion apres "err auth".
void ble_poll(void);

// Empile une ligne vers le client BLE (envoyee en notify TX au prochain
// ATT_EVENT_CAN_SEND_NOW). Buffer 8 x 160 comme le TCP.
void ble_send_line(const char *s);

// 1 si un central BLE est connecte.
int ble_is_connected(void);

#endif
=======
// ble.h â€” canal de secours BLE (Nordic UART Service) sur le CYW43, via pico_btstack.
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

// A appeler UNE fois apres wifi_init() reussi (cyw43_arch_init a alors deja
// branche btstack_cyw43_init -> hci_init(hci_transport_cyw43_instance())).
void ble_init(void);

// A appeler a chaque tour de la boucle principale core0 (non bloquant) :
// flush des reponses en attente vers la characteristic TX (notify) et
// deconnexion apres "err auth".
void ble_poll(void);

// Empile une ligne vers le client BLE (envoyee en notify TX au prochain
// ATT_EVENT_CAN_SEND_NOW). Buffer 8 x 160 comme le TCP.
void ble_send_line(const char *s);

// 1 si un central BLE est connecte.
int ble_is_connected(void);

#endif
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
