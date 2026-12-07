<<<<<<< HEAD
// btstack_config.h â€” config BTstack pour le rover (Pico W / CYW43, BLE peripheral uniquement).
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
=======
// btstack_config.h â€” config BTstack pour le rover (Pico W / CYW43, BLE peripheral uniquement).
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
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
