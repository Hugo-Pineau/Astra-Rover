<<<<<<< HEAD
// mdns_svc.h â€” annonce mDNS du rover : hostname "astra-rover" (.local) +
// service "_rover._tcp" sur le port TCP 4242 (lwIP apps/mdns, cible pico_lwip_mdns).
#pragma once

// A appeler une fois le netif up (STA ou AP) : mdns_resp_init + add_netif + add_service.
void mdns_svc_start(void);

// Apres un hard recover du CYW43 (wifi_hard_recover) : le pcb UDP 5353 de lwIP
// persiste, on re-annonce juste le netif (remove + add rejoue le probe/IGMP).
void mdns_svc_restart(void);
=======
// mdns_svc.h â€” annonce mDNS du rover : hostname "astra-rover" (.local) +
// service "_rover._tcp" sur le port TCP 4242 (lwIP apps/mdns, cible pico_lwip_mdns).
#pragma once

// A appeler une fois le netif up (STA ou AP) : mdns_resp_init + add_netif + add_service.
void mdns_svc_start(void);

// Apres un hard recover du CYW43 (wifi_hard_recover) : le pcb UDP 5353 de lwIP
// persiste, on re-annonce juste le netif (remove + add rejoue le probe/IGMP).
void mdns_svc_restart(void);
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
