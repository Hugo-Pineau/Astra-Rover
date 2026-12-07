<<<<<<< HEAD
// mdns_svc.c â€” responder mDNS (lwIP 2.2 : API mdns_resp_*, l'ancien mdns_init()
// n'existe plus dans cette version de lwIP).
//
// Annonce :
//   hostname  : astra-rover  -> astra-rover.local
//   service   : "Astra Rover"._rover._tcp.local port 4242
//
// Contraintes NO_SYS=1 respectÃ©es : mdns_resp_init() ne fait que udp_new/bind/recv
// (pas d'envoi bloquant) ; les probes/annonces passent par sys_timeout, executes
// par sys_check_timeouts() appele depuis cyw43_arch_poll() (lwip_nosys.c).
#include "config.h"
#include "mdns_svc.h"

#include "lwip/netif.h"
#include "lwip/apps/mdns.h"

#define MDNS_HOSTNAME   "astra-rover"
#define MDNS_SVC_NAME   "Astra Rover"
#define MDNS_SVC_TYPE   "_rover._tcp"

static int mdns_on = 0;   // 1 = netif enregistre aupres du responder

static void mdns_add_all(void) {
    if (!netif_default) return;
    netif_set_hostname(netif_default, MDNS_HOSTNAME);   // LWIP_NETIF_HOSTNAME=1
    if (mdns_resp_add_netif(netif_default, MDNS_HOSTNAME) != ERR_OK) {
        printf("mDNS: add_netif KO\n");
        return;
    }
    s8_t slot = mdns_resp_add_service(netif_default, MDNS_SVC_NAME, MDNS_SVC_TYPE,
                                      DNSSD_PROTO_UDP, TCP_PORT, NULL, NULL);
    if (slot < 0) {
        printf("mDNS: add_service KO\n");
        mdns_resp_remove_netif(netif_default);
        return;
    }
    mdns_on = 1;
    printf("mDNS: %s.local + %s port %d (slot %d)\n",
           MDNS_HOSTNAME, MDNS_SVC_TYPE, TCP_PORT, (int)slot);
}

void mdns_svc_start(void) {
    if (mdns_on || !netif_default) return;
    mdns_resp_init();        // pcb UDP 5353 + bind + recv (une seule fois)
    mdns_add_all();
}

void mdns_svc_restart(void) {
    if (!mdns_on || !netif_default) return;
    // le pcb UDP de mdns_pcb persiste apres cyw43_arch_deinit : on ne rapelle PAS
    // mdns_resp_init (sinon double bind 5353). remove_netif quitte le groupe IGMP,
    // add_netif le rejoint a nouveau et relance le probe/announce.
    mdns_resp_remove_netif(netif_default);
    mdns_on = 0;
    mdns_add_all();
}
=======
// mdns_svc.c â€” responder mDNS (lwIP 2.2 : API mdns_resp_*, l'ancien mdns_init()
// n'existe plus dans cette version de lwIP).
//
// Annonce :
//   hostname  : astra-rover  -> astra-rover.local
//   service   : "Astra Rover"._rover._tcp.local port 4242
//
// Contraintes NO_SYS=1 respectÃ©es : mdns_resp_init() ne fait que udp_new/bind/recv
// (pas d'envoi bloquant) ; les probes/annonces passent par sys_timeout, executes
// par sys_check_timeouts() appele depuis cyw43_arch_poll() (lwip_nosys.c).
#include "config.h"
#include "mdns_svc.h"

#include "lwip/netif.h"
#include "lwip/apps/mdns.h"

#define MDNS_HOSTNAME   "astra-rover"
#define MDNS_SVC_NAME   "Astra Rover"
#define MDNS_SVC_TYPE   "_rover._tcp"

static int mdns_on = 0;   // 1 = netif enregistre aupres du responder

static void mdns_add_all(void) {
    if (!netif_default) return;
    netif_set_hostname(netif_default, MDNS_HOSTNAME);   // LWIP_NETIF_HOSTNAME=1
    if (mdns_resp_add_netif(netif_default, MDNS_HOSTNAME) != ERR_OK) {
        printf("mDNS: add_netif KO\n");
        return;
    }
    s8_t slot = mdns_resp_add_service(netif_default, MDNS_SVC_NAME, MDNS_SVC_TYPE,
                                      DNSSD_PROTO_UDP, TCP_PORT, NULL, NULL);
    if (slot < 0) {
        printf("mDNS: add_service KO\n");
        mdns_resp_remove_netif(netif_default);
        return;
    }
    mdns_on = 1;
    printf("mDNS: %s.local + %s port %d (slot %d)\n",
           MDNS_HOSTNAME, MDNS_SVC_TYPE, TCP_PORT, (int)slot);
}

void mdns_svc_start(void) {
    if (mdns_on || !netif_default) return;
    mdns_resp_init();        // pcb UDP 5353 + bind + recv (une seule fois)
    mdns_add_all();
}

void mdns_svc_restart(void) {
    if (!mdns_on || !netif_default) return;
    // le pcb UDP de mdns_pcb persiste apres cyw43_arch_deinit : on ne rapelle PAS
    // mdns_resp_init (sinon double bind 5353). remove_netif quitte le groupe IGMP,
    // add_netif le rejoint a nouveau et relance le probe/announce.
    mdns_resp_remove_netif(netif_default);
    mdns_on = 0;
    mdns_add_all();
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
