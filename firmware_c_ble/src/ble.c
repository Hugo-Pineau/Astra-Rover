// ble.c — canal BLE principal du rover : Nordic UART Service (NUS) sur le CYW43.
//
// VARIANTE firmware_c_ble (lien PC -> Tailscale -> telephone -> BLE -> rover) :
// ce fichier differe de firmware_c/src/ble.c par 5 points, tous orientes debit :
//   1. ATT MTU 247 (244 o utiles/notification) : btstack_config.h
//      (ATT_REQUEST_BUFFER_SIZE 247) borne att_connection.max_mtu, et
//      ble_init() pose l2cap_set_max_le_mtu(BLE_ATT_MTU_MAX) pour que le PDU ATT
//      de 247 octets ne soit jamais tronque par L2CAP. Un central qui demande
//      247 (Android : requestMtu(247)) obtient 247 ; un central qui reste a 23
//      (iOS sans negociation) garde 20 o/notification, comme avant.
//   2. Fragmentation TX = min(MTU, 247) - 3 par ble_frag.c (20 o a MTU 23,
//      244 o a MTU 247) au lieu d'un chunk calcule a la main a chaque tour.
//   3. Connection interval court (7,5-15 ms, BLE_CONN_INTERVAL_* de config.h)
//      DEMANDE au master des la connexion (gap_update_connection_parameters) ;
//      la plage acceptee est posee explicitement (le rover est esclave... donc
//      accepte ce que le telephone propose : 6..3200 x 1,25 ms).
//   4. Rate-limit : les lignes RX partent par net_handle_line_remote(SRC_BLE) et
//      non plus cmd_handle_line -> MEME porte que TCP/TLS (40 cmd/s, ring BLE
//      dedie, "stop" toujours exempte).
//   5. File TX 8 x 256 o (au lieu de 8 x 160) : une ligne longue ("status",
//      "scan", "log") tient dans une seule notification de 244 o.
//
//  Service  6E400001-B5A3-F393-E0A9-E50E24DCCA9E
//  RX (write, PC->Pico)  6E400002-B5A3-F393-E0A9-E50E24DCCA9E
//  TX (notify, Pico->PC) 6E400003-B5A3-F393-E0A9-E50E24DCCA9E
//  Nom d'annonce : "AstraRover"
//
// Les lignes recues sur RX (terminees par '\n') passent par le MEME parser que le
// TCP : net_handle_line_remote(line, SRC_BLE) -> cmd_handle_line() dans net.c.
// Les reponses partent en notify TX.
// Auth applicative OBLIGATOIRE aussi sur BLE ("auth <token>" en 1re ligne, meme regle
// que TCP : le canal est sniffable a proximite) -> gere par le parser commun, avec
// req_drop[SRC_BLE] traite ici (deconnexion apres flush de "err auth").
// OTA refusee par BLE ("err no_ota_bt", net.c) : le binaire passe par TCP/TLS.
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
#include "hardware/watchdog.h"

#include "btstack.h"
#include "ble/gatt-service/nordic_spp_service_server.h"
#include "ble_nus.h"        // genere au build par compile_gatt.py depuis src/ble_nus.gatt

#include "ble_frag.h"       // chunk = min(MTU, 247) - 3 (teste en host)
#include "net.h"
#include "ota.h"
#include "motors.h"
#include "sensors.h"    // scan_stop_all_silent

// Garde-fou de compilation : le plafond ATT de btstack (btstack_config.h, lu par
// att_server.c) doit etre au moins le MTU vise (config.h). Si quelqu'un baisse
// l'un sans l'autre, on le voit AU BUILD et pas au debit sur le terrain.
#if ATT_REQUEST_BUFFER_SIZE < BLE_ATT_MTU_MAX
#error "ATT_REQUEST_BUFFER_SIZE (btstack_config.h) < BLE_ATT_MTU_MAX (config.h) : MTU 247 impossible"
#endif
#if ATT_DEFAULT_MTU != 23
#error "ATT_DEFAULT_MTU inattendu : verifier la version de btstack (pico-sdk)"
#endif

#define BLE_ADV_NAME "AstraRover"

static hci_con_handle_t ble_con = HCI_CON_HANDLE_INVALID;
static btstack_timer_source_t param_timer;          // update de params DIFFERE (anti-collision 0x23)
static hci_con_handle_t param_handle = HCI_CON_HANDLE_INVALID;
static int ble_notify_on = 0;                       // CCCD TX enable par le central
static uint16_t ble_mtu_cur = ATT_DEFAULT_MTU;      // MTU ATT negocie (23 tant que pas d'echange)
static btstack_packet_callback_registration_t hci_event_reg;
static btstack_context_callback_registration_t can_send_reg;
static int can_send_pending = 0;                    // une requete CAN_SEND_NOW en vol
static uint32_t cs_t0 = 0;                          // garde-fou : CAN_SEND_NOW perdu
static int drop_pending = 0;                        // auth KO : deconnexion apres flush
static uint32_t drop_t0 = 0;

// fifo TX BLE_TX_FIFO_N x BLE_TX_LINE_MAX (config.h) ; chaque entree est envoyee en
// 1..n notifications de ble_frag_chunk(MTU) octets max (244 a MTU 247).
static char ble_tx[BLE_TX_FIFO_N][BLE_TX_LINE_MAX];
static int tx_head = 0, tx_tail = 0;
static size_t tx_off = 0;   // offset d'envoi dans l'entree courante (reprise apres echec)

// buffer RX lignes (terminees par '\n')
static char ble_rx[256];
static size_t ble_rxlen = 0;

void ble_send_line(const char *s) {
    int next = (tx_head + 1) % BLE_TX_FIFO_N;
    if (next != tx_tail) {
        strncpy(ble_tx[tx_head], s, BLE_TX_LINE_MAX - 1);
        ble_tx[tx_head][BLE_TX_LINE_MAX - 1] = 0;
        tx_head = next;
    }
}

int ble_is_connected(void) {
    return ble_con != HCI_CON_HANDLE_INVALID;
}

uint16_t ble_mtu(void) {
    return ble_con == HCI_CON_HANDLE_INVALID ? 0 : ble_mtu_cur;
}

// Envoie les lignes en attente vers TX (notify). Appele UNIQUEMENT depuis le
// handler btstack (ATT_EVENT_CAN_SEND_NOW), jamais en busy-wait.
// Fragmentation : ble_frag_chunk(MTU) -> 244 octets a MTU 247, 20 a MTU 23.
// tx_off memorise le morceau rejoue si btstack n'a plus de buffer HCI.
static void ble_tx_pump(void) {
    if (ble_con == HCI_CON_HANDLE_INVALID || !ble_notify_on) return;
    size_t mtu = att_server_get_mtu(ble_con);
    if (mtu < ATT_DEFAULT_MTU) mtu = ATT_DEFAULT_MTU;      // 23 mini (spec)
    // BUDGET : ce handler tourne DANS hci_transport_cyw43_process() (boucle
    // do/while(has_work) du SDK) et chaque send = une ecriture SPI reentrante.
    // Sans budget, une file pleine peut entretenir cette boucle tres longtemps
    // -> core0 fige dans cyw43_arch_poll() -> reset watchdog.
    int budget = BLE_TX_FIFO_N * 4;
    while (tx_tail != tx_head && budget-- > 0) {
        watchdog_update();
        const char *s = ble_tx[tx_tail];
        ble_frag_t f;
        ble_frag_begin(&f, s, strlen(s), mtu);              // chunk = min(mtu,247) - 3
        f.off = tx_off;                                     // reprise apres ERR (si <= len)
        const char *p = NULL;
        size_t n = 0;
        while (ble_frag_next(&f, &p, &n)) {
            // marqueur diag : localise le gel eventuel dans le chemin TX HCI
            printf("txS> %u\n", (unsigned)n);
            int snd = nordic_spp_service_server_send(ble_con, (const uint8_t *)p, (uint16_t)n);
            printf("txS< %d\n", snd);
            if (snd != 0) {
                tx_off = f.off - n;    // ce morceau n'est pas parti : on le rejouera
                return;
            }
            tx_off = f.off;
        }
        tx_tail = (tx_tail + 1) % BLE_TX_FIFO_N;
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
                // MEME porte que TCP/TLS (rate-limit 40 cmd/s, "stop" exempte)
                if (ble_rxlen) net_handle_line_remote(ble_rx, SRC_BLE);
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

// Advertisement : flags (LE general discoverable, BR/EDR non supporte) + nom complet.
// ATTENTION : le 1er octet d'une structure AD = nb d'octets QUI SUIVENT (type inclus).
// "AstraRover" = 10 caracteres -> 1 (type 0x09) + 10 = 11 = 0x0B. Un 0x0C faisait lire
// 1 octet hors du tableau : structure malformee, le nom n'etait jamais decode par les
// scanners (le paquet partait, mais sans nom exploitable).
static const uint8_t adv_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x0B, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'A','s','t','r','a','R','o','v','e','r'
};

// Scan response : UUID 128 bits du service NUS 6E400001-B5A3-F393-E0A9-E50E24DCCA9E
// (petit-boutiste) pour les scanners qui filtrent par service.
static const uint8_t scan_rsp_data[] = {
    0x11, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,
    0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,
    0x93,0xF3,0xA3,0xB5,0x01,0x00,0x40,0x6E
};
_Static_assert(sizeof(adv_data) <= 31, "paquet adv > 31 octets : tronque/refuse par le controleur");
_Static_assert(sizeof(scan_rsp_data) <= 31, "scan response > 31 octets");

// Update des params de connexion DIFFERE de 5 s apres la connexion : une
// demande immediate entre en collision (status 0x23 = procedure deja en cours,
// typiquement initignee par Android juste apres le connect).
static void param_update(btstack_timer_source_t *ts) {
    (void)ts;
    if (param_handle == HCI_CON_HANDLE_INVALID) return;
    // intervalle 30-50 ms, latence 0, supervision timeout 10 s
    int err = gap_request_connection_parameter_update(param_handle, 24, 40, 0, 1000);
    printf("BLE: demande params differee err=%d\n", err);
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
                bd_addr_t a, no;
                gap_local_bd_addr(a);
                memset(no, 0, sizeof(no));
                gap_advertisements_set_params(0x0030, 0x0030, 0, 0, no, 0x07, 0x00);
                gap_advertisements_set_data(sizeof(adv_data), (uint8_t *)adv_data);
                gap_scan_response_set_data(sizeof(scan_rsp_data), (uint8_t *)scan_rsp_data);
                gap_advertisements_enable(1);
                printf("BLE: HCI working, advertising \"%s\" addr=%s\n",
                       BLE_ADV_NAME, bd_addr_to_str(a));
            }
            break;
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE) {
                ble_con = gap_subevent_le_connection_complete_get_connection_handle(packet);
                ble_mtu_cur = ATT_DEFAULT_MTU;      // 23 jusqu'a ATT_EXCHANGE_MTU_REQUEST
                ble_rxlen = 0;
                tx_head = tx_tail = 0;
                tx_off = 0;
                can_send_pending = 0;
                net_ble_reset();               // auth BLE retombe a 0
                // (3) connection interval court : demande DIFFEREE (timer 5 s) pour
                // eviter la collision de procedures (status 0x23) avec l'init Android.
                param_handle = ble_con;
                btstack_run_loop_set_timer_handler(&param_timer, param_update);
                btstack_run_loop_set_timer(&param_timer, 5000);
                btstack_run_loop_add_timer(&param_timer);
                ble_send_line("hello\n");      // le client doit repondre "auth <ROVER_TOKEN>"
                printf("BLE: connecte con=0x%04x (interval demande %u-%u x1.25ms)\n",
                       (unsigned)ble_con, (unsigned)BLE_CONN_INTERVAL_MIN,
                       (unsigned)BLE_CONN_INTERVAL_MAX);
            }
            break;
        case HCI_EVENT_LE_META:
            if (hci_event_le_meta_get_subevent_code(packet) ==
                HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE) {
                // interval effectif (unite 1,25 ms) : 7,5 ms = 6 ; 15 ms = 12 ; 30 ms = 24
                uint8_t st = hci_subevent_le_connection_update_complete_get_status(packet);
                if (st == ERROR_CODE_SUCCESS) {
                    uint16_t itv = hci_subevent_le_connection_update_complete_get_conn_interval(packet);
                    uint32_t us100 = (uint32_t)itv * 125u;    // 1,25 ms en centiemes de ms
                    printf("BLE: interval effectif %lu.%02lu ms (latency %u, timeout %u ms)\n",
                           (unsigned long)(us100 / 100u), (unsigned long)(us100 % 100u),
                           (unsigned)hci_subevent_le_connection_update_complete_get_conn_latency(packet),
                           (unsigned)(10u * hci_subevent_le_connection_update_complete_get_supervision_timeout(packet)));
                } else {
                    printf("BLE: connection update refuse (status 0x%02x) -> interval du central\n",
                           (unsigned)st);
                }
            }
            break;
        case ATT_EVENT_MTU_EXCHANGE_COMPLETE: {
            // (1) MTU negocie : 247 si le central a demande >= 247 (plafond pose par
            // ATT_REQUEST_BUFFER_SIZE dans btstack_config.h).
            ble_mtu_cur = att_event_mtu_exchange_complete_get_MTU(packet);
            printf("BLE: MTU negocie = %u -> notifications de %u o utiles\n",
                   (unsigned)ble_mtu_cur,
                   (unsigned)ble_frag_chunk(ble_mtu_cur > BLE_ATT_MTU_MAX ? BLE_ATT_MTU_MAX
                                                                         : ble_mtu_cur));
            break;
        }
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (ble_con != HCI_CON_HANDLE_INVALID &&
                hci_event_disconnection_complete_get_connection_handle(packet) == ble_con) {
                ble_con = HCI_CON_HANDLE_INVALID;
                ble_notify_on = 0;
                ble_mtu_cur = ATT_DEFAULT_MTU;
                ble_rxlen = 0;
                tx_head = tx_tail = 0;
                tx_off = 0;
                can_send_pending = 0;
                drop_pending = 0;
                param_handle = HCI_CON_HANDLE_INVALID;
                btstack_run_loop_remove_timer(&param_timer);
                net_ble_reset();
                if (!net_any_client()) {        // plus aucun client (TCP ni BLE)
                    scan_stop_all_silent();     // pas de scan fantome sans client
                    moteurs_stop();             // plus aucun client -> moteurs a 0
                }
                printf("BLE: deconnecte raison=0x%02x\n",
                       (unsigned)hci_event_disconnection_complete_get_reason(packet));
            }
            break;
        case ATT_EVENT_CAN_SEND_NOW:
            can_send_pending = 0;
            ble_tx_pump();
            break;
        case HCI_EVENT_COMMAND_COMPLETE: {
            // trace des commandes LE (OGF 0x08) : status 0x00 = acceptee par le
            // controleur. Sans ce log, "advertising" ne prouve pas l'emission.
            uint16_t op = hci_event_command_complete_get_command_opcode(packet);
            if ((op >> 10) == 0x08) {
                printf("BLE: HCI cmd 0x%04x status 0x%02x\n", (unsigned)op,
                       (unsigned)hci_event_command_complete_get_return_parameters(packet)[0]);
            }
            break;
        }
        default:
            break;
    }
}

void ble_init(void) {
    l2cap_init();
    // (1) MTU : L2CAP doit pouvoir porter un PDU ATT de 247 octets (ATT 247 +
    // en-tete L2CAP 4). Cote att_server, le plafond vient de btstack_config.h
    // (ATT_REQUEST_BUFFER_SIZE 247) ; ici on borne aussi le MTU L2CAP annonce.
    l2cap_set_max_le_mtu(BLE_ATT_MTU_MAX);
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT); // Just Works si un central insiste

    // (3) plage de connection interval ACCEPTEE par le rover (esclave) : on ouvre
    // volontairement le minimum BLE 4.2 (6 x 1,25 ms = 7,5 ms) pour qu'un
    // telephone qui demande court ne soit pas refuse par btstack.
    le_connection_parameter_range_t range;
    range.le_conn_interval_min = BLE_CONN_INTERVAL_MIN;      // 7,5 ms
    range.le_conn_interval_max = 3200;                       // 4 s (borne btstack)
    range.le_conn_latency_min = 0;
    range.le_conn_latency_max = 500;
    range.le_supervision_timeout_min = 10;                   // 100 ms
    range.le_supervision_timeout_max = 3200;                 // 32 s
    gap_set_connection_parameter_range(&range);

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
    gap_scan_response_set_data(sizeof(scan_rsp_data), (uint8_t *)scan_rsp_data);
    gap_advertisements_enable(1);

    hci_event_reg.callback = &ble_packet_handler;
    hci_add_event_handler(&hci_event_reg);
    att_server_register_packet_handler(&ble_packet_handler);

    hci_power_control(HCI_POWER_ON);   // demarre le BT du CYW43 (partage avec le WiFi)
    printf("BLE: NUS init, annonce \"%s\" (6E400001-B5A3-F393-E0A9-E50E24DCCA9E) MTU cible %u\n",
           BLE_ADV_NAME, (unsigned)BLE_ATT_MTU_MAX);
}

// A rappeler apres un wifi_hard_recover() : cyw43_arch_deinit() -> btstack_cyw43_deinit()
// fait hci_power_control(HCI_POWER_OFF) + hci_close() (handlers et etat perdus, firmware
// BT du CYW43 efface par le pulse WL_REG_ON), puis cyw43_arch_init() re-init btstack SANS
// re-poser nos parametres. Sans cet appel, l'advertising est mort definitivement alors
// que le WiFi/AP revit normalement.
void ble_reinit(void) {
    ble_con = HCI_CON_HANDLE_INVALID;
    ble_notify_on = 0;
    ble_mtu_cur = ATT_DEFAULT_MTU;
    ble_rxlen = 0;
    tx_head = tx_tail = 0;
    tx_off = 0;
    can_send_pending = 0;
    drop_pending = 0;
    drop_t0 = 0;
    net_ble_reset();          // l'auth BLE retombe a 0
    ble_init();               // re-pose l2cap/sm/att/NUS + adv + handler + power ON
    printf("BLE: reinit apres hard recover CYW43\n");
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
        cs_t0 = time_us_32();
        nordic_spp_service_server_request_can_send_now(&can_send_reg, ble_con);
    }
    // garde-fou : CAN_SEND_NOW perdu => TX morte sans reset (lien muet).
    // On re-arme au bout de 5 s au lieu de rester bloque a vie.
    if (can_send_pending && (int32_t)(time_us_32() - cs_t0) > 5000000) {
        printf("BLE: CAN_SEND_NOW perdu -> re-armement\n");
        can_send_pending = 0;
    }
    // watchdog 60 s : l'adv ne peut etre vivant que si btstack est WORKING
    {
        static uint32_t last_chk = 0;
        uint32_t now = time_us_32();
        if ((int32_t)(now - last_chk) > 60000000) {
            last_chk = now;
            if (hci_get_state() != HCI_STATE_WORKING)
                printf("BLE: DOWN (hci_state=%d)\n", (int)hci_get_state());
        }
    }
}

#endif // ROVER_BLE
