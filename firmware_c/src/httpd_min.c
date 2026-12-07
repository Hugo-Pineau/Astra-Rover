<<<<<<< HEAD
// httpd_min.c â€” mini serveur HTTP (port 8080) en raw lwIP, un client a la fois.
//
// REGLES lwIP (identiques a net.c, ne pas violer) :
//  - JAMAIS de tcp_write/tcp_output dans un callback lwIP : la reponse est empilee
//    dans un ring TX et envoyee par httpd_min_pump() (boucle principale core0).
//  - ne JAMAIS retourner une erreur depuis http_recv_cb (lwIP tuerait le pcb).
//  - les traitements longs/interdits en callback (I2C bat/IMU, move_set...) sont
//    faits via des flags traites dans httpd_min_pump(), comme req_dist/req_bias_cal.
//
// Endpoints (tous exigent ?token=<cfg.rover_token>, 403 sinon) :
//   GET /                     -> page HTML (form move vx vy w, stop, speed, liens)
//   GET /move?vx=&vy=&w=      -> move_set() puis {"ok":true} (ou err obstacle/lockout)
//   GET /stop                 -> moteurs_stop() puis {"ok":true}
//   GET /speed?p=<min..max>   -> speed_pct puis {"ok":true,"speed":N} (clamp cfg.speed_min/max)
//   GET /status.json          -> JSON {bat, imu, ip, ssid, mode, uptime_s, fw, rssi, lockout}
//   GET /help                 -> liste des commandes (HTTP + TCP 4242 + BLE + mDNS)
// Reponse toujours "Connection: close" : le client est ferme apres le flush.
#include "config.h"
#include "httpd_min.h"

#include "wifi.h"
#include "motors.h"
#include "sensors.h"
#include "alerts.h"     // alerts_lockout (bat_crit/tilt) : /move refuse aussi en lockout
#include "cfgstore.h"   // cfg.rover_token (token effectif, modifiable par "settoken") + cfg.speed_min/max

#include "lwip/tcp.h"
#include "lwip/ip4_addr.h"

#define HTTP_RX_MAX   1536
#define HTTP_TX_MAX   3072
#define HTTP_URI_MAX  420

static struct tcp_pcb *http_srv = NULL;
static struct tcp_pcb *http_cli = NULL;

static char http_rx[HTTP_RX_MAX];
static size_t http_rxlen = 0;

// requete parsee dans le callback, traitee dans la boucle principale
static volatile int http_req_pending = 0;
static volatile int http_err_code = 0;   // 0, ou 400/405/431 -> reponse d'erreur
static char http_path[80];
static char http_query[HTTP_URI_MAX];

// ring TX (head = ecriture, tail = lecture)
static char http_tx[HTTP_TX_MAX];
static size_t tx_h = 0, tx_t = 0;
static volatile int http_close_after = 0;

// ----------------------------- ring TX ---------------------------------------
static void tx_push(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        size_t next = (tx_h + 1) % HTTP_TX_MAX;
        if (next == tx_t) return;          // plein : on tronque (securite)
        http_tx[tx_h] = s[i];
        tx_h = next;
    }
}

static void tx_push_str(const char *s) { tx_push(s, strlen(s)); }

// ----------------------------- reponses --------------------------------------
static void http_respond(int code, const char *reason, const char *ctype, const char *body) {
    char hdr[384];
    int n = snprintf(hdr, sizeof hdr,
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %u\r\n"
                     "Cache-Control: no-store\r\n"
                     "Connection: close\r\n"
                     "Access-Control-Allow-Origin: *\r\n"
                     "Access-Control-Allow-Methods: GET, OPTIONS\r\n"
                     "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
                     "Access-Control-Max-Age: 86400\r\n\r\n",
                     code, reason, ctype, (unsigned)strlen(body));
    if (n > 0) tx_push(hdr, (size_t)n);
    tx_push_str(body);
    http_close_after = 1;
}

static void http_respond_json(int code, const char *reason, const char *json) {
    http_respond(code, reason, "application/json", json);
}

// ----------------------------- parsing ---------------------------------------
// token=<cfg.rover_token> present dans la query string (valeur terminee par & ou fin)
static bool query_has_token(const char *q) {
    const char *t = cfg.rover_token;   // token effectif (persistÃ©, "settoken")
    const char *p = strstr(q, "token=");
    if (!p) return false;
    p += 6;
    size_t i = 0;
    while (t[i] && p[i] && p[i] != '&') {
        if (t[i] != p[i]) return false;
        i++;
    }
    return t[i] == 0 && (p[i] == 0 || p[i] == '&');
}

// extrait ?key=value de la query string (valeur brute, terminee par & ou fin)
static bool qparam(const char *q, const char *key, char *out, size_t outn) {
    size_t kl = strlen(key);
    const char *p = q;
    while (p && *p) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            p += kl + 1;
            size_t i = 0;
            while (p[i] && p[i] != '&' && i < outn - 1) { out[i] = p[i]; i++; }
            out[i] = 0;
            return true;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    return false;
}

static long qint(const char *q, const char *key, long def) {
    char b[24];
    if (!qparam(q, key, b, sizeof b)) return def;
    char *e = NULL;
    long v = strtol(b, &e, 10);
    if (e == b || *e) return def;
    return v;
}

static long clamp_l(long v, long lo, long hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// ----------------------------- pages -----------------------------------------
static void page_index(void) {
    static char page[1400];
    snprintf(page, sizeof page,
        "<!doctype html><html><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>Astra Rover</title>"
        "<style>body{font-family:sans-serif;margin:1.5em}input{width:4em}"
        "form{display:inline-block;margin:.3em}</style></head><body>"
        "<h1>Astra Rover</h1>"
        "<form action=\"/move?token=%s\" method=\"get\">"
        "vx <input name=\"vx\" value=\"0\"> vy <input name=\"vy\" value=\"0\">"
        " w <input name=\"w\" value=\"0\">"
        " <input type=\"submit\" value=\"MOVE\"></form>"
        "<form action=\"/stop?token=%s\" method=\"get\">"
        "<input type=\"submit\" value=\"STOP\"></form>"
        "<form action=\"/speed?token=%s\" method=\"get\">"
        "speed %d-%d <input name=\"p\" value=\"%d\">"
        " <input type=\"submit\" value=\"SET\"></form>"
        "<p><a href=\"/status.json?token=%s\">status.json</a> | "
        "<a href=\"/help?token=%s\">help</a></p>"
        "</body></html>",
        cfg.rover_token, cfg.rover_token, cfg.rover_token,
        (int)cfg.speed_min, (int)cfg.speed_max, speed_pct, cfg.rover_token, cfg.rover_token);
    http_respond(200, "OK", "text/html; charset=utf-8", page);
}

static void page_help(void) {
    static const char *h =
        "Astra Rover â€” commandes\n"
        "\n"
        "HTTP port 8080 (?token=<ROVER_TOKEN> obligatoire sur chaque requete, 403 sinon) :\n"
        "  GET /                  page de pilotage (form move/stop/speed)\n"
        "  GET /move?vx=&vy=&w=   move_set(vx,vy,w) [-100..100] -> {\"ok\":true}\n"
        "  GET /stop              arret moteurs -> {\"ok\":true}\n"
        "  GET /speed?p=15..40    vitesse en % -> {\"ok\":true,\"speed\":N}\n"
        "  GET /status.json       {\"ok\",\"bat\",\"imu\",\"ip\",\"ssid\",\"mode\",\"uptime_s\",\"fw\"}\n"
        "  GET /help              cette liste\n"
        "\n"
        "TCP port 4242 / BLE NUS / console USB (1ere ligne : auth <token>, reponse \"ok auth\") :\n"
        "  ping | help | stop | speed [min..max] | move vx vy w | mot m1 m2 m3 m4\n"
        "  telemetry 1|0 | imu | dist | scan | scan_start | scan_stop | pinscan\n"
        "  i2csc | i2cr <adr_hex> <reg> [len] | bat | bias | diag | status\n"
        "  odo [reset] | go <m> | turn <deg> | stall | time\n"
        "  log start|stop|status|dump|erase | rec <nom>|rec stop | play <nom>\n"
        "  macro list|del|save|load|erase | settoken <t> | wifi list|add|del\n"
        "  set <cle> <v> | get [cle] | conf save|reset | reboot | bootloader | flash <len> (OTA)\n"
        "\n"
        "BLE : annonce \"AstraRover\", NUS 6E400001-B5A3-F393-E0A9-E50E24DCCA9E (client_ble.py)\n"
        "mDNS : astra-rover.local, service _rover._tcp port 4242\n";
    http_respond(200, "OK", "text/plain; charset=utf-8", h);
}

static void page_status(void) {
    static char b[640];
    char bat_s[12], imu_s[96];
    float bat = lire_batterie_v();            // I2C0, OK ici (boucle principale)
    if (bat < 0) strcpy(bat_s, "null");
    else snprintf(bat_s, sizeof bat_s, "%.1f", bat);

    int16_t im[7];
    if (lire_imu(im) == 0)                    // I2C1, idem
        snprintf(imu_s, sizeof imu_s, "[%d,%d,%d,%d,%d,%d,%d]",
                 im[0], im[1], im[2], im[3], im[4], im[5], im[6]);
    else strcpy(imu_s, "null");

    char ip_s[16] = "0.0.0.0";
    if (netif_default) {
        const ip4_addr_t *ip = netif_ip4_addr(netif_default);
        if (ip) ip4addr_ntoa_r(ip, ip_s, sizeof ip_s);
    }
    snprintf(b, sizeof b,
             "{\"ok\":true,\"bat\":%s,\"imu\":%s,\"ip\":\"%s\",\"ssid\":\"%s\","
             "\"mode\":\"%s\",\"uptime_s\":%lu,\"fw\":\"%s\","
             "\"rssi\":%d,\"lockout\":%d}",
             bat_s, imu_s, ip_s, wifi_ssid_courant(),
             wifi_mode_sta ? "sta" : "ap",
             (unsigned long)(time_us_32() / 1000000), FW_VERSION,
             wifi_rssi_dbm(), alerts_lockout() ? 1 : 0);
    http_respond_json(200, "OK", b);
}

// ----------------------------- handler (boucle principale) -------------------
static void http_handle(const char *path, const char *query) {
    // Auth HTTP obligatoire : le port 8080 peut etre expose via un relais public.
    if (!query_has_token(query)) {
        printf("HTTP: 403 auth (path=%s)\n", path);
        http_respond_json(403, "Forbidden", "{\"ok\":false,\"err\":\"auth\"}");
        return;
    }

    if (!strcmp(path, "/") || !strcmp(path, "/index.html")) {
        page_index();
    } else if (!strcmp(path, "/move")) {
        if (alerts_lockout()) {
            // lockout (bat_crit ou tilt) : mouvement refuse, moteurs a 0
            moteurs_stop();
            http_respond_json(200, "OK", "{\"ok\":false,\"err\":\"lockout\"}");
        } else {
            long vx = clamp_l(qint(query, "vx", 0), -100, 100);
            long vy = clamp_l(qint(query, "vy", 0), -100, 100);
            long w  = clamp_l(qint(query, "w", 0), -100, 100);
            int gvx = (int)vx, gvy = (int)vy, gw = (int)w;
            if (collision_gate_move(&gvx, &gvy, &gw) == 0) {
                printf("HTTP: move bloque (obstacle %.0f cm)\n", obstacle_cm());
                http_respond_json(200, "OK", "{\"ok\":false,\"err\":\"obstacle\"}");
            } else {
                move_set(gvx, gvy, gw);
                dernier_move = time_us_32();     // dead-man 3 s
                http_respond_json(200, "OK", "{\"ok\":true}");
            }
        }
    } else if (!strcmp(path, "/stop")) {
        moteurs_stop();
        dernier_move = time_us_32();
        http_respond_json(200, "OK", "{\"ok\":true}");
    } else if (!strcmp(path, "/speed")) {
        long p = clamp_l(qint(query, "p", speed_pct), cfg.speed_min, cfg.speed_max);  // meme clamp que TCP "speed"
        speed_pct = (int)p;
        char b[48];
        snprintf(b, sizeof b, "{\"ok\":true,\"speed\":%d}", (int)p);
        http_respond_json(200, "OK", b);
    } else if (!strcmp(path, "/status.json")) {
        page_status();
    } else if (!strcmp(path, "/help")) {
        page_help();
    } else {
        http_respond_json(404, "Not Found", "{\"ok\":false,\"err\":\"not_found\"}");
    }
}

// ----------------------------- callbacks lwIP --------------------------------
static void http_cli_reset_state(void) {
    http_rxlen = 0;
    http_req_pending = 0;
    http_err_code = 0;
    tx_h = tx_t = 0;
    http_close_after = 0;
}

static void http_close_cli(void) {
    if (!http_cli) return;
    struct tcp_pcb *p = http_cli;
    http_cli = NULL;
    tcp_arg(p, NULL);
    tcp_recv(p, NULL);
    tcp_err(p, NULL);
    tcp_poll(p, NULL, 0);
    if (tcp_close(p) != ERR_OK) tcp_abort(p);
    http_cli_reset_state();
}

static err_t http_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (!p) {                                  // FIN du client
        if (tpcb == http_cli) http_close_cli();
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        if (tpcb == http_cli) { http_cli = NULL; http_cli_reset_state(); }
        return ERR_OK;
    }
    if (tpcb != http_cli) {                    // pcb residuel : on jette
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    // une requete est deja en attente (ou connexion deja marquee) : on ignore le reste
    if (http_req_pending || http_err_code) {
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    for (struct pbuf *q = p; q; q = q->next) {
        size_t room = sizeof(http_rx) - 1 - http_rxlen;
        size_t n = q->len < room ? q->len : room;
        memcpy(http_rx + http_rxlen, q->payload, n);
        http_rxlen += n;
    }
    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    http_rx[http_rxlen] = 0;

    char *end = strstr(http_rx, "\r\n\r\n");
    if (!end) {
        if (http_rxlen >= sizeof(http_rx) - 1) http_err_code = 431;
        return ERR_OK;
    }
    *end = 0;   // on ne parse que la ligne de requete (GET sans body)

    char method[8] = {0}, uri[HTTP_URI_MAX] = {0};
    if (sscanf(http_rx, "%7s %419s", method, uri) != 2) { http_err_code = 400; return ERR_OK; }
    if (strcmp(method, "OPTIONS") == 0) { http_err_code = 204; return ERR_OK; }  // preflight CORS
    if (strcmp(method, "GET") != 0) { http_err_code = 405; return ERR_OK; }

    char *qm = strchr(uri, '?');
    if (qm) {
        *qm = 0;
        strncpy(http_query, qm + 1, sizeof(http_query) - 1);
        http_query[sizeof(http_query) - 1] = 0;
    } else {
        http_query[0] = 0;
    }
    strncpy(http_path, uri, sizeof(http_path) - 1);
    http_path[sizeof(http_path) - 1] = 0;
    http_req_pending = 1;      // traite par httpd_min_pump() hors callback lwIP
    return ERR_OK;
}

static void http_err_cb(void *arg, err_t err) {
    (void)err;
    // RST/timeout : pcb deja desalloue par lwIP, on ne reset que si c'est le client courant
    if (arg && arg == (void *)http_cli) {
        http_cli = NULL;
        http_cli_reset_state();
    }
}

static err_t http_accept_cb(void *arg, struct tcp_pcb *newpcb, err_t err) {
    (void)arg;
    if (err != ERR_OK) {
        if (newpcb) tcp_close(newpcb);
        return ERR_VAL;
    }
    if (http_cli) {                            // un seul client HTTP a la fois
        printf("HTTP: nouveau client -> remplace l'ancien\n");
        http_close_cli();
    }
    http_cli = newpcb;
    tcp_arg(newpcb, newpcb);                   // identite pour http_err_cb
    tcp_recv(newpcb, http_recv_cb);
    tcp_err(newpcb, http_err_cb);
    tcp_poll(newpcb, NULL, 0);
    tcp_nagle_disable(newpcb);
    http_cli_reset_state();
    return ERR_OK;
}

// ----------------------------- API -------------------------------------------
void httpd_min_init(void) {
    if (http_srv) return;
    struct tcp_pcb *lpcb = tcp_new();
    if (lpcb && tcp_bind(lpcb, IP_ADDR_ANY, HTTP_PORT) == ERR_OK) {
        http_srv = tcp_listen(lpcb);
        if (!http_srv && lpcb) tcp_close(lpcb);   // listen a rendu NULL : liberer lpcb
    } else {
        if (lpcb) tcp_close(lpcb);
    }
    if (!http_srv) { printf("HTTP: bind/listen fail port %d\n", HTTP_PORT); return; }
    tcp_accept(http_srv, http_accept_cb);
    printf("HTTP: serveur pret port %d\n", HTTP_PORT);
}

void httpd_min_reset(void) {
    http_close_cli();
    if (http_srv) {
        struct tcp_pcb *p = http_srv;
        http_srv = NULL;
        if (tcp_close(p) != ERR_OK) tcp_abort(p);   // sinon port 8080 reste bindÃ©
    }
}

void httpd_min_pump(void) {
    if (!http_srv) httpd_min_init();           // re-cree le listen si perdu (hard recover)

    // requete en attente : traitement dans la boucle principale (I2C, moteurs OK ici)
    if (http_err_code) {
        int c = http_err_code; http_err_code = 0;
        http_rxlen = 0;
        if (c == 204)      http_respond(204, "No Content", "text/plain", "");
        else if (c == 405) http_respond(405, "Method Not Allowed", "text/plain", "GET only\n");
        else if (c == 431) http_respond(431, "Request Header Fields Too Large", "text/plain", "too big\n");
        else               http_respond(400, "Bad Request", "text/plain", "bad request\n");
    }
    if (http_req_pending) {
        http_req_pending = 0;
        http_rxlen = 0;
        char path[80], query[HTTP_URI_MAX];
        memcpy(path, http_path, sizeof path);
        memcpy(query, http_query, sizeof query);
        http_handle(path, query);
    }

    // flush du ring TX vers le client (jamais dans un callback lwIP)
    if (http_cli) {
        bool wrote = false;
        while (tx_t != tx_h) {
            size_t n = (tx_h > tx_t) ? (tx_h - tx_t) : (HTTP_TX_MAX - tx_t);
            if (tcp_sndbuf(http_cli) < n) break;
            if (tcp_write(http_cli, http_tx + tx_t, (u16_t)n, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
            tx_t = (tx_t + n) % HTTP_TX_MAX;
            wrote = true;
        }
        if (wrote) tcp_output(http_cli);
        // reponse complete + "Connection: close" -> on ferme cote boucle principale
        if (http_close_after && tx_t == tx_h) {
            printf("HTTP: reponse envoyee -> close\n");
            http_close_cli();
        }
    } else {
        tx_h = tx_t = 0;
        http_close_after = 0;
    }
}
=======
// httpd_min.c â€” mini serveur HTTP (port 8080) en raw lwIP, un client a la fois.
//
// REGLES lwIP (identiques a net.c, ne pas violer) :
//  - JAMAIS de tcp_write/tcp_output dans un callback lwIP : la reponse est empilee
//    dans un ring TX et envoyee par httpd_min_pump() (boucle principale core0).
//  - ne JAMAIS retourner une erreur depuis http_recv_cb (lwIP tuerait le pcb).
//  - les traitements longs/interdits en callback (I2C bat/IMU, move_set...) sont
//    faits via des flags traites dans httpd_min_pump(), comme req_dist/req_bias_cal.
//
// Endpoints (tous exigent ?token=<cfg.rover_token>, 403 sinon) :
//   GET /                     -> page HTML (form move vx vy w, stop, speed, liens)
//   GET /move?vx=&vy=&w=      -> move_set() puis {"ok":true} (ou err obstacle/lockout)
//   GET /stop                 -> moteurs_stop() puis {"ok":true}
//   GET /speed?p=<min..max>   -> speed_pct puis {"ok":true,"speed":N} (clamp cfg.speed_min/max)
//   GET /status.json          -> JSON {bat, imu, ip, ssid, mode, uptime_s, fw, rssi, lockout}
//   GET /help                 -> liste des commandes (HTTP + TCP 4242 + BLE + mDNS)
// Reponse toujours "Connection: close" : le client est ferme apres le flush.
#include "config.h"
#include "httpd_min.h"

#include "wifi.h"
#include "motors.h"
#include "sensors.h"
#include "alerts.h"     // alerts_lockout (bat_crit/tilt) : /move refuse aussi en lockout
#include "cfgstore.h"   // cfg.rover_token (token effectif, modifiable par "settoken") + cfg.speed_min/max

#include "lwip/tcp.h"
#include "lwip/ip4_addr.h"

#define HTTP_RX_MAX   1536
#define HTTP_TX_MAX   3072
#define HTTP_URI_MAX  420

static struct tcp_pcb *http_srv = NULL;
static struct tcp_pcb *http_cli = NULL;

static char http_rx[HTTP_RX_MAX];
static size_t http_rxlen = 0;

// requete parsee dans le callback, traitee dans la boucle principale
static volatile int http_req_pending = 0;
static volatile int http_err_code = 0;   // 0, ou 400/405/431 -> reponse d'erreur
static char http_path[80];
static char http_query[HTTP_URI_MAX];

// ring TX (head = ecriture, tail = lecture)
static char http_tx[HTTP_TX_MAX];
static size_t tx_h = 0, tx_t = 0;
static volatile int http_close_after = 0;

// ----------------------------- ring TX ---------------------------------------
static void tx_push(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        size_t next = (tx_h + 1) % HTTP_TX_MAX;
        if (next == tx_t) return;          // plein : on tronque (securite)
        http_tx[tx_h] = s[i];
        tx_h = next;
    }
}

static void tx_push_str(const char *s) { tx_push(s, strlen(s)); }

// ----------------------------- reponses --------------------------------------
static void http_respond(int code, const char *reason, const char *ctype, const char *body) {
    char hdr[384];
    int n = snprintf(hdr, sizeof hdr,
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %u\r\n"
                     "Cache-Control: no-store\r\n"
                     "Connection: close\r\n"
                     "Access-Control-Allow-Origin: *\r\n"
                     "Access-Control-Allow-Methods: GET, OPTIONS\r\n"
                     "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
                     "Access-Control-Max-Age: 86400\r\n\r\n",
                     code, reason, ctype, (unsigned)strlen(body));
    if (n > 0) tx_push(hdr, (size_t)n);
    tx_push_str(body);
    http_close_after = 1;
}

static void http_respond_json(int code, const char *reason, const char *json) {
    http_respond(code, reason, "application/json", json);
}

// ----------------------------- parsing ---------------------------------------
// token=<cfg.rover_token> present dans la query string (valeur terminee par & ou fin)
static bool query_has_token(const char *q) {
    const char *t = cfg.rover_token;   // token effectif (persistÃ©, "settoken")
    const char *p = strstr(q, "token=");
    if (!p) return false;
    p += 6;
    size_t i = 0;
    while (t[i] && p[i] && p[i] != '&') {
        if (t[i] != p[i]) return false;
        i++;
    }
    return t[i] == 0 && (p[i] == 0 || p[i] == '&');
}

// extrait ?key=value de la query string (valeur brute, terminee par & ou fin)
static bool qparam(const char *q, const char *key, char *out, size_t outn) {
    size_t kl = strlen(key);
    const char *p = q;
    while (p && *p) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            p += kl + 1;
            size_t i = 0;
            while (p[i] && p[i] != '&' && i < outn - 1) { out[i] = p[i]; i++; }
            out[i] = 0;
            return true;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    return false;
}

static long qint(const char *q, const char *key, long def) {
    char b[24];
    if (!qparam(q, key, b, sizeof b)) return def;
    char *e = NULL;
    long v = strtol(b, &e, 10);
    if (e == b || *e) return def;
    return v;
}

static long clamp_l(long v, long lo, long hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// ----------------------------- pages -----------------------------------------
static void page_index(void) {
    static char page[1400];
    snprintf(page, sizeof page,
        "<!doctype html><html><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>Astra Rover</title>"
        "<style>body{font-family:sans-serif;margin:1.5em}input{width:4em}"
        "form{display:inline-block;margin:.3em}</style></head><body>"
        "<h1>Astra Rover</h1>"
        "<form action=\"/move?token=%s\" method=\"get\">"
        "vx <input name=\"vx\" value=\"0\"> vy <input name=\"vy\" value=\"0\">"
        " w <input name=\"w\" value=\"0\">"
        " <input type=\"submit\" value=\"MOVE\"></form>"
        "<form action=\"/stop?token=%s\" method=\"get\">"
        "<input type=\"submit\" value=\"STOP\"></form>"
        "<form action=\"/speed?token=%s\" method=\"get\">"
        "speed %d-%d <input name=\"p\" value=\"%d\">"
        " <input type=\"submit\" value=\"SET\"></form>"
        "<p><a href=\"/status.json?token=%s\">status.json</a> | "
        "<a href=\"/help?token=%s\">help</a></p>"
        "</body></html>",
        cfg.rover_token, cfg.rover_token, cfg.rover_token,
        (int)cfg.speed_min, (int)cfg.speed_max, speed_pct, cfg.rover_token, cfg.rover_token);
    http_respond(200, "OK", "text/html; charset=utf-8", page);
}

static void page_help(void) {
    static const char *h =
        "Astra Rover â€” commandes\n"
        "\n"
        "HTTP port 8080 (?token=<ROVER_TOKEN> obligatoire sur chaque requete, 403 sinon) :\n"
        "  GET /                  page de pilotage (form move/stop/speed)\n"
        "  GET /move?vx=&vy=&w=   move_set(vx,vy,w) [-100..100] -> {\"ok\":true}\n"
        "  GET /stop              arret moteurs -> {\"ok\":true}\n"
        "  GET /speed?p=15..40    vitesse en % -> {\"ok\":true,\"speed\":N}\n"
        "  GET /status.json       {\"ok\",\"bat\",\"imu\",\"ip\",\"ssid\",\"mode\",\"uptime_s\",\"fw\"}\n"
        "  GET /help              cette liste\n"
        "\n"
        "TCP port 4242 / BLE NUS / console USB (1ere ligne : auth <token>, reponse \"ok auth\") :\n"
        "  ping | help | stop | speed [min..max] | move vx vy w | mot m1 m2 m3 m4\n"
        "  telemetry 1|0 | imu | dist | scan | scan_start | scan_stop | pinscan\n"
        "  i2csc | i2cr <adr_hex> <reg> [len] | bat | bias | diag | status\n"
        "  odo [reset] | go <m> | turn <deg> | stall | time\n"
        "  log start|stop|status|dump|erase | rec <nom>|rec stop | play <nom>\n"
        "  macro list|del|save|load|erase | settoken <t> | wifi list|add|del\n"
        "  set <cle> <v> | get [cle] | conf save|reset | reboot | bootloader | flash <len> (OTA)\n"
        "\n"
        "BLE : annonce \"AstraRover\", NUS 6E400001-B5A3-F393-E0A9-E50E24DCCA9E (client_ble.py)\n"
        "mDNS : astra-rover.local, service _rover._tcp port 4242\n";
    http_respond(200, "OK", "text/plain; charset=utf-8", h);
}

static void page_status(void) {
    static char b[640];
    char bat_s[12], imu_s[96];
    float bat = lire_batterie_v();            // I2C0, OK ici (boucle principale)
    if (bat < 0) strcpy(bat_s, "null");
    else snprintf(bat_s, sizeof bat_s, "%.1f", bat);

    int16_t im[7];
    if (lire_imu(im) == 0)                    // I2C1, idem
        snprintf(imu_s, sizeof imu_s, "[%d,%d,%d,%d,%d,%d,%d]",
                 im[0], im[1], im[2], im[3], im[4], im[5], im[6]);
    else strcpy(imu_s, "null");

    char ip_s[16] = "0.0.0.0";
    if (netif_default) {
        const ip4_addr_t *ip = netif_ip4_addr(netif_default);
        if (ip) ip4addr_ntoa_r(ip, ip_s, sizeof ip_s);
    }
    snprintf(b, sizeof b,
             "{\"ok\":true,\"bat\":%s,\"imu\":%s,\"ip\":\"%s\",\"ssid\":\"%s\","
             "\"mode\":\"%s\",\"uptime_s\":%lu,\"fw\":\"%s\","
             "\"rssi\":%d,\"lockout\":%d}",
             bat_s, imu_s, ip_s, wifi_ssid_courant(),
             wifi_mode_sta ? "sta" : "ap",
             (unsigned long)(time_us_32() / 1000000), FW_VERSION,
             wifi_rssi_dbm(), alerts_lockout() ? 1 : 0);
    http_respond_json(200, "OK", b);
}

// ----------------------------- handler (boucle principale) -------------------
static void http_handle(const char *path, const char *query) {
    // Auth HTTP obligatoire : le port 8080 peut etre expose via un relais public.
    if (!query_has_token(query)) {
        printf("HTTP: 403 auth (path=%s)\n", path);
        http_respond_json(403, "Forbidden", "{\"ok\":false,\"err\":\"auth\"}");
        return;
    }

    if (!strcmp(path, "/") || !strcmp(path, "/index.html")) {
        page_index();
    } else if (!strcmp(path, "/move")) {
        if (alerts_lockout()) {
            // lockout (bat_crit ou tilt) : mouvement refuse, moteurs a 0
            moteurs_stop();
            http_respond_json(200, "OK", "{\"ok\":false,\"err\":\"lockout\"}");
        } else {
            long vx = clamp_l(qint(query, "vx", 0), -100, 100);
            long vy = clamp_l(qint(query, "vy", 0), -100, 100);
            long w  = clamp_l(qint(query, "w", 0), -100, 100);
            int gvx = (int)vx, gvy = (int)vy, gw = (int)w;
            if (collision_gate_move(&gvx, &gvy, &gw) == 0) {
                printf("HTTP: move bloque (obstacle %.0f cm)\n", obstacle_cm());
                http_respond_json(200, "OK", "{\"ok\":false,\"err\":\"obstacle\"}");
            } else {
                move_set(gvx, gvy, gw);
                dernier_move = time_us_32();     // dead-man 3 s
                http_respond_json(200, "OK", "{\"ok\":true}");
            }
        }
    } else if (!strcmp(path, "/stop")) {
        moteurs_stop();
        dernier_move = time_us_32();
        http_respond_json(200, "OK", "{\"ok\":true}");
    } else if (!strcmp(path, "/speed")) {
        long p = clamp_l(qint(query, "p", speed_pct), cfg.speed_min, cfg.speed_max);  // meme clamp que TCP "speed"
        speed_pct = (int)p;
        char b[48];
        snprintf(b, sizeof b, "{\"ok\":true,\"speed\":%d}", (int)p);
        http_respond_json(200, "OK", b);
    } else if (!strcmp(path, "/status.json")) {
        page_status();
    } else if (!strcmp(path, "/help")) {
        page_help();
    } else {
        http_respond_json(404, "Not Found", "{\"ok\":false,\"err\":\"not_found\"}");
    }
}

// ----------------------------- callbacks lwIP --------------------------------
static void http_cli_reset_state(void) {
    http_rxlen = 0;
    http_req_pending = 0;
    http_err_code = 0;
    tx_h = tx_t = 0;
    http_close_after = 0;
}

static void http_close_cli(void) {
    if (!http_cli) return;
    struct tcp_pcb *p = http_cli;
    http_cli = NULL;
    tcp_arg(p, NULL);
    tcp_recv(p, NULL);
    tcp_err(p, NULL);
    tcp_poll(p, NULL, 0);
    if (tcp_close(p) != ERR_OK) tcp_abort(p);
    http_cli_reset_state();
}

static err_t http_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (!p) {                                  // FIN du client
        if (tpcb == http_cli) http_close_cli();
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        if (tpcb == http_cli) { http_cli = NULL; http_cli_reset_state(); }
        return ERR_OK;
    }
    if (tpcb != http_cli) {                    // pcb residuel : on jette
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    // une requete est deja en attente (ou connexion deja marquee) : on ignore le reste
    if (http_req_pending || http_err_code) {
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    for (struct pbuf *q = p; q; q = q->next) {
        size_t room = sizeof(http_rx) - 1 - http_rxlen;
        size_t n = q->len < room ? q->len : room;
        memcpy(http_rx + http_rxlen, q->payload, n);
        http_rxlen += n;
    }
    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    http_rx[http_rxlen] = 0;

    char *end = strstr(http_rx, "\r\n\r\n");
    if (!end) {
        if (http_rxlen >= sizeof(http_rx) - 1) http_err_code = 431;
        return ERR_OK;
    }
    *end = 0;   // on ne parse que la ligne de requete (GET sans body)

    char method[8] = {0}, uri[HTTP_URI_MAX] = {0};
    if (sscanf(http_rx, "%7s %419s", method, uri) != 2) { http_err_code = 400; return ERR_OK; }
    if (strcmp(method, "OPTIONS") == 0) { http_err_code = 204; return ERR_OK; }  // preflight CORS
    if (strcmp(method, "GET") != 0) { http_err_code = 405; return ERR_OK; }

    char *qm = strchr(uri, '?');
    if (qm) {
        *qm = 0;
        strncpy(http_query, qm + 1, sizeof(http_query) - 1);
        http_query[sizeof(http_query) - 1] = 0;
    } else {
        http_query[0] = 0;
    }
    strncpy(http_path, uri, sizeof(http_path) - 1);
    http_path[sizeof(http_path) - 1] = 0;
    http_req_pending = 1;      // traite par httpd_min_pump() hors callback lwIP
    return ERR_OK;
}

static void http_err_cb(void *arg, err_t err) {
    (void)err;
    // RST/timeout : pcb deja desalloue par lwIP, on ne reset que si c'est le client courant
    if (arg && arg == (void *)http_cli) {
        http_cli = NULL;
        http_cli_reset_state();
    }
}

static err_t http_accept_cb(void *arg, struct tcp_pcb *newpcb, err_t err) {
    (void)arg;
    if (err != ERR_OK) {
        if (newpcb) tcp_close(newpcb);
        return ERR_VAL;
    }
    if (http_cli) {                            // un seul client HTTP a la fois
        printf("HTTP: nouveau client -> remplace l'ancien\n");
        http_close_cli();
    }
    http_cli = newpcb;
    tcp_arg(newpcb, newpcb);                   // identite pour http_err_cb
    tcp_recv(newpcb, http_recv_cb);
    tcp_err(newpcb, http_err_cb);
    tcp_poll(newpcb, NULL, 0);
    tcp_nagle_disable(newpcb);
    http_cli_reset_state();
    return ERR_OK;
}

// ----------------------------- API -------------------------------------------
void httpd_min_init(void) {
    if (http_srv) return;
    struct tcp_pcb *lpcb = tcp_new();
    if (lpcb && tcp_bind(lpcb, IP_ADDR_ANY, HTTP_PORT) == ERR_OK) {
        http_srv = tcp_listen(lpcb);
        if (!http_srv && lpcb) tcp_close(lpcb);   // listen a rendu NULL : liberer lpcb
    } else {
        if (lpcb) tcp_close(lpcb);
    }
    if (!http_srv) { printf("HTTP: bind/listen fail port %d\n", HTTP_PORT); return; }
    tcp_accept(http_srv, http_accept_cb);
    printf("HTTP: serveur pret port %d\n", HTTP_PORT);
}

void httpd_min_reset(void) {
    http_close_cli();
    if (http_srv) {
        struct tcp_pcb *p = http_srv;
        http_srv = NULL;
        if (tcp_close(p) != ERR_OK) tcp_abort(p);   // sinon port 8080 reste bindÃ©
    }
}

void httpd_min_pump(void) {
    if (!http_srv) httpd_min_init();           // re-cree le listen si perdu (hard recover)

    // requete en attente : traitement dans la boucle principale (I2C, moteurs OK ici)
    if (http_err_code) {
        int c = http_err_code; http_err_code = 0;
        http_rxlen = 0;
        if (c == 204)      http_respond(204, "No Content", "text/plain", "");
        else if (c == 405) http_respond(405, "Method Not Allowed", "text/plain", "GET only\n");
        else if (c == 431) http_respond(431, "Request Header Fields Too Large", "text/plain", "too big\n");
        else               http_respond(400, "Bad Request", "text/plain", "bad request\n");
    }
    if (http_req_pending) {
        http_req_pending = 0;
        http_rxlen = 0;
        char path[80], query[HTTP_URI_MAX];
        memcpy(path, http_path, sizeof path);
        memcpy(query, http_query, sizeof query);
        http_handle(path, query);
    }

    // flush du ring TX vers le client (jamais dans un callback lwIP)
    if (http_cli) {
        bool wrote = false;
        while (tx_t != tx_h) {
            size_t n = (tx_h > tx_t) ? (tx_h - tx_t) : (HTTP_TX_MAX - tx_t);
            if (tcp_sndbuf(http_cli) < n) break;
            if (tcp_write(http_cli, http_tx + tx_t, (u16_t)n, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
            tx_t = (tx_t + n) % HTTP_TX_MAX;
            wrote = true;
        }
        if (wrote) tcp_output(http_cli);
        // reponse complete + "Connection: close" -> on ferme cote boucle principale
        if (http_close_after && tx_t == tx_h) {
            printf("HTTP: reponse envoyee -> close\n");
            http_close_cli();
        }
    } else {
        tx_h = tx_t = 0;
        http_close_after = 0;
    }
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
