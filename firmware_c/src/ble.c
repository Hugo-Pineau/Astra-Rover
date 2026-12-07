<<<<<<< HEAD
// ble.c â€” canal de secours BLE du rover : Nordic UART Service (NUS) sur le CYW43.
//
//  Service  6E400001-B5A3-F393-E0A9-E50E24DCCA9E
//  RX (write, PC->Pico)  6E400002-B5A3-F393-E0A9-E50E24DCCA9E
//  TX (notify, Pico->PC) 6E400003-B5A3-F393-E0A9-E50E24DCCA9E
//  Nom d'annonce : "AstraRover"
//
// Les lignes recues sur RX (terminees par '\n') passent par le MEME parser que le
// TCP : cmd_handle_line(line, SRC_BLE) dans net.c. Les reponses partent en notify TX.
// Auth applicative OBLIGATOIRE aussi sur BLE ("auth <token>" en 1re ligne, meme regle
// que TCP : le canal est sniffable a proximite) -> gere par le parser commun, avec
// req_drop[SRC_BLE] traite ici (deconnexion apres flush de "err auth").
//
// Contraintes NO_SYS=1 (identiques aux callbacks lwIP) : les handlers btstack
// tournent DANS cyw43_arch_poll() (async_context_poll) -> AUCUN busy-wait ici ;
// on empile seulement (fifo TX, buffer RX) et on pose des flags. Le pompage btstack
// (data sources HCI, timers, callbacks) est fait par cyw43_arch_poll() appele dans
// la boucle principale ; ble_poll() ne fait que demander ATT_EVENT_CAN_SEND_NOW.
#include "config.h"
#include "ble.h"

#if ROVER_BLE

#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "ble/gatt-service/nordic_spp_service_server.h"
#include "ble_nus.h"        // genere au build par compile_gatt.py depuis src/ble_nus.gatt

#include "net.h"
#include "ota.h"
#include "motors.h"
#include "sensors.h"    // scan_stop_all_silent

#define BLE_ADV_NAME "AstraRover"

static hci_con_handle_t ble_con = HCI_CON_HANDLE_INVALID;
static int ble_notify_on = 0;                       // CCCD TX enable par le central
static btstack_packet_callback_registration_t hci_event_reg;
static btstack_context_callback_registration_t can_send_reg;
static int can_send_pending = 0;                    // une requete CAN_SEND_NOW en vol
static int drop_pending = 0;                        // auth KO : deconnexion apres flush
static uint32_t drop_t0 = 0;

// fifo TX 8 x 160 (meme sizing que le TCP) ; chaque entree est envoyee en 1..n
// notifications de (mtu-3) octets max.
static char ble_tx[8][160];
static int tx_head = 0, tx_tail = 0;
static size_t tx_off = 0;   // offset d'envoi dans l'entree courante (reprise apres echec)

// buffer RX lignes (terminadas por '\n')
static char ble_rx[256];
static size_t ble_rxlen = 0;

void ble_send_line(const char *s) {
    int next = (tx_head + 1) % 8;
    if (next != tx_tail) {
        strncpy(ble_tx[tx_head], s, 159);
        ble_tx[tx_head][159] = 0;
        tx_head = next;
    }
}

int ble_is_connected(void) {
    return ble_con != HCI_CON_HANDLE_INVALID;
}

// Envoie les lignes en attente vers TX (notify). Appele UNIQUEMENT depuis le
// handler btstack (ATT_EVENT_CAN_SEND_NOW), jamais en busy-wait.
static void ble_tx_pump(void) {
    if (ble_con == HCI_CON_HANDLE_INVALID || !ble_notify_on) return;
    uint16_t maxp = att_server_get_mtu(ble_con);
    if (maxp < 23) maxp = 23;
    maxp -= 3;   // ATT header
    while (tx_tail != tx_head) {
        const char *s = ble_tx[tx_tail];
        size_t len = strlen(s);
        while (tx_off < len) {
            size_t n = len - tx_off;
            if (n > maxp) n = maxp;
            if (nordic_spp_service_server_send(ble_con, (const uint8_t *)s + tx_off, (uint16_t)n) != 0)
                return;   // plus de buffer HCI : on reprend a tx_off au prochain CAN_SEND_NOW
            tx_off += n;
        }
        tx_tail = (tx_tail + 1) % 8;
        tx_off = 0;
    }
}

// Handler enregistre aupres de nordic_spp_service_server_init :
//  - RFCOMM_DATA_PACKET        = octets recus sur RX (write) -> parser commun
//  - HCI_EVENT_GATTSERVICE_META= CONNECTED/DISCONNECTED (CCCD TX enable/disable)
static void ble_spp_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    if (packet_type == RFCOMM_DATA_PACKET) {
        ble_con = (hci_con_handle_t)channel;
        // mode binaire OTA (commande "flash <len>") : octets bruts -> ota_feed,
        // comme le flux TCP ; on jette pendant l'erase du slot B (pas encore "ready")
        if (ota_erasing_now()) return;
        if (ota_mode) { ota_feed(packet, size); return; }
        // pass 1 "flashs" (q-otasign) : octets bruts -> hash SHA-512 seul
        if (ota_hash_mode) { ota_feed_hash(packet, size); return; }
        for (uint16_t i = 0; i < size; i++) {
            char c = (char)packet[i];
            if (c == '\r') continue;
            if (c == '\n') {
                ble_rx[ble_rxlen] = 0;
                if (ble_rxlen) cmd_handle_line(ble_rx, SRC_BLE);   // MEME parser que TCP
                ble_rxlen = 0;
            } else if (ble_rxlen < sizeof(ble_rx) - 1) {
                ble_rx[ble_rxlen++] = c;
            } else {
                ble_rxlen = 0;   // ligne aberrante -> jette
            }
        }
        return;
    }
    if (packet_type == HCI_EVENT_PACKET &&
        hci_event_packet_get_type(packet) == HCI_EVENT_GATTSERVICE_META) {
        switch (hci_event_gattservice_meta_get_subevent_code(packet)) {
            case GATTSERVICE_SUBEVENT_SPP_SERVICE_CONNECTED:
                ble_con = gattservice_subevent_spp_service_connected_get_con_handle(packet);
                ble_notify_on = 1;
                printf("BLE: notifications ON (con 0x%04x)\n", (unsigned)ble_con);
                break;
            case GATTSERVICE_SUBEVENT_SPP_SERVICE_DISCONNECTED:
                ble_notify_on = 0;
                break;
            default:
                break;
        }
    }
}

static void ble_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    UNUSED(channel);
    UNUSED(size);
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) {
                // re-arm de l'advertising (idempotent ; couvre un eventuel
                // hard recover CYW43 qui re-init btstack)
                gap_advertisements_enable(1);
                printf("BLE: HCI working, advertising \"%s\"\n", BLE_ADV_NAME);
            }
            break;
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE) {
                ble_con = gap_subevent_le_connection_complete_get_connection_handle(packet);
                ble_rxlen = 0;
                tx_head = tx_tail = 0;
                tx_off = 0;
                can_send_pending = 0;
                net_ble_reset();               // auth BLE retombe a 0
                ble_send_line("hello\n");      // le client doit repondre "auth <ROVER_TOKEN>"
                printf("BLE: connecte con=0x%04x\n", (unsigned)ble_con);
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (ble_con != HCI_CON_HANDLE_INVALID &&
                hci_event_disconnection_complete_get_connection_handle(packet) == ble_con) {
                ble_con = HCI_CON_HANDLE_INVALID;
                ble_notify_on = 0;
                ble_rxlen = 0;
                tx_head = tx_tail = 0;
                tx_off = 0;
                can_send_pending = 0;
                drop_pending = 0;
                net_ble_reset();
                if (!net_any_client()) {        // plus aucun client (TCP ni BLE)
                    scan_stop_all_silent();     // pas de scan fantome sans client
                    moteurs_stop();             // plus aucun client -> moteurs a 0
                }
                printf("BLE: deconnecte\n");
            }
            break;
        case ATT_EVENT_CAN_SEND_NOW:
            can_send_pending = 0;
            ble_tx_pump();
            break;
        default:
            break;
    }
}

// Advertisement : flags (LE general discoverable, BR/EDR non supporte) + nom complet.
static const uint8_t adv_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x0C, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'A','s','t','r','a','R','o','v','e','r'
};

void ble_init(void) {
    l2cap_init();
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT); // Just Works si un central insiste

    // GATT db generee (GAP "AstraRover" + NUS) ; lectures statiques gerees par
    // att_server, ecritures NUS gerees par nordic_spp_service_server.
    att_server_init(profile_data, NULL, NULL);
    nordic_spp_service_server_init(&ble_spp_handler);

    // NB: pas de gap_set_local_name ici (reserve ENABLE_CLASSIC dans cette version) :
    // le nom "AstraRover" est dans le GATT (GAP_DEVICE_NAME) + dans l'advertising ci-dessous.
    bd_addr_t null_addr;
    memset(null_addr, 0, sizeof(null_addr));
    gap_advertisements_set_params(0x0030, 0x0030, 0, 0, null_addr, 0x07, 0x00);
    gap_advertisements_set_data(sizeof(adv_data), (uint8_t *)adv_data);
    gap_advertisements_enable(1);

    hci_event_reg.callback = &ble_packet_handler;
    hci_add_event_handler(&hci_event_reg);
    att_server_register_packet_handler(&ble_packet_handler);

    hci_power_control(HCI_POWER_ON);   // demarre le BT du CYW43 (partage avec le WiFi)
    printf("BLE: NUS init, annonce \"%s\" (6E400001-B5A3-F393-E0A9-E50E24DCCA9E)\n", BLE_ADV_NAME);
}

// Boucle principale core0 (non bloquant) : demande CAN_SEND_NOW si des reponses
// BLE sont en attente, et deconnecte apres un "err auth" (req_drop[SRC_BLE]).
void ble_poll(void) {
    if (net_ble_consume_drop()) {
        drop_pending = 1;
        drop_t0 = time_us_32();
    }
    if (drop_pending && ble_con != HCI_CON_HANDLE_INVALID) {
        // laisse le temps au "err auth" de partir en notify, puis deconnecte
        if (tx_tail == tx_head || (int32_t)(time_us_32() - drop_t0) > 500000) {
            drop_pending = 0;
            printf("BLE: auth KO -> deconnexion\n");
            gap_disconnect(ble_con);
        }
    }
    // meme pendant un drop_pending : il faut pouvoir flush "err auth" avant de deconnecter
    if (ble_con != HCI_CON_HANDLE_INVALID && ble_notify_on &&
        tx_tail != tx_head && !can_send_pending) {
        can_send_pending = 1;
        nordic_spp_service_server_request_can_send_now(&can_send_reg, ble_con);
    }
}

#endif // ROVER_BLE
=======
// ble.c â€” canal de secours BLE du rover : Nordic UART Service (NUS) sur le CYW43.
//
//  Service  6E400001-B5A3-F393-E0A9-E50E24DCCA9E
//  RX (write, PC->Pico)  6E400002-B5A3-F393-E0A9-E50E24DCCA9E
//  TX (notify, Pico->PC) 6E400003-B5A3-F393-E0A9-E50E24DCCA9E
//  Nom d'annonce : "AstraRover"
//
// Les lignes recues sur RX (terminees par '\n') passent par le MEME parser que le
// TCP : cmd_handle_line(line, SRC_BLE) dans net.c. Les reponses partent en notify TX.
// Auth applicative OBLIGATOIRE aussi sur BLE ("auth <token>" en 1re ligne, meme regle
// que TCP : le canal est sniffable a proximite) -> gere par le parser commun, avec
// req_drop[SRC_BLE] traite ici (deconnexion apres flush de "err auth").
//
// Contraintes NO_SYS=1 (identiques aux callbacks lwIP) : les handlers btstack
// tournent DANS cyw43_arch_poll() (async_context_poll) -> AUCUN busy-wait ici ;
// on empile seulement (fifo TX, buffer RX) et on pose des flags. Le pompage btstack
// (data sources HCI, timers, callbacks) est fait par cyw43_arch_poll() appele dans
// la boucle principale ; ble_poll() ne fait que demander ATT_EVENT_CAN_SEND_NOW.
#include "config.h"
#include "ble.h"

#if ROVER_BLE

#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "ble/gatt-service/nordic_spp_service_server.h"
#include "ble_nus.h"        // genere au build par compile_gatt.py depuis src/ble_nus.gatt

#include "net.h"
#include "ota.h"
#include "motors.h"
#include "sensors.h"    // scan_stop_all_silent

#define BLE_ADV_NAME "AstraRover"

static hci_con_handle_t ble_con = HCI_CON_HANDLE_INVALID;
static int ble_notify_on = 0;                       // CCCD TX enable par le central
static btstack_packet_callback_registration_t hci_event_reg;
static btstack_context_callback_registration_t can_send_reg;
static int can_send_pending = 0;                    // une requete CAN_SEND_NOW en vol
static int drop_pending = 0;                        // auth KO : deconnexion apres flush
static uint32_t drop_t0 = 0;

// fifo TX 8 x 160 (meme sizing que le TCP) ; chaque entree est envoyee en 1..n
// notifications de (mtu-3) octets max.
static char ble_tx[8][160];
static int tx_head = 0, tx_tail = 0;
static size_t tx_off = 0;   // offset d'envoi dans l'entree courante (reprise apres echec)

// buffer RX lignes (terminadas por '\n')
static char ble_rx[256];
static size_t ble_rxlen = 0;

void ble_send_line(const char *s) {
    int next = (tx_head + 1) % 8;
    if (next != tx_tail) {
        strncpy(ble_tx[tx_head], s, 159);
        ble_tx[tx_head][159] = 0;
        tx_head = next;
    }
}

int ble_is_connected(void) {
    return ble_con != HCI_CON_HANDLE_INVALID;
}

// Envoie les lignes en attente vers TX (notify). Appele UNIQUEMENT depuis le
// handler btstack (ATT_EVENT_CAN_SEND_NOW), jamais en busy-wait.
static void ble_tx_pump(void) {
    if (ble_con == HCI_CON_HANDLE_INVALID || !ble_notify_on) return;
    uint16_t maxp = att_server_get_mtu(ble_con);
    if (maxp < 23) maxp = 23;
    maxp -= 3;   // ATT header
    while (tx_tail != tx_head) {
        const char *s = ble_tx[tx_tail];
        size_t len = strlen(s);
        while (tx_off < len) {
            size_t n = len - tx_off;
            if (n > maxp) n = maxp;
            if (nordic_spp_service_server_send(ble_con, (const uint8_t *)s + tx_off, (uint16_t)n) != 0)
                return;   // plus de buffer HCI : on reprend a tx_off au prochain CAN_SEND_NOW
            tx_off += n;
        }
        tx_tail = (tx_tail + 1) % 8;
        tx_off = 0;
    }
}

// Handler enregistre aupres de nordic_spp_service_server_init :
//  - RFCOMM_DATA_PACKET        = octets recus sur RX (write) -> parser commun
//  - HCI_EVENT_GATTSERVICE_META= CONNECTED/DISCONNECTED (CCCD TX enable/disable)
static void ble_spp_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    if (packet_type == RFCOMM_DATA_PACKET) {
        ble_con = (hci_con_handle_t)channel;
        // mode binaire OTA (commande "flash <len>") : octets bruts -> ota_feed,
        // comme le flux TCP ; on jette pendant l'erase du slot B (pas encore "ready")
        if (ota_erasing_now()) return;
        if (ota_mode) { ota_feed(packet, size); return; }
        // pass 1 "flashs" (q-otasign) : octets bruts -> hash SHA-512 seul
        if (ota_hash_mode) { ota_feed_hash(packet, size); return; }
        for (uint16_t i = 0; i < size; i++) {
            char c = (char)packet[i];
            if (c == '\r') continue;
            if (c == '\n') {
                ble_rx[ble_rxlen] = 0;
                if (ble_rxlen) cmd_handle_line(ble_rx, SRC_BLE);   // MEME parser que TCP
                ble_rxlen = 0;
            } else if (ble_rxlen < sizeof(ble_rx) - 1) {
                ble_rx[ble_rxlen++] = c;
            } else {
                ble_rxlen = 0;   // ligne aberrante -> jette
            }
        }
        return;
    }
    if (packet_type == HCI_EVENT_PACKET &&
        hci_event_packet_get_type(packet) == HCI_EVENT_GATTSERVICE_META) {
        switch (hci_event_gattservice_meta_get_subevent_code(packet)) {
            case GATTSERVICE_SUBEVENT_SPP_SERVICE_CONNECTED:
                ble_con = gattservice_subevent_spp_service_connected_get_con_handle(packet);
                ble_notify_on = 1;
                printf("BLE: notifications ON (con 0x%04x)\n", (unsigned)ble_con);
                break;
            case GATTSERVICE_SUBEVENT_SPP_SERVICE_DISCONNECTED:
                ble_notify_on = 0;
                break;
            default:
                break;
        }
    }
}

static void ble_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    UNUSED(channel);
    UNUSED(size);
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) {
                // re-arm de l'advertising (idempotent ; couvre un eventuel
                // hard recover CYW43 qui re-init btstack)
                gap_advertisements_enable(1);
                printf("BLE: HCI working, advertising \"%s\"\n", BLE_ADV_NAME);
            }
            break;
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE) {
                ble_con = gap_subevent_le_connection_complete_get_connection_handle(packet);
                ble_rxlen = 0;
                tx_head = tx_tail = 0;
                tx_off = 0;
                can_send_pending = 0;
                net_ble_reset();               // auth BLE retombe a 0
                ble_send_line("hello\n");      // le client doit repondre "auth <ROVER_TOKEN>"
                printf("BLE: connecte con=0x%04x\n", (unsigned)ble_con);
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (ble_con != HCI_CON_HANDLE_INVALID &&
                hci_event_disconnection_complete_get_connection_handle(packet) == ble_con) {
                ble_con = HCI_CON_HANDLE_INVALID;
                ble_notify_on = 0;
                ble_rxlen = 0;
                tx_head = tx_tail = 0;
                tx_off = 0;
                can_send_pending = 0;
                drop_pending = 0;
                net_ble_reset();
                if (!net_any_client()) {        // plus aucun client (TCP ni BLE)
                    scan_stop_all_silent();     // pas de scan fantome sans client
                    moteurs_stop();             // plus aucun client -> moteurs a 0
                }
                printf("BLE: deconnecte\n");
            }
            break;
        case ATT_EVENT_CAN_SEND_NOW:
            can_send_pending = 0;
            ble_tx_pump();
            break;
        default:
            break;
    }
}

// Advertisement : flags (LE general discoverable, BR/EDR non supporte) + nom complet.
static const uint8_t adv_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x0C, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'A','s','t','r','a','R','o','v','e','r'
};

void ble_init(void) {
    l2cap_init();
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT); // Just Works si un central insiste

    // GATT db generee (GAP "AstraRover" + NUS) ; lectures statiques gerees par
    // att_server, ecritures NUS gerees par nordic_spp_service_server.
    att_server_init(profile_data, NULL, NULL);
    nordic_spp_service_server_init(&ble_spp_handler);

    // NB: pas de gap_set_local_name ici (reserve ENABLE_CLASSIC dans cette version) :
    // le nom "AstraRover" est dans le GATT (GAP_DEVICE_NAME) + dans l'advertising ci-dessous.
    bd_addr_t null_addr;
    memset(null_addr, 0, sizeof(null_addr));
    gap_advertisements_set_params(0x0030, 0x0030, 0, 0, null_addr, 0x07, 0x00);
    gap_advertisements_set_data(sizeof(adv_data), (uint8_t *)adv_data);
    gap_advertisements_enable(1);

    hci_event_reg.callback = &ble_packet_handler;
    hci_add_event_handler(&hci_event_reg);
    att_server_register_packet_handler(&ble_packet_handler);

    hci_power_control(HCI_POWER_ON);   // demarre le BT du CYW43 (partage avec le WiFi)
    printf("BLE: NUS init, annonce \"%s\" (6E400001-B5A3-F393-E0A9-E50E24DCCA9E)\n", BLE_ADV_NAME);
}

// Boucle principale core0 (non bloquant) : demande CAN_SEND_NOW si des reponses
// BLE sont en attente, et deconnecte apres un "err auth" (req_drop[SRC_BLE]).
void ble_poll(void) {
    if (net_ble_consume_drop()) {
        drop_pending = 1;
        drop_t0 = time_us_32();
    }
    if (drop_pending && ble_con != HCI_CON_HANDLE_INVALID) {
        // laisse le temps au "err auth" de partir en notify, puis deconnecte
        if (tx_tail == tx_head || (int32_t)(time_us_32() - drop_t0) > 500000) {
            drop_pending = 0;
            printf("BLE: auth KO -> deconnexion\n");
            gap_disconnect(ble_con);
        }
    }
    // meme pendant un drop_pending : il faut pouvoir flush "err auth" avant de deconnecter
    if (ble_con != HCI_CON_HANDLE_INVALID && ble_notify_on &&
        tx_tail != tx_head && !can_send_pending) {
        can_send_pending = 1;
        nordic_spp_service_server_request_can_send_now(&can_send_reg, ble_con);
    }
}

#endif // ROVER_BLE
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
