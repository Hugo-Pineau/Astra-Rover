<<<<<<< HEAD
// tls.c â€” canal de controle CHIFFRE optionnel (option CMake ROVER_TLS=ON).
// Serveur TLS sur le port TLS_PORT (4243) via altcp_tls + mbedTLS 2.28, A COTE
// du serveur TCP plain 4242 (jamais de remplacement : compat OTA frp + appli).
//
// - Protocole IDENTIQUE au 4242 : lignes texte '\n', 1re ligne "auth <token>",
//   parser commun cmd_handle_line(line, SRC_TLS) -> rate-limit + lockout
//   anti-bruteforce PARTAGES avec TCP/BLE (meme handle_line dans net.c).
// - Certificat + cle prive auto-signes embarques en DER (tls_cert.h, generes par
//   tools/gen_cert.py, CN=astra-rover, ECDSA P-256, 10 ans) : mbedTLS les parse en
//   DER (pas de PEM/base64 -> flash economisee).
// - Handshake NO_SYS=1, meme pattern que lwIP : mbedtls_ssl_handshake() est appele
//   par altcp_tls dans le callback recv (donnees entrantes pompees par
//   cyw43_arch_poll()) ; on enregistre en plus altcp_poll(.., 4) sur la connexion
//   pour que le poll lwIP (sys_check_timeouts, pompe par cyw43_arch_poll) flush
//   la sortie SSL toutes les 2 s (altcp_mbedtls_lower_poll).
// - REGLES lwIP identiques au 4242 : JAMAIS d'altcp_write/altcp_output dans un
//   callback -> tls_send_line() empile dans une fifo, tls_poll() la vide dans la
//   boucle principale (appele depuis serveur_tcp(), core0). Aucun busy-wait
//   bloquant dans un callback (les traitements longs restent des flags req_*
//   traites dans la boucle principale de net.c).
#include "config.h"

#if ROVER_TLS

#include "net.h"
#include "tls.h"
#include "ota.h"        // ota_mode, ota_erasing_now, ota_feed
#include "led.h"        // led_flash_until
#include "wifi.h"       // cyw43_up
#include "motors.h"     // moteurs_stop
#include "tls_cert.h"   // tls_cert_der[], tls_key_der[] (GENERE, tools/gen_cert.py)

#include "lwip/altcp.h"
#include "lwip/altcp_tls.h"

static struct altcp_pcb *tls_srv = NULL;          // listen pcb (altcp_tls)
static struct altcp_pcb *tls_cli = NULL;          // client courant (unique)
static struct altcp_tls_config *tls_cfg = NULL;   // config serveur mbedTLS (cert + cle)

// buffer de reception texte (1 record TLS <= MBEDTLS_SSL_IN_CONTENT_LEN = 2048)
static char rxbuf[2048];
static size_t rxlen = 0;
static uint32_t dernier_rx = 0;
static volatile int in_recv = 0;                  // garde anti-reentrance
// staging : octets binaires recus dans le MEME segment que "flash <len>\n"
static uint8_t ota_pre[1024];
static size_t  ota_pre_len = 0;

// file circulaire 8 x 160 (comme net.c) : jamais d'altcp_write en callback
static char tx_fifo[8][160];
static int tx_head = 0, tx_tail = 0;

int tls_is_connected(void) { return tls_cli != NULL; }

void tls_send_line(const char *s) {
    int next = (tx_head + 1) % 8;
    if (next != tx_tail) {
        strncpy(tx_fifo[tx_head], s, 159);
        tx_fifo[tx_head][159] = 0;
        tx_head = next;
    }
}

// reset etat client TLS SANS toucher au pcb (deja desalloue ou en cours de free)
static void tls_client_oublie(void) {
    tls_cli = NULL;
    net_tls_reset();            // auth_ok/req_drop/rate SRC_TLS + abandon go/turn
    rxlen = 0;
    ota_pre_len = 0;
    tx_head = tx_tail = 0;
    // invariant de securite (comme client_oublie TCP) : plus aucun canal distant
    // -> moteurs a 0 (le dead-man 3 s couvre sinon)
    if (!net_any_client()) moteurs_stop();
    printf("Client TLS perdu\n");
}

static void tls_client_perdu(void) {
    if (tls_cli) {
        struct altcp_pcb *p = tls_cli;
        altcp_arg(p, NULL);
        altcp_recv(p, NULL);
        altcp_err(p, NULL);
        altcp_poll(p, NULL, 0);
        if (altcp_close(p) != ERR_OK) altcp_abort(p);
    }
    tls_client_oublie();
}

// ----------------------------- callbacks altcp --------------------------------
static err_t tls_recv_cb(void *arg, struct altcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (!p) {   // FIN du client
        if (tpcb == tls_cli) tls_client_perdu();
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        if (tpcb == tls_cli) tls_client_perdu();
        return ERR_OK;
    }
    if (in_recv) {   // reentrance : acquitter et jeter
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    in_recv = 1;
    dernier_rx = time_us_32();
    led_flash_until = time_us_32() + 100000;

    // erase du slot B en cours (pas encore "ready") : on jette les octets
    if (ota_erasing_now()) {
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- mode binaire OTA ----
    if (ota_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed((const uint8_t *)q->payload, q->len);
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- pass 1 "flashs" (q-otasign) : binaire HACHE seulement, AUCUNE ecriture flash ----
    if (ota_hash_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed_hash((const uint8_t *)q->payload, q->len);
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    for (struct pbuf *q = p; q; q = q->next) {
        size_t room = sizeof(rxbuf) - 1 - rxlen;
        size_t n = q->len < room ? q->len : room;
        memcpy(rxbuf + rxlen, q->payload, n);
        rxlen += n;
    }
    altcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    rxbuf[rxlen] = 0;
    char *start = rxbuf;
    for (size_t i = 0; i < rxlen; i++) {
        if (rxbuf[i] == '\n') {
            rxbuf[i] = 0;
            if (i > 0 && rxbuf[i-1] == '\r') rxbuf[i-1] = 0;   // strip CR
            net_handle_line_remote(start, SRC_TLS);   // rate-limit + parser commun
            start = rxbuf + i + 1;
            if (net_req_ota_pending()) {
                // "flash <len>"/"flashs <len> <sig>" accepte dans CE paquet : la suite
                // est l'image binaire
                size_t n = rxlen - (i + 1);
                if (n > sizeof ota_pre) n = sizeof ota_pre;
                memcpy(ota_pre, rxbuf + i + 1, n);
                ota_pre_len = n;
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
            if (ota_mode) {
                ota_feed((const uint8_t *)rxbuf + i + 1, rxlen - (i + 1));
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
            if (ota_hash_mode) {
                ota_feed_hash((const uint8_t *)rxbuf + i + 1, rxlen - (i + 1));
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
        }
    }
    ptrdiff_t reste = (rxbuf + rxlen) - start;
    if (reste < 0 || (size_t)reste > rxlen) {
        rxlen = 0;
        in_recv = 0;
        return ERR_OK;
    }
    memmove(rxbuf, start, (size_t)reste);
    rxlen = (size_t)reste;
    if (rxlen >= sizeof(rxbuf) - 1) {           // ligne aberrante -> jet + trace
        rxlen = 0;
        tls_send_line("err line_too_long\n");   // on est dans le recv TLS : direct
    }
    in_recv = 0;
    return ERR_OK;
}

static void tls_err_cb(void *arg, err_t err) {
    (void)err;
    // RST/timeout/handshake KO : le pcb est gere/freed par altcp_tls (lower_err
    // appelle altcp_free apres notre callback) -> on ne close PAS ici.
    if (arg && arg == (void *)tls_cli) tls_client_oublie();
}

static err_t tls_accept_cb(void *arg, struct altcp_pcb *newpcb, err_t err) {
    (void)arg;
    if (err != ERR_OK) return ERR_VAL;
    if (tls_cli) {
        printf("Nouveau client TLS -> remplace l'ancien\n");
        tls_client_perdu();
    }
    tls_cli = newpcb;
    altcp_arg(newpcb, newpcb);        // identite pour tls_err_cb
    altcp_recv(newpcb, tls_recv_cb);
    altcp_err(newpcb, tls_err_cb);
    // enregistre le poll lower (altcp_mbedtls_lower_poll : flush sortie SSL +
    // re-traitement rx) toutes les 2 s via sys_check_timeouts <- cyw43_arch_poll()
    altcp_poll(newpcb, NULL, 4);
    altcp_nagle_disable(newpcb);
    rxlen = 0;
    ota_pre_len = 0;
    net_tls_accepted();               // cur_src=SRC_TLS + reset auth/rate + "hello"
    printf("Client TLS connecte (handshake en cours)\n");
    return ERR_OK;
}

// ----------------------------- serveur ------------------------------------------
void tls_srv_init(void) {
    if (tls_srv) return;
    if (!tls_cfg) {
        // cert + cle auto-signes embarques en DER (tls_cert.h, tools/gen_cert.py)
        tls_cfg = altcp_tls_create_config_server_privkey_cert(
            tls_key_der, sizeof tls_key_der, NULL, 0,
            tls_cert_der, sizeof tls_cert_der);
        if (!tls_cfg) { printf("TLS: config cert/cle KO (parse DER)\n"); return; }
    }
    struct altcp_pcb *lpcb = altcp_tls_new(tls_cfg, IPADDR_TYPE_ANY);
    if (!lpcb) { printf("TLS: alloc pcb KO\n"); return; }
    if (altcp_bind(lpcb, IP_ADDR_ANY, TLS_PORT) != ERR_OK) {
        altcp_close(lpcb);
        printf("TLS: bind port %d KO\n", TLS_PORT);
        return;
    }
    err_t e = ERR_OK;
    // altcp_mbedtls_listen : listen sur le pcb INTERNE (tcp) + lower_accept branche
    struct altcp_pcb *l = altcp_listen_with_backlog_and_err(lpcb, 1, &e);
    if (!l) {
        altcp_close(lpcb);   // listen KO : lwIP ne rend pas toujours le pcb
        printf("TLS: listen KO (err=%d)\n", (int)e);
        return;
    }
    tls_srv = l;
    altcp_accept(tls_srv, tls_accept_cb);
    printf("Serveur TLS pret port %d (altcp_tls + mbedTLS, TLS 1.2 ECDHE-ECDSA-AES128-GCM)\n", TLS_PORT);
}

// vide la fifo TX vers le client TLS â€” boucle principale UNIQUEMENT
static void tls_tx_flush(void) {
    while (tls_cli && tx_tail != tx_head) {
        const char *s = tx_fifo[tx_tail];
        size_t len = strlen(s);
        err_t e = ERR_OK;
        if (altcp_sndbuf(tls_cli) >= len)
            e = altcp_write(tls_cli, s, (u16_t)len, TCP_WRITE_FLAG_COPY);
        if (e == ERR_OK) {
            altcp_output(tls_cli);
            tx_tail = (tx_tail + 1) % 8;
        } else if (e == ERR_MEM) {
            break;                            // temporaire : reessai au prochain tour
        } else {
            tx_tail = (tx_tail + 1) % 8;       // erreur definitive : ligne perdue
        }
    }
}

// appele a chaque tour de la boucle principale (serveur_tcp, core0)
void tls_poll(void) {
    if (!tls_srv) {
        static uint32_t last_try = 0;
        if ((int32_t)(time_us_32() - last_try) > 2000000) {   // retry toutes les 2 s max
            last_try = time_us_32();
            tls_srv_init();
        }
        return;
    }
    // octets binaires stages dans le meme segment que "flash <len>"/"flashs" (recus sur TLS)
    if (ota_mode && ota_pre_len) {
        size_t n = ota_pre_len; ota_pre_len = 0;
        ota_feed(ota_pre, n);
    }
    if (ota_hash_mode && ota_pre_len) {
        size_t n = ota_pre_len; ota_pre_len = 0;
        ota_feed_hash(ota_pre, n);
    }
    tls_tx_flush();
    // auth echouee (TLS) -> drop apres avoir flush "err auth"/"err lockout"
    if (net_tls_consume_drop()) {
        for (int i = 0; i < 10; i++) {
            if (cyw43_up) cyw43_arch_poll();
            tls_tx_flush();
            watchdog_update();
            sleep_ms(10);
        }
        sleep_ms(900);   // freine le brute force par reconnexion immediate
        printf("Auth KO (TLS) -> drop client\n");
        tls_client_perdu();
        return;
    }
    // zombie : client TLS inactif > CLIENT_IDLE_S -> drop
    if (tls_cli && (int32_t)(time_us_32() - dernier_rx) > CLIENT_IDLE_S * 1000000) {
        printf("Client TLS inactif -> drop\n");
        tls_client_perdu();
    }
}

#endif // ROVER_TLS
=======
// tls.c â€” canal de controle CHIFFRE optionnel (option CMake ROVER_TLS=ON).
// Serveur TLS sur le port TLS_PORT (4243) via altcp_tls + mbedTLS 2.28, A COTE
// du serveur TCP plain 4242 (jamais de remplacement : compat OTA frp + appli).
//
// - Protocole IDENTIQUE au 4242 : lignes texte '\n', 1re ligne "auth <token>",
//   parser commun cmd_handle_line(line, SRC_TLS) -> rate-limit + lockout
//   anti-bruteforce PARTAGES avec TCP/BLE (meme handle_line dans net.c).
// - Certificat + cle prive auto-signes embarques en DER (tls_cert.h, generes par
//   tools/gen_cert.py, CN=astra-rover, ECDSA P-256, 10 ans) : mbedTLS les parse en
//   DER (pas de PEM/base64 -> flash economisee).
// - Handshake NO_SYS=1, meme pattern que lwIP : mbedtls_ssl_handshake() est appele
//   par altcp_tls dans le callback recv (donnees entrantes pompees par
//   cyw43_arch_poll()) ; on enregistre en plus altcp_poll(.., 4) sur la connexion
//   pour que le poll lwIP (sys_check_timeouts, pompe par cyw43_arch_poll) flush
//   la sortie SSL toutes les 2 s (altcp_mbedtls_lower_poll).
// - REGLES lwIP identiques au 4242 : JAMAIS d'altcp_write/altcp_output dans un
//   callback -> tls_send_line() empile dans une fifo, tls_poll() la vide dans la
//   boucle principale (appele depuis serveur_tcp(), core0). Aucun busy-wait
//   bloquant dans un callback (les traitements longs restent des flags req_*
//   traites dans la boucle principale de net.c).
#include "config.h"

#if ROVER_TLS

#include "net.h"
#include "tls.h"
#include "ota.h"        // ota_mode, ota_erasing_now, ota_feed
#include "led.h"        // led_flash_until
#include "wifi.h"       // cyw43_up
#include "motors.h"     // moteurs_stop
#include "tls_cert.h"   // tls_cert_der[], tls_key_der[] (GENERE, tools/gen_cert.py)

#include "lwip/altcp.h"
#include "lwip/altcp_tls.h"

static struct altcp_pcb *tls_srv = NULL;          // listen pcb (altcp_tls)
static struct altcp_pcb *tls_cli = NULL;          // client courant (unique)
static struct altcp_tls_config *tls_cfg = NULL;   // config serveur mbedTLS (cert + cle)

// buffer de reception texte (1 record TLS <= MBEDTLS_SSL_IN_CONTENT_LEN = 2048)
static char rxbuf[2048];
static size_t rxlen = 0;
static uint32_t dernier_rx = 0;
static volatile int in_recv = 0;                  // garde anti-reentrance
// staging : octets binaires recus dans le MEME segment que "flash <len>\n"
static uint8_t ota_pre[1024];
static size_t  ota_pre_len = 0;

// file circulaire 8 x 160 (comme net.c) : jamais d'altcp_write en callback
static char tx_fifo[8][160];
static int tx_head = 0, tx_tail = 0;

int tls_is_connected(void) { return tls_cli != NULL; }

void tls_send_line(const char *s) {
    int next = (tx_head + 1) % 8;
    if (next != tx_tail) {
        strncpy(tx_fifo[tx_head], s, 159);
        tx_fifo[tx_head][159] = 0;
        tx_head = next;
    }
}

// reset etat client TLS SANS toucher au pcb (deja desalloue ou en cours de free)
static void tls_client_oublie(void) {
    tls_cli = NULL;
    net_tls_reset();            // auth_ok/req_drop/rate SRC_TLS + abandon go/turn
    rxlen = 0;
    ota_pre_len = 0;
    tx_head = tx_tail = 0;
    // invariant de securite (comme client_oublie TCP) : plus aucun canal distant
    // -> moteurs a 0 (le dead-man 3 s couvre sinon)
    if (!net_any_client()) moteurs_stop();
    printf("Client TLS perdu\n");
}

static void tls_client_perdu(void) {
    if (tls_cli) {
        struct altcp_pcb *p = tls_cli;
        altcp_arg(p, NULL);
        altcp_recv(p, NULL);
        altcp_err(p, NULL);
        altcp_poll(p, NULL, 0);
        if (altcp_close(p) != ERR_OK) altcp_abort(p);
    }
    tls_client_oublie();
}

// ----------------------------- callbacks altcp --------------------------------
static err_t tls_recv_cb(void *arg, struct altcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (!p) {   // FIN du client
        if (tpcb == tls_cli) tls_client_perdu();
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        if (tpcb == tls_cli) tls_client_perdu();
        return ERR_OK;
    }
    if (in_recv) {   // reentrance : acquitter et jeter
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    in_recv = 1;
    dernier_rx = time_us_32();
    led_flash_until = time_us_32() + 100000;

    // erase du slot B en cours (pas encore "ready") : on jette les octets
    if (ota_erasing_now()) {
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- mode binaire OTA ----
    if (ota_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed((const uint8_t *)q->payload, q->len);
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- pass 1 "flashs" (q-otasign) : binaire HACHE seulement, AUCUNE ecriture flash ----
    if (ota_hash_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed_hash((const uint8_t *)q->payload, q->len);
        altcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    for (struct pbuf *q = p; q; q = q->next) {
        size_t room = sizeof(rxbuf) - 1 - rxlen;
        size_t n = q->len < room ? q->len : room;
        memcpy(rxbuf + rxlen, q->payload, n);
        rxlen += n;
    }
    altcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    rxbuf[rxlen] = 0;
    char *start = rxbuf;
    for (size_t i = 0; i < rxlen; i++) {
        if (rxbuf[i] == '\n') {
            rxbuf[i] = 0;
            if (i > 0 && rxbuf[i-1] == '\r') rxbuf[i-1] = 0;   // strip CR
            net_handle_line_remote(start, SRC_TLS);   // rate-limit + parser commun
            start = rxbuf + i + 1;
            if (net_req_ota_pending()) {
                // "flash <len>"/"flashs <len> <sig>" accepte dans CE paquet : la suite
                // est l'image binaire
                size_t n = rxlen - (i + 1);
                if (n > sizeof ota_pre) n = sizeof ota_pre;
                memcpy(ota_pre, rxbuf + i + 1, n);
                ota_pre_len = n;
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
            if (ota_mode) {
                ota_feed((const uint8_t *)rxbuf + i + 1, rxlen - (i + 1));
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
            if (ota_hash_mode) {
                ota_feed_hash((const uint8_t *)rxbuf + i + 1, rxlen - (i + 1));
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
        }
    }
    ptrdiff_t reste = (rxbuf + rxlen) - start;
    if (reste < 0 || (size_t)reste > rxlen) {
        rxlen = 0;
        in_recv = 0;
        return ERR_OK;
    }
    memmove(rxbuf, start, (size_t)reste);
    rxlen = (size_t)reste;
    if (rxlen >= sizeof(rxbuf) - 1) {           // ligne aberrante -> jet + trace
        rxlen = 0;
        tls_send_line("err line_too_long\n");   // on est dans le recv TLS : direct
    }
    in_recv = 0;
    return ERR_OK;
}

static void tls_err_cb(void *arg, err_t err) {
    (void)err;
    // RST/timeout/handshake KO : le pcb est gere/freed par altcp_tls (lower_err
    // appelle altcp_free apres notre callback) -> on ne close PAS ici.
    if (arg && arg == (void *)tls_cli) tls_client_oublie();
}

static err_t tls_accept_cb(void *arg, struct altcp_pcb *newpcb, err_t err) {
    (void)arg;
    if (err != ERR_OK) return ERR_VAL;
    if (tls_cli) {
        printf("Nouveau client TLS -> remplace l'ancien\n");
        tls_client_perdu();
    }
    tls_cli = newpcb;
    altcp_arg(newpcb, newpcb);        // identite pour tls_err_cb
    altcp_recv(newpcb, tls_recv_cb);
    altcp_err(newpcb, tls_err_cb);
    // enregistre le poll lower (altcp_mbedtls_lower_poll : flush sortie SSL +
    // re-traitement rx) toutes les 2 s via sys_check_timeouts <- cyw43_arch_poll()
    altcp_poll(newpcb, NULL, 4);
    altcp_nagle_disable(newpcb);
    rxlen = 0;
    ota_pre_len = 0;
    net_tls_accepted();               // cur_src=SRC_TLS + reset auth/rate + "hello"
    printf("Client TLS connecte (handshake en cours)\n");
    return ERR_OK;
}

// ----------------------------- serveur ------------------------------------------
void tls_srv_init(void) {
    if (tls_srv) return;
    if (!tls_cfg) {
        // cert + cle auto-signes embarques en DER (tls_cert.h, tools/gen_cert.py)
        tls_cfg = altcp_tls_create_config_server_privkey_cert(
            tls_key_der, sizeof tls_key_der, NULL, 0,
            tls_cert_der, sizeof tls_cert_der);
        if (!tls_cfg) { printf("TLS: config cert/cle KO (parse DER)\n"); return; }
    }
    struct altcp_pcb *lpcb = altcp_tls_new(tls_cfg, IPADDR_TYPE_ANY);
    if (!lpcb) { printf("TLS: alloc pcb KO\n"); return; }
    if (altcp_bind(lpcb, IP_ADDR_ANY, TLS_PORT) != ERR_OK) {
        altcp_close(lpcb);
        printf("TLS: bind port %d KO\n", TLS_PORT);
        return;
    }
    err_t e = ERR_OK;
    // altcp_mbedtls_listen : listen sur le pcb INTERNE (tcp) + lower_accept branche
    struct altcp_pcb *l = altcp_listen_with_backlog_and_err(lpcb, 1, &e);
    if (!l) {
        altcp_close(lpcb);   // listen KO : lwIP ne rend pas toujours le pcb
        printf("TLS: listen KO (err=%d)\n", (int)e);
        return;
    }
    tls_srv = l;
    altcp_accept(tls_srv, tls_accept_cb);
    printf("Serveur TLS pret port %d (altcp_tls + mbedTLS, TLS 1.2 ECDHE-ECDSA-AES128-GCM)\n", TLS_PORT);
}

// vide la fifo TX vers le client TLS â€” boucle principale UNIQUEMENT
static void tls_tx_flush(void) {
    while (tls_cli && tx_tail != tx_head) {
        const char *s = tx_fifo[tx_tail];
        size_t len = strlen(s);
        err_t e = ERR_OK;
        if (altcp_sndbuf(tls_cli) >= len)
            e = altcp_write(tls_cli, s, (u16_t)len, TCP_WRITE_FLAG_COPY);
        if (e == ERR_OK) {
            altcp_output(tls_cli);
            tx_tail = (tx_tail + 1) % 8;
        } else if (e == ERR_MEM) {
            break;                            // temporaire : reessai au prochain tour
        } else {
            tx_tail = (tx_tail + 1) % 8;       // erreur definitive : ligne perdue
        }
    }
}

// appele a chaque tour de la boucle principale (serveur_tcp, core0)
void tls_poll(void) {
    if (!tls_srv) {
        static uint32_t last_try = 0;
        if ((int32_t)(time_us_32() - last_try) > 2000000) {   // retry toutes les 2 s max
            last_try = time_us_32();
            tls_srv_init();
        }
        return;
    }
    // octets binaires stages dans le meme segment que "flash <len>"/"flashs" (recus sur TLS)
    if (ota_mode && ota_pre_len) {
        size_t n = ota_pre_len; ota_pre_len = 0;
        ota_feed(ota_pre, n);
    }
    if (ota_hash_mode && ota_pre_len) {
        size_t n = ota_pre_len; ota_pre_len = 0;
        ota_feed_hash(ota_pre, n);
    }
    tls_tx_flush();
    // auth echouee (TLS) -> drop apres avoir flush "err auth"/"err lockout"
    if (net_tls_consume_drop()) {
        for (int i = 0; i < 10; i++) {
            if (cyw43_up) cyw43_arch_poll();
            tls_tx_flush();
            watchdog_update();
            sleep_ms(10);
        }
        sleep_ms(900);   // freine le brute force par reconnexion immediate
        printf("Auth KO (TLS) -> drop client\n");
        tls_client_perdu();
        return;
    }
    // zombie : client TLS inactif > CLIENT_IDLE_S -> drop
    if (tls_cli && (int32_t)(time_us_32() - dernier_rx) > CLIENT_IDLE_S * 1000000) {
        printf("Client TLS inactif -> drop\n");
        tls_client_perdu();
    }
}

#endif // ROVER_TLS
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
