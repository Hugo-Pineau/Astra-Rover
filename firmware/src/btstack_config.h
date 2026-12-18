// btstack_config.h — config BTstack pour le rover (Pico W / CYW43, BLE peripheral uniquement).
// Lu par btstack.h (#include "btstack_config.h") ; place dans src/ (include path de rover_fw).
#ifndef _ROVER_BTSTACK_CONFIG_H
#define _ROVER_BTSTACK_CONFIG_H

#define ENABLE_LE_PERIPHERAL
#define ENABLE_LOG_ERROR
#define ENABLE_PRINTF_HEXDUMP  // requis par hci_dump_embedded_stdout (lie par pico_btstack_cyw43)
#define HAVE_MALLOC          // att_db alloue son stockage dynamique via malloc (tas pico)
#define NVM_NUM_DEVICE_DB_ENTRIES 4   // entrees bonding (TLV flash, 2 secteurs 0x1F1000..0x1F2FFF
                                       // via PICO_FLASH_BANK_STORAGE_OFFSET=0x1F1000, cf CMakeLists.txt)

// requis par pico_btstack_hci_transport_cyw43 (CYW43_PACKET_HEADER_SIZE = 4)
#define HCI_OUTGOING_PRE_BUFFER_SIZE 4
#define HCI_ACL_PAYLOAD_SIZE (1021 + 4)
#define HCI_ACL_CHUNK_SIZE_ALIGNMENT 4

// ---- ATT MTU 247 (244 octets utiles par notification) — variante BLE ----
// btstack 1.6.2 (pico-sdk) n'expose AUCUNE macro ATT_DEFAULT_MTU configurable :
// `#define ATT_DEFAULT_MTU 23` est en dur dans bluetooth.h (l.745) et ecraserait
// une definition ici. Le seul levier officiel est ATT_REQUEST_BUFFER_SIZE
// (hci.h l.479 : `#ifndef ATT_REQUEST_BUFFER_SIZE`), utilise par att_server.c
// pour borner att_connection.max_mtu :
//     max_mtu = min(l2cap_max_le_mtu(), ATT_REQUEST_BUFFER_SIZE)
//     reponse a ATT_EXCHANGE_MTU_REQUEST = min(mtu_client, max_mtu)
// -> avec 247, un central qui demande 247 (Android : requestMtu(247)) obtient
//    exactement 247 ; en dessous (23 par defaut, iOS non negocie) on garde son
//    MTU et ble_tx_pump fragmente a mtu-3 (20 o).
// L2CAP est deja dimensionne : HCI_ACL_PAYLOAD_SIZE = 1021 -> l2cap_max_le_mtu()
// = 1017, donc PAS de troncature L2CAP des PDU de 247 octets.
// A garder en phase avec BLE_ATT_MTU_MAX (config.h).
#define ATT_REQUEST_BUFFER_SIZE 247

// pools host (1 seule connexion BLE prevue)
#define MAX_NR_HCI_CONNECTIONS 1
#define MAX_NR_L2CAP_CHANNELS  3
#define MAX_NR_L2CAP_SERVICES  3
#define MAX_NR_SM_LOOKUP_ENTRIES 3
#define MAX_NR_WHITELIST_ENTRIES 1
#define MAX_NR_LE_DEVICE_DB_ENTRIES 4
#define MAX_NR_ATT_SERVERS 1
#define MAX_NR_GATT_CLIENTS 0
#define MAX_NR_CONTROLLER_ACL_BUFFERS 3
#define MAX_NR_CONTROLLER_SCO_PACKETS 0

#endif
