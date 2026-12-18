// ble_link.c — serveur NUS (Nordic UART Service) pour firmware_ble_native.
//
// Service  6E400001-B5A3-F393-E0A9-E50E24DCCA9E
// RX (write, central -> rover)  6E400002-...
// TX (notify, rover -> central) 6E400003-...
//
// Différences majeures avec firmware_c_ble/src/ble.c (lessons apprises du
// debug wd=1, voir CONNEXION_BLE.md) :
//  1. pico_cyw43_arch_none (threadsafe_background) : btstack tourne dans son
//     propre contexte IRQ du SDK ; le main n'appelle jamais cyw43_arch_poll().
//  2. Advertising ré-armé à CHAQUE déconnexion (dans le handler btstack, dans
//     le contexte btstack) : le firmware_c_ble le réarmait seulement au
//     HCI_STATE_WORKING, et l'adv restait mort ~8 min après une chute.
//  3. AUCUNE demande de mise à jour des paramètres de connexion (le 16:16
//     demandait 24-40/timeout 10 s 5 s après la connexion ; le lien tombait
//     pile 10 s après la mise à jour appliquée -> status=8 à ~14 s du central).
//  4. Aucun printf dans les handlers btstack (contexte IRQ) : tout passe par
//     l'anneau d'événements, le main imprime.
//  5. Budget de notifications par CAN_SEND_NOW (borne le temps passé en IRQ).
#include "config.h"
#include "ble_link.h"
#include "ble_frag.h"

#include <stdio.h>
#include <string.h>

#include "pico.h"

#include "btstack.h"
#include "ble/gatt-service/nordic_spp_service_server.h"
#include "ble_nus.h"        // généré au build (compile_gatt.py, src/ble_nus.gatt)

#if ATT_REQUEST_BUFFER_SIZE < BLE_ATT_MTU_MAX
#error "ATT_REQUEST_BUFFER_SIZE (btstack_config.h) < BLE_ATT_MTU_MAX (config.h)"
#endif

// ---- état (volatile : partagé main / contexte btstack) ----
static volatile bool         ble_con_ok = false;
static volatile bool         notify_on = false;
static volatile bool         drop_req = false;
static volatile bool         can_send_pending = false;
static hci_con_handle_t      ble_con = HCI_CON_HANDLE_INVALID;   // ctx btstack
static hci_con_handle_t volatile ble_con_pub = HCI_CON_HANDLE_INVALID;
static uint16_t              ble_mtu = ATT_DEFAULT_MTU;

// ---- file TX (producteur : main ; consommateur : pump ctx btstack) ----
static char ble_tx[BLE_TX_FIFO_N][BLE_TX_LINE_MAX];
static volatile int tx_head = 0, tx_tail = 0;   // SPSC : head=main, tail=btstack
static size_t tx_off = 0;                        // ctx btstack seul

// ---- lignes RX (producteur : ctx btstack ; consommateur : main) ----
static char   rx_lines[BLE_RX_RING_N][BLE_TX_LINE_MAX];
static volatile int rx_head = 0, rx_tail = 0;
static char   rx_acc[256];      // accumulateur (ctx btstack seul)
static size_t rx_len = 0;

// ---- événements (producteur : ctx btstack ; consommateur : main) ----
typedef struct { uint8_t ev; uint32_t a, b; } ev_t;
static ev_t ev_q[16];
static volatile int ev_head = 0, ev_tail = 0;

static void ev_push(uint8_t ev, uint32_t a, uint32_t b) {
    int next = (ev_head + 1) % 16;
    if (next == ev_tail) return;            // plein : on perd l'événement
    ev_q[ev_head].ev = ev; ev_q[ev_head].a = a; ev_q[ev_head].b = b;
    __compiler_memory_barrier();
    ev_head = next;
}

// ---- Advertisement : flags + nom (0x0B corrigé : longueur = octets qui suivent) ----
static const uint8_t adv_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x0B, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'A','s','t','r','a','R','o','v','e','r'
};
static const uint8_t scan_rsp_data[] = {
    0x11, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,
    0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,
    0x93,0xF3,0xA3,0xB5,0x01,0x00,0x40,0x6E
};
_Static_assert(sizeof(adv_data) <= 31, "adv > 31 o");
_Static_assert(sizeof(scan_rsp_data) <= 31, "scan rsp > 31 o");

static void adv_start(void) {
    static bd_addr_t zero_addr = {0};
    gap_advertisements_set_params(0x0030, 0x0030, 0, 0, zero_addr, 0x07, 0x00);
    gap_advertisements_set_data(sizeof(adv_data), (uint8_t *)adv_data);
    gap_scan_response_set_data(sizeof(scan_rsp_data), (uint8_t *)scan_rsp_data);
    gap_advertisements_enable(1);
}

// ---- pump TX : contexte btstack (CAN_SEND_NOW). Budget borné. ----
#define TX_BUDGET_NOTIF 4

static btstack_context_callback_registration_t can_send_reg_ref = {
    .callback = NULL };   // initialisé dans ble_link_init (ci-dessous)

static void ble_tx_pump(void) {
    int budget = TX_BUDGET_NOTIF;
    size_t mtu = att_server_get_mtu(ble_con);
    if (mtu < ATT_DEFAULT_MTU) mtu = ATT_DEFAULT_MTU;
    while (tx_tail != tx_head && budget > 0) {
        const char *s = ble_tx[tx_tail];
        ble_frag_t f;
        ble_frag_begin(&f, s, strlen(s), mtu);
        f.off = tx_off;
        const char *p = NULL;
        size_t n = 0;
        while (ble_frag_next(&f, &p, &n)) {
            if (nordic_spp_service_server_send(ble_con, (const uint8_t *)p, (uint16_t)n) != 0) {
                tx_off = f.off - n;     // ce morceau n'est pas parti : rejoué
                return;
            }
            tx_off = f.off;
            if (--budget == 0 && f.off < f.len) break;   // limite IRQ atteinte
        }
        if (f.off >= f.len) {            // ligne entière envoyée
            tx_tail = (tx_tail + 1) % BLE_TX_FIFO_N;
            tx_off = 0;
        }
        if (budget == 0) break;
    }
    if (tx_tail != tx_head) {             // encore des données -> re-demander
        can_send_pending = true;
        nordic_spp_service_server_request_can_send_now(&can_send_reg_ref, ble_con);
    }
}

static void on_can_send_now(void *context) {
    (void)context;
    can_send_pending = false;
    ble_tx_pump();
}

// ---- timer btstack 10 ms : drop demandé + relance du pump ----
static btstack_timer_source_t tick_timer;

static void on_tick(btstack_timer_source_t *ts) {
    btstack_run_loop_set_timer(ts, 10);
    btstack_run_loop_add_timer(ts);
    if (drop_req && ble_con_ok) {
        drop_req = false;
        gap_disconnect(ble_con);
        return;
    }
    if (ble_con_ok && notify_on && tx_tail != tx_head && !can_send_pending) {
        can_send_pending = true;
        nordic_spp_service_server_request_can_send_now(&can_send_reg_ref, ble_con);
    }
}

// ---- handler paquet btstack (contexte btstack) ----
static void ble_packet_handler(uint8_t packet_type, uint16_t channel,
                               uint8_t *packet, uint16_t size) {
    (void)channel; (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;
    switch (hci_event_packet_get_type(packet)) {
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE) {
                ble_con = gap_subevent_le_connection_complete_get_connection_handle(packet);
                ble_con_pub = ble_con;
                ble_con_ok = true;
                notify_on = false;
                ble_mtu = ATT_DEFAULT_MTU;
                rx_len = 0;
                ev_push(BLE_EV_CONN, ble_con, 0);
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (hci_event_disconnection_complete_get_connection_handle(packet) == ble_con) {
                ev_push(BLE_EV_DISC,
                        hci_event_disconnection_complete_get_reason(packet), 0);
                ble_con = HCI_CON_HANDLE_INVALID;
                ble_con_pub = HCI_CON_HANDLE_INVALID;
                ble_con_ok = false;
                notify_on = false;
                can_send_pending = false;
                tx_head = tx_tail = 0;      // vide la file TX (données périmées)
                tx_off = 0;
                adv_start();                // ré-arme : prêt pour un nouveau central
            }
            break;
        case HCI_EVENT_LE_META:
            if (hci_event_le_meta_get_subevent_code(packet) ==
                HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE) {
                // pas de demande de mise à jour de notre côté : rien à faire
            }
            break;
        case ATT_EVENT_MTU_EXCHANGE_COMPLETE:
            ble_mtu = att_event_mtu_exchange_complete_get_MTU(packet);
            ev_push(BLE_EV_MTU, ble_mtu, 0);
            break;
        default:
            break;
    }
}

// ---- handler NUS (données RX + CCCD), contexte btstack ----
static void nus_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    if (packet_type == RFCOMM_DATA_PACKET) {
        ble_con = (hci_con_handle_t)channel;
        for (uint16_t i = 0; i < size; i++) {
            char c = (char)packet[i];
            if (c == '\r') continue;
            if (c == '\n') {
                if (rx_len >= sizeof(rx_acc)) rx_len = 0;   // ligne aberrante
                rx_acc[rx_len] = 0;
                int next = (rx_head + 1) % BLE_RX_RING_N;
                if (next != rx_tail && rx_len) {            // anneau plein : drop
                    memcpy(rx_lines[rx_head], rx_acc, rx_len + 1);
                    __compiler_memory_barrier();
                    rx_head = next;
                }
                rx_len = 0;
            } else if (rx_len < sizeof(rx_acc) - 1) {
                rx_acc[rx_len++] = c;
            } else {
                rx_len = 0;
            }
        }
        return;
    }
    if (packet_type == HCI_EVENT_PACKET &&
        hci_event_packet_get_type(packet) == HCI_EVENT_GATTSERVICE_META) {
        switch (hci_event_gattservice_meta_get_subevent_code(packet)) {
            case GATTSERVICE_SUBEVENT_SPP_SERVICE_CONNECTED:
                notify_on = true;
                ev_push(BLE_EV_CCCD_ON, 0, 0);
                break;
            case GATTSERVICE_SUBEVENT_SPP_SERVICE_DISCONNECTED:
                notify_on = false;
                ev_push(BLE_EV_CCCD_OFF, 0, 0);
                break;
            default:
                break;
        }
    }
}

// ================= API appelée depuis la boucle principale =================

void ble_link_init(void) {
    l2cap_init();
    l2cap_set_max_le_mtu(BLE_ATT_MTU_MAX);
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);

    le_connection_parameter_range_t range;
    range.le_conn_interval_min = 6;         // 7,5 ms : accepte ce que le central veut
    range.le_conn_interval_max = 3200;
    range.le_conn_latency_min = 0;
    range.le_conn_latency_max = 500;
    range.le_supervision_timeout_min = 10;  // 100 ms
    range.le_supervision_timeout_max = 3200; // 32 s
    gap_set_connection_parameter_range(&range);

    att_server_init(profile_data, NULL, NULL);   // base GATT générée (ble_nus.h)
    nordic_spp_service_server_init(nus_handler);

    adv_start();

    static btstack_packet_callback_registration_t hci_event_reg;
    hci_event_reg.callback = &ble_packet_handler;
    hci_add_event_handler(&hci_event_reg);
    att_server_register_packet_handler(&ble_packet_handler);

    can_send_reg_ref.callback = &on_can_send_now;
    btstack_run_loop_set_timer_handler(&tick_timer, on_tick);
    btstack_run_loop_set_timer(&tick_timer, 10);
    btstack_run_loop_add_timer(&tick_timer);

    hci_power_control(HCI_POWER_ON);
}

bool ble_link_connected(void) { return ble_con_pub != HCI_CON_HANDLE_INVALID; }
bool ble_link_notify_on(void) { return notify_on; }

void ble_send_line(const char *s) {
    int next = (tx_head + 1) % BLE_TX_FIFO_N;
    if (next == tx_tail) return;            // file pleine : ligne perdue
    strncpy(ble_tx[tx_head], s, BLE_TX_LINE_MAX - 1);
    ble_tx[tx_head][BLE_TX_LINE_MAX - 1] = 0;
    __compiler_memory_barrier();
    tx_head = next;
}

// Places libres dans la file TX (0..BLE_TX_FIFO_N-1 ; une case reste toujours
// vide pour distinguer plein/vide en SPSC). Sert a sauter une emission
// periodique (telemetrie 'tl') quand la file est presque pleine, sans bloquer.
int ble_link_tx_free(void) {
    int used = tx_head - tx_tail;
    if (used < 0) used += BLE_TX_FIFO_N;
    return BLE_TX_FIFO_N - 1 - used;
}

int ble_link_pop_line(char *dst, size_t n) {
    if (rx_tail == rx_head) return 0;
    strncpy(dst, rx_lines[rx_tail], n - 1);
    dst[n - 1] = 0;
    __compiler_memory_barrier();
    rx_tail = (rx_tail + 1) % BLE_RX_RING_N;
    return 1;
}

int ble_link_pop_event(ble_event_t *ev, uint32_t *a, uint32_t *b) {
    if (ev_tail == ev_head) return 0;
    *ev = (ble_event_t)ev_q[ev_tail].ev;
    *a = ev_q[ev_tail].a;
    *b = ev_q[ev_tail].b;
    __compiler_memory_barrier();
    ev_tail = (ev_tail + 1) % 16;
    return 1;
}

void ble_link_request_disconnect(void) { drop_req = true; }
