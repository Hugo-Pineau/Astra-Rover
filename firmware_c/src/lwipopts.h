<<<<<<< HEAD
// lwipopts.h â€” requis par le pico-sdk 2.x (l'app fournit ses options lwIP).
// FUSION _work/integration : options de p-netplus (mDNS) + p-logbox (SNTP),
// en gardant les max (MEMP_NUM_SYS_TIMEOUT=16, MEM_SIZE=6000).
// Mode pico_cyw43_arch_lwip_poll : NO_SYS=1, pas d'API socket BSD (lwIP 2.2),
// on utilise l'API raw lwIP (lwip/tcp.h). Config inspiree de
// pico-examples pico_w/wifi/lwipopts_examples_common.h (sdk-2.1.1).
#ifndef _LWIPOPTS_H
#define _LWIPOPTS_H

#define NO_SYS                      1
#define LWIP_SOCKET                 0
#define LWIP_NETCONN                0
#define MEM_LIBC_MALLOC             1   // OK en mode poll
#define MEM_ALIGNMENT               4
#define MEM_SIZE                    6000    // heap lwIP (4000 d'origine ; +SNTP/DNS/mDNS, max p-netplus/p-logbox)
#define MEMP_NUM_TCP_SEG            32
#define MEMP_NUM_ARP_QUEUE          10
#define PBUF_POOL_SIZE              24
#define LWIP_ARP                    1
#define LWIP_ETHERNET               1
#define LWIP_ICMP                   1
#define LWIP_RAW                    1
#define LWIP_IPV4                   1
#define LWIP_IPV6                   0
#define LWIP_TCP                    1
#define LWIP_UDP                    1
#define LWIP_DNS                    1
#define LWIP_DHCP                   1
// mDNS responder (apps/mdns) : exige LWIP_IGMP=1 et LWIP_UDP=1 (cf. mdns.c #error)
#define LWIP_IGMP                   1
#define LWIP_MDNS_RESPONDER         1
// SNTP (client NTP over UDP) : synchronise le RTC RP2040 apres le WiFi up (p-logbox).
// En mode poll (NO_SYS=1) les sys_timeout de SNTP sont servis par
// sys_check_timeouts() appele via cyw43_arch_poll() (lwip_nosys.c).
#define LWIP_SNTP                   1
#define SNTP_SERVER_DNS             1
#define SNTP_MAX_SERVERS            2
#define SNTP_RECV_TIMEOUT           8000     // ms : attente reponse serveur
#define SNTP_UPDATE_DELAY           300000   // re-sync toutes les 5 min (>= 15 s RFC 4330)
// sys_timeout : mdns.c demande +1, SNTP rajoute 2 timeouts actifs -> on garde le max (16)
#define MEMP_NUM_SYS_TIMEOUT        16
#define MEMP_NUM_UDP_PCB            6   // DHCP + DNS + mDNS(5353) + SNTP + marge
// client_data du netif : indices reserves DHCP(0) + IGMP(1) + mDNS via
// netif_alloc_client_data_id() (mdns.c) -> il en faut au moins 3.
#define LWIP_NUM_NETIF_CLIENT_DATA  4
#define LWIP_NETIF_HOSTNAME         1
#define LWIP_NETIF_STATUS_CALLBACK  1
#define LWIP_NETIF_LINK_CALLBACK    1
#define LWIP_TIMEVAL_PRIVATE        0   // <sys/time.h> de newlib
#define TCP_MSS                     1460
#define TCP_WND                     (8 * TCP_MSS)
#define TCP_SND_BUF                 (8 * TCP_MSS)
#define TCP_SND_QUEUELEN            ((4 * (TCP_SND_BUF) + (TCP_MSS - 1)) / (TCP_MSS))
#define LWIP_CHKSUM_ALGORITHM       3
#define DHCP_DOES_ARP_CHECK         0
#define LWIP_DHCP_DOES_ACD_CHECK    0
#define MEM_STATS                   0
#define SYS_STATS                   0
#define MEMP_STATS                  0
#define LINK_STATS                  0

// ---- altcp_tls (option ROVER_TLS=ON, port 4243) ----
// altcp (core) est deja compile via pico_lwip_core ; ici on active juste la couche
// TLS mbedTLS. Le handshake est pilote par les callbacks recv (mbedtls_ssl_handshake
// appele dans altcp_mbedtls_lower_recv_process) + le poll lwIP pompe par
// cyw43_arch_poll() (sys_check_timeouts) : meme pattern NO_SYS=1 que le reste.
#if defined(ROVER_TLS) && ROVER_TLS
#define LWIP_ALTCP                  1
#define LWIP_ALTCP_TLS              1
#define LWIP_ALTCP_TLS_MBEDTLS      1
// 2 altcp_pcb par connexion TLS (tls + inner tcp) + 1 listen : MEMP_NUM_ALTCP_PCB
// default = MEMP_NUM_TCP_PCB (16) suffit. mbedTLS alloue sur le tas newlib
// (pas MBEDTLS_PLATFORM_MEMORY) -> MEM_SIZE lwIP (6000) inchange.
#endif

// Hook SNTP (p-logbox) : appele depuis le callback RX SNTP (contexte poll lwIP, core0).
// rtc_set_datetime() busy-wait en interne -> INTERDIT dans un callback lwIP :
// on ne fait que poser un flag, applique dans la boucle principale (clock_poll).
void clock_sntp_cb(unsigned long sec_unix, unsigned long us);
#define SNTP_SET_SYSTEM_TIME_US(sec, us) clock_sntp_cb((unsigned long)(sec), (unsigned long)(us))

#endif
=======
// lwipopts.h â€” requis par le pico-sdk 2.x (l'app fournit ses options lwIP).
// FUSION _work/integration : options de p-netplus (mDNS) + p-logbox (SNTP),
// en gardant les max (MEMP_NUM_SYS_TIMEOUT=16, MEM_SIZE=6000).
// Mode pico_cyw43_arch_lwip_poll : NO_SYS=1, pas d'API socket BSD (lwIP 2.2),
// on utilise l'API raw lwIP (lwip/tcp.h). Config inspiree de
// pico-examples pico_w/wifi/lwipopts_examples_common.h (sdk-2.1.1).
#ifndef _LWIPOPTS_H
#define _LWIPOPTS_H

#define NO_SYS                      1
#define LWIP_SOCKET                 0
#define LWIP_NETCONN                0
#define MEM_LIBC_MALLOC             1   // OK en mode poll
#define MEM_ALIGNMENT               4
#define MEM_SIZE                    6000    // heap lwIP (4000 d'origine ; +SNTP/DNS/mDNS, max p-netplus/p-logbox)
#define MEMP_NUM_TCP_SEG            32
#define MEMP_NUM_ARP_QUEUE          10
#define PBUF_POOL_SIZE              24
#define LWIP_ARP                    1
#define LWIP_ETHERNET               1
#define LWIP_ICMP                   1
#define LWIP_RAW                    1
#define LWIP_IPV4                   1
#define LWIP_IPV6                   0
#define LWIP_TCP                    1
#define LWIP_UDP                    1
#define LWIP_DNS                    1
#define LWIP_DHCP                   1
// mDNS responder (apps/mdns) : exige LWIP_IGMP=1 et LWIP_UDP=1 (cf. mdns.c #error)
#define LWIP_IGMP                   1
#define LWIP_MDNS_RESPONDER         1
// SNTP (client NTP over UDP) : synchronise le RTC RP2040 apres le WiFi up (p-logbox).
// En mode poll (NO_SYS=1) les sys_timeout de SNTP sont servis par
// sys_check_timeouts() appele via cyw43_arch_poll() (lwip_nosys.c).
#define LWIP_SNTP                   1
#define SNTP_SERVER_DNS             1
#define SNTP_MAX_SERVERS            2
#define SNTP_RECV_TIMEOUT           8000     // ms : attente reponse serveur
#define SNTP_UPDATE_DELAY           300000   // re-sync toutes les 5 min (>= 15 s RFC 4330)
// sys_timeout : mdns.c demande +1, SNTP rajoute 2 timeouts actifs -> on garde le max (16)
#define MEMP_NUM_SYS_TIMEOUT        16
#define MEMP_NUM_UDP_PCB            6   // DHCP + DNS + mDNS(5353) + SNTP + marge
// client_data du netif : indices reserves DHCP(0) + IGMP(1) + mDNS via
// netif_alloc_client_data_id() (mdns.c) -> il en faut au moins 3.
#define LWIP_NUM_NETIF_CLIENT_DATA  4
#define LWIP_NETIF_HOSTNAME         1
#define LWIP_NETIF_STATUS_CALLBACK  1
#define LWIP_NETIF_LINK_CALLBACK    1
#define LWIP_TIMEVAL_PRIVATE        0   // <sys/time.h> de newlib
#define TCP_MSS                     1460
#define TCP_WND                     (8 * TCP_MSS)
#define TCP_SND_BUF                 (8 * TCP_MSS)
#define TCP_SND_QUEUELEN            ((4 * (TCP_SND_BUF) + (TCP_MSS - 1)) / (TCP_MSS))
#define LWIP_CHKSUM_ALGORITHM       3
#define DHCP_DOES_ARP_CHECK         0
#define LWIP_DHCP_DOES_ACD_CHECK    0
#define MEM_STATS                   0
#define SYS_STATS                   0
#define MEMP_STATS                  0
#define LINK_STATS                  0

// ---- altcp_tls (option ROVER_TLS=ON, port 4243) ----
// altcp (core) est deja compile via pico_lwip_core ; ici on active juste la couche
// TLS mbedTLS. Le handshake est pilote par les callbacks recv (mbedtls_ssl_handshake
// appele dans altcp_mbedtls_lower_recv_process) + le poll lwIP pompe par
// cyw43_arch_poll() (sys_check_timeouts) : meme pattern NO_SYS=1 que le reste.
#if defined(ROVER_TLS) && ROVER_TLS
#define LWIP_ALTCP                  1
#define LWIP_ALTCP_TLS              1
#define LWIP_ALTCP_TLS_MBEDTLS      1
// 2 altcp_pcb par connexion TLS (tls + inner tcp) + 1 listen : MEMP_NUM_ALTCP_PCB
// default = MEMP_NUM_TCP_PCB (16) suffit. mbedTLS alloue sur le tas newlib
// (pas MBEDTLS_PLATFORM_MEMORY) -> MEM_SIZE lwIP (6000) inchange.
#endif

// Hook SNTP (p-logbox) : appele depuis le callback RX SNTP (contexte poll lwIP, core0).
// rtc_set_datetime() busy-wait en interne -> INTERDIT dans un callback lwIP :
// on ne fait que poser un flag, applique dans la boucle principale (clock_poll).
void clock_sntp_cb(unsigned long sec_unix, unsigned long us);
#define SNTP_SET_SYSTEM_TIME_US(sec, us) clock_sntp_cb((unsigned long)(sec), (unsigned long)(us))

#endif
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
