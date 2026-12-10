// tests/mock/lwip/netif.h — mock host (net.c/httpd_min.c : IP locale).
#pragma once
#include <stdint.h>

typedef struct ip4_addr { uint32_t addr; } ip4_addr_t;

struct netif {
    ip4_addr_t ip_addr;
};

extern struct netif *netif_default;
#define netif_ip4_addr(nif) (&(nif)->ip_addr)
char *ip4addr_ntoa_r(const ip4_addr_t *addr, char *buf, int buflen);
