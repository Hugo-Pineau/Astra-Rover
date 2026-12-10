// tests/mock/lwip/pbuf.h — mock host (net.c : p->tot_len, p->len, pbuf_free).
#pragma once
#include <stdint.h>

struct pbuf {
    struct pbuf *next;
    void *payload;
    uint16_t tot_len;
    uint16_t len;
};

uint16_t pbuf_copy_partial(const struct pbuf *p, void *dataptr, uint16_t len, uint16_t offset);
void pbuf_free(struct pbuf *p);
