// tests/mock/lwip/tcp.h — mock host : surface lwIP raw strictement utilisee par net.c.
// Les tests appellent le parser directement : aucune connexion TCP reelle.
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef signed char err_t;
typedef uint16_t u16_t;

#define ERR_OK     0
#define ERR_MEM   (-1)
#define ERR_VAL   (-6)
#define ERR_ABRT (-13)
#define ERR_CONN (-15)

#define TCP_WRITE_FLAG_COPY 0x01

struct tcp_pcb;
struct pbuf;
struct ip4_addr;

typedef err_t (*tcp_recv_fn)(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err);
typedef void  (*tcp_err_fn)(void *arg, err_t err);
typedef err_t (*tcp_poll_fn)(void *arg, struct tcp_pcb *tpcb);
typedef err_t (*tcp_accept_fn)(void *arg, struct tcp_pcb *newpcb, err_t err);

#define IP_ADDR_ANY ((const struct ip4_addr *)0)

struct tcp_pcb *tcp_new(void);
err_t  tcp_bind(struct tcp_pcb *pcb, const struct ip4_addr *ipaddr, uint16_t port);
struct tcp_pcb *tcp_listen(struct tcp_pcb *pcb);
err_t  tcp_close(struct tcp_pcb *pcb);
void   tcp_abort(struct tcp_pcb *pcb);
void   tcp_arg(struct tcp_pcb *pcb, void *arg);
void   tcp_recv(struct tcp_pcb *pcb, tcp_recv_fn recv);
void   tcp_err(struct tcp_pcb *pcb, tcp_err_fn errf);
void   tcp_poll(struct tcp_pcb *pcb, tcp_poll_fn poll, uint8_t interval);
void   tcp_accept(struct tcp_pcb *pcb, tcp_accept_fn accept);
void   tcp_nagle_disable(struct tcp_pcb *pcb);
void   tcp_recved(struct tcp_pcb *pcb, uint16_t len);
uint16_t tcp_sndbuf(struct tcp_pcb *pcb);
err_t  tcp_write(struct tcp_pcb *pcb, const void *data, uint16_t len, uint8_t flags);
err_t  tcp_output(struct tcp_pcb *pcb);
