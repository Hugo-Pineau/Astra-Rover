<<<<<<< HEAD
// net.c â€” serveur TCP raw lwIP (NO_SYS=1, API raw) + protocole texte '\n'
//          + canal de secours BLE (ble.c) + console locale USB CDC
//          + securite d'acces (lockout anti-bruteforce, rate-limit)
//          + arret d'urgence physique BOOTSEL.
// FUSION _work/integration de tous les chantiers :
//   p-secu    : LINE_USB console, lockout auth, rate-limit, help, BOOTSEL
//   p-ble     : SRC_TCP/SRC_BLE, auth_ok[] par source, cmd_handle_line, send_line_all
//   p-odo     : req_go/req_turn, odo/odo reset/go/turn/stall
//   p-alertes : req_status, alerts_poll, err lockout sur move/mot
//   p-conf    : req_cfg_save, settoken/wifi/set/get/conf, token = cfg.rover_token
//   p-logbox  : log*/rec/play/macro*/time, net_exec_line, macro_rec_hook
//   p-netplus : httpd_min_pump dans la boucle
//   p-tests   : hooks HOST_TEST (compiles uniquement avec -DHOST_TEST)
//
// Protocole (port 4242 TCP, BLE NUS, console USB ; lignes texte '\n') :
//   auth <token>  -> "ok auth" ; AUTH_MAX_FAILS echecs consecutifs -> "err lockout <s>"
//                    pendant AUTH_LOCKOUT_S (60 s), toute tentative refusee (meme bon token) ;
//                    compteur remis a 0 apres "ok auth" ; drop apres echec.
//                    Auth OBLIGATOIRE sur TCP et BLE, PAS sur la console USB (confiance physique).
//                    Le lockout partage TCP+BLE et survit a la deconnexion.
//   (rate-limit : max RATE_MAX_PER_S commandes/s par canal TCP/BLE, sinon "err rate")
//   ping                 -> pong
//   help                 -> liste des commandes
//   stop                 -> arret moteurs immediat (+ abandon go/turn en cours)
//   speed [min..max]     -> "speed <p>" (clamp = cfg.speed_min..cfg.speed_max, p-conf)
//   move vx vy w         -> mecanum [-100..100], anti-collision actif, "err obstacle"/"err lockout"
//   mot m1 m2 m3 m4      -> canaux directs [-3600..3600] -> "mot ok" ("err obstacle"/"err lockout")
//   telemetry 1|0        -> flux "tl ..." toutes les 50 ms (fan-out TCP+BLE via send_line_all)
//   imu                  -> imu ax ay az temp gx gy gz   (None si bus KO)
//   dist                 -> dist <cm> (ultrason SRF05, None si timeout) [HORS callback : req_dist]
//   scan                 -> scan_begin + 19x "pt <angle> <cm|None>" + scan_end
//   scan_start/scan_stop -> balayage continu / arret
//   pinscan              -> recherche paire TRIG/ECHO -> "pinscan: ..."
//   i2csc                -> "i2csc: 0:26 1:68 ..."
//   i2cr <adr_hex> <reg> [len] -> "i2cr <adr> <reg>: ..."
//   bat                  -> "bat <V>" | "bat None"
//   bias                 -> calibration biais IMU au repos (~10 s) -> "bias ..." [HORS callback]
//   diag                 -> diag wd=... ota_code=... magic=... match=...
//   status               -> status uptime_s=.. wifi=.. ssid=.. ip=.. bat=.. temp_c=.. tilt=.. lockout=.. ota=..
//                           [HORS callback : alerts_status_line appelle ota_diag_line, CRC ~100 ms]
//   odo                  -> "odo <c0> <c1> <c2> <c3> <dist_m>" ; "odo reset" -> "odo reset ok"
//   go <m>               -> avance/recule de m m, arret auto encodeurs -> "go_end <m>" [HORS callback]
//   turn <deg>           -> rotation sur place -> "turn_end <deg>" [HORS callback]
//   stall                -> "stall <n>" (nb de blocages detectes ; "warn stall" en direct)
//   time                 -> "time <ts_ms> synced=<0|1> iso=<...>" (RTC+SNTP)
//   log start|stop|status|dump|erase   -> black box flash : "log on" / "log off recs=<n>" /
//                           "log status ..." / flux "log ..."+"log_end" / "log erased sectors=15"
//   rec <nom> | rec stop -> "ok rec <nom>" / "ok rec_stop n=<n>" (enregistre mot/move/speed/stop)
//   play <nom>           -> "ok play <nom> n=<n>" ... "play_end <nom>"
//   macro list|del <nom>|save|load|erase -> "macro <nom> n=<n>"...+"macro_end" / "ok macro_*"
//   settoken <t>         -> change le token (RAM+flash) -> "ok settoken"
//   wifi list|add <ssid> <pass>|del <ssid> -> "wifi <i> <ssid>"...+"ok wifi_list" / "ok wifi_add"/"ok wifi_del"
//   set <cle> <v>        -> speed_min|speed_max|bat_warn_v|bat_crit_v|tilt_threshold_g|anti_patinage
//                           |powersave (0|1|2)|powersave_auto (0|1)
//                           -> "ok set <cle> <v>" (persistÃ© flash)
//   powersave [off|min|perf] -> "powersave <mode>" (PM CYW43, persistÃ©, OPT-IN CALIBRAGE 5c)
//   sleep [s]            -> "sleep <s>" puis sleep logiciel (1..3600 s) -> "wake"
//   get [cle]            -> "cfg <cle> <v>"... + "ok get" ("err unknown_key" si cle inconnue)
//   conf save|reset      -> "ok conf_save" / "ok conf_reset" (persistÃ© flash / retour usine)
//   reboot               -> bye + reboot
//   bootloader           -> BOOTSEL (reset_usb_boot) : flash USB sans bouton
//   flash <len>          -> OTA : "ready", <len> octets binaires, "ok <crc>" ;
//                           puis "reboot" applique l'OTA au boot.
//                           Si une cle Ed25519 est embarquee (OTA_ED25519_PUB) et
//                           cfg.ota_allow_unsigned==0 -> "err need_sign" (q-otasign)
//   flashs <len> <sig>   -> OTA SIGNEE (q-otasign) : sig = 128 car. hex (Ed25519 sur
//                           SHA-512 de l'image). Pass 1 : "ready", <len> octets recus
//                           et HASHES SEULEMENT (aucune ecriture flash), puis
//                           "ok_sig" (signature OK -> erase slot B + "ready" ->
//                           le client RENVOIE <len> octets -> "ok <crc>") ou
//                           "ko badsig" (AUCUNE ecriture flash, slot B inchange).
//                           len invalide -> "ko too_big" ; sig invalide -> "err bad_args" ;
//                           cle non definie -> "err no_key".
//
// REGLES lwIP (ne pas violer) :
//  - JAMAIS de tcp_write/tcp_output dans un callback : send_line empile, tx_flush envoie.
//  - ne JAMAIS retourner une erreur depuis tcp_recv_cb (lwIP tuerait le pcb).
//  - fermer le bon pcb (tpcb du callback), tcp_arg/recv/err/poll a NULL avant tcp_close.
//  - aucun busy-wait bloquant dans un callback lwIP : les traitements longs
//    (req_dist, req_bias_cal, req_go/turn, req_status, req_cfg_save, req_log_*,
//    req_macro_*, req_ota_len) sont des flags traites dans la boucle principale.
#include "config.h"
#include "net.h"
#include "ota.h"
#include "sensors.h"
#include "wifi.h"
#include "led.h"
#include "motors.h"
#include "odo.h"        // req_go/req_turn, odo_abort, odo_do_go/turn, odo_stall_check
#include "alerts.h"     // alerts_lockout, alerts_poll, alerts_status_line, req_status
#include "cfgstore.h"   // cfg (token, seuils), cfg_save
#include "clock.h"      // RTC/SNTP : time, clock_poll
#include "blackbox.h"   // log start/stop/dump/erase/status, bb_tick, req_log_*
#include "macro.h"      // rec/play/macro, macro_play_tick, req_macro_*
#include "httpd_min.h"  // httpd_min_pump : mini HTTP 8080 (meme boucle core0)
#include "ble.h"        // canal BLE (ROVER_BLE=0 -> tout compile sans)
#include "tls.h"        // canal TLS 4243 (ROVER_TLS=0 -> tout compile sans, tls.h vide)
#include "bootsel.h"    // BOOTSEL e-stop
#include "power.h"      // q-lowpower : vbus, PM CYW43, powersave_auto, sleep

struct tcp_pcb *srv_pcb = NULL;
struct tcp_pcb *cli_pcb = NULL;
volatile int req_reboot = 0;
static volatile int auth_ok[NB_SRC];  // par source (TCP/BLE/USB/TLS) : 1 apres "auth <token>"
static volatile int req_drop[NB_SRC]; // par source : 1 = deconnecter apres flush (auth KO)
static int cur_src = SRC_TCP;      // source courante (sticky) des reponses send_line()

// lockout anti-bruteforce : les echecs persistent ENTRE les clients et entre
// TCP/BLE (c'est le but) ; remis a 0 apres un "ok auth".
static int auth_fail_count = 0;          // echecs d'auth consecutifs
static uint32_t auth_lockout_until = 0;  // 0 = pas de lockout actif

// rate-limit : fenetre glissante d'exactement RATE_MAX_PER_S commandes / 1 s, par canal
// [0]=SRC_TCP [1]=SRC_BLE [2]=SRC_TLS (SRC_USB non limite) â€” PARTAGE sur tous les
// canaux distants (q-tls : le canal TLS a son propre ring, meme borne).
static uint32_t rate_ring[3][RATE_MAX_PER_S];
static int rate_n[3] = {0, 0, 0}, rate_pos[3] = {0, 0, 0};
static int rate_idx(int src) { return src == SRC_TCP ? 0 : (src == SRC_BLE ? 1 : 2); }

static char rxbuf[4096];
static size_t rxlen = 0;
static uint32_t dernier_rx = 0;
static volatile int req_dist = 0;      // mesure ultrason differee (hors callback)
static volatile int req_go = 0;        // "go <m>" differe : boucle fermee encodeurs, hors callback
static volatile double req_go_m = 0.0;
static volatile int req_turn = 0;      // "turn <deg>" differe : rotation encodeurs + gyro Z
static volatile double req_turn_deg = 0.0;
static volatile int telemetry_on = 0;  // 1 = envoie des lignes brutes "tl ..." toutes les 50 ms
static volatile long req_ota_len = 0;  // flash <len> differe (park core1 hors callback)
static volatile long req_ota_sig_len = 0;  // flashs <len> <sig> differe (pass 1 hash seule, AUCUNE flash)
static uint8_t req_ota_sig[64];            // signature recue avec "flashs"
static volatile int req_pinscan = 0;   // pinscan differe (~1 s, JAMAIS dans un callback lwIP)
static volatile int req_i2csc = 0;     // scan bus I2C differe (224 x ~1 ms, hors callback)
static volatile int req_diag = 0;      // diag differe (CRC 520 Ko, hors callback)
static volatile uint32_t req_sleep_s = 0;  // q-lowpower : "sleep <s>" differe (bloque la boucle
                                            // principale, watchdog nourri dans power_do_sleep)
static volatile int in_recv = 0;       // garde anti-reentrance de tcp_recv_cb
// staging : octets binaires recus dans le MEME segment que "flash <len>\n"
static uint8_t ota_pre[1024];
static size_t  ota_pre_len = 0;

// file circulaire 8 x 192 : on ne perd rien si tcp_write -> ERR_MEM
// (192 = la ligne "status" complete tient meme avec un long ssid + vbus=/pm=)
static char tx_fifo[8][192];
static int tx_head = 0, tx_tail = 0;

// programme une sauvegarde flash de la config (p-conf) : faite dans la boucle
// principale, hors callback lwIP (park core1 + erase/program, watchdog nourri
// dans cfg_save), puis envoie resp si OK ("err flash" sinon).
static volatile int req_cfg_save = 0;
static char cfg_save_resp[96];

static void cfg_schedule_save(const char *resp) {
    strncpy(cfg_save_resp, resp, sizeof cfg_save_resp - 1);
    cfg_save_resp[sizeof cfg_save_resp - 1] = 0;
    req_cfg_save = 1;
}

void send_line(const char *s) {
    // console USB locale : la source de la ligne en cours est USB -> reponse en printf
    if (cur_src == SRC_USB) { fputs(s, stdout); return; }
#if ROVER_BLE
    if (cur_src == SRC_BLE) { ble_send_line(s); return; }
#endif
#if ROVER_TLS
    if (cur_src == SRC_TLS) { tls_send_line(s); return; }   // canal TLS 4243 (tls.c)
#endif
    // TCP (defaut) : fifo, jamais de tcp_write en callback
    int next = (tx_head + 1) % 8;
    if (next != tx_tail) {
        strncpy(tx_fifo[tx_head], s, 191);
        tx_fifo[tx_head][191] = 0;
        tx_head = next;
    }
}

// Fan-out telemetrie : vers tous les canaux distants connectes ET authentifies
// (fifo TCP si client TCP ; notify BLE si central BLE connecte + auth_ok[SRC_BLE]).
// La console USB locale n'est pas noyee (elle ne recoit que les reponses a ses
// propres commandes, via send_line).
void send_line_all(const char *s) {
    if (cli_pcb && auth_ok[SRC_TCP]) {   // C7 : jamais de telemetrie a un pair non authentifie
        int next = (tx_head + 1) % 8;
        if (next != tx_tail) {
            strncpy(tx_fifo[tx_head], s, 191);
            tx_fifo[tx_head][191] = 0;
            tx_head = next;
        }
    }
#if ROVER_BLE
    if (ble_is_connected() && auth_ok[SRC_BLE]) ble_send_line(s);
#endif
#if ROVER_TLS
    if (tls_is_connected() && auth_ok[SRC_TLS]) tls_send_line(s);   // C7 : jamais a un pair TLS non auth
#endif
}

static bool tx_room(void) { return ((tx_head + 1) % 8) != tx_tail; }

void tx_flush(void) {
    if (!cli_pcb) { tx_head = tx_tail = 0; return; }
    while (cli_pcb && tx_tail != tx_head) {
        const char *s = tx_fifo[tx_tail];
        err_t e = ERR_OK;
        if (tcp_sndbuf(cli_pcb) >= strlen(s))
            e = tcp_write(cli_pcb, s, strlen(s), TCP_WRITE_FLAG_COPY);
        if (e == ERR_OK) {
            tcp_output(cli_pcb);
            tx_tail = (tx_tail + 1) % 8;
        } else if (e == ERR_MEM) {
            break;                            // temporaire : reessai au prochain tour
        } else {
            tx_tail = (tx_tail + 1) % 8;       // erreur definitive : ligne perdue, pas de blocage
        }
    }
}

static void rate_reset(int src) {
    if (src == SRC_USB) return;   // USB local : pas de rate-limit
    int i = rate_idx(src);
    rate_n[i] = 0; rate_pos[i] = 0;
}

// Fenetre glissante 1 s : autorise si moins de RATE_MAX_PER_S commandes
// ont ete acceptees dans la derniere seconde (par canal).
static bool rate_allow(int src) {
    if (src == SRC_USB) return true;   // USB local : pas de rate-limit
    int i = rate_idx(src);
    uint32_t now = time_us_32();
    if (rate_n[i] == RATE_MAX_PER_S && (int32_t)(now - rate_ring[i][rate_pos[i]]) < 1000000)
        return false;   // ring plein et le plus vieux est < 1 s -> 21e commande en 1 s
    rate_ring[i][rate_pos[i]] = now;
    rate_pos[i] = (rate_pos[i] + 1) % RATE_MAX_PER_S;
    if (rate_n[i] < RATE_MAX_PER_S) rate_n[i]++;
    return true;
}

int net_any_client(void) {
#if ROVER_BLE
    if (ble_is_connected()) return 1;
#endif
#if ROVER_TLS
    if (tls_is_connected()) return 1;
#endif
    return cli_pcb != NULL;
}

// q-lowpower : 1 si un mouvement/OTA est en cours ou en attente (go/turn/OTA,
// y compris la pass 1 "flashs" qui hashe) : le mode auto power-save ne
// s'engage pas pendant (consigne "pas de go/turn en cours").
int net_move_busy(void) {
    return req_go || req_turn || ota_mode || ota_erasing_now() || ota_hash_mode;
}

// Scan des deux bus I2C, borne et decoupe en lignes < 160 o, SOUS le mutex I2C0
// (core1 partage I2C0 avec les moteurs). A appeler UNIQUEMENT hors callback lwIP
// (224 x i2c_read_timeout_us ~ 224 ms). Fix C8 : l'ancien code faisait
// "sizeof b - p" en size_t -> snprintf NON borne si le bus ACK en masse.
static void i2c_scan_line(void) {
    char b[160];
    motors_i2c_lock();
    int p = snprintf(b, sizeof b, "i2csc:");
    for (int bus = 0; bus < 2; bus++) {
        i2c_inst_t *ii = bus == 0 ? i2c0 : i2c1;
        for (int adr = 0x08; adr < 0x78; adr++) {
            uint8_t d;
            int r = i2c_read_timeout_us(ii, adr, &d, 1, false, 1000);
            if (r < 0) continue;                                  // pas de device
            if (p > (int)sizeof b - 8) {                          // garde anti-debordement
                motors_i2c_unlock();
                send_line(b);
                motors_i2c_lock();
                p = snprintf(b, sizeof b, "i2csc:");
            }
            p += snprintf(b + p, sizeof b - (size_t)p, " %d:%02x", bus, adr);
        }
    }
    motors_i2c_unlock();
    snprintf(b + p, sizeof b - (size_t)p, "\n");
    send_line(b);
}

void client_oublie(void) {
    cli_pcb = NULL;
    auth_ok[SRC_TCP] = 0;
    req_drop[SRC_TCP] = 0;
    rxlen = 0;
    tx_head = tx_tail = 0;
    rate_reset(SRC_TCP);             // rate-limit : par client TCP
    req_go = 0; req_turn = 0;        // abandon des deplacements en boucle fermee
    odo_abort = 1;
    telemetry_on = 0;                // C7 : plus de fuite de "tl" vers le prochain client
    req_ota_len = 0;                 // sinon un "flash" orphelin parque core1 sans client
    req_ota_sig_len = 0;             // idem pour "flashs" (ota_abort arrete la pass 1 hash)
    req_dist = 0; req_pinscan = 0; req_i2csc = 0; req_diag = 0; req_bias_cal = 0;
    req_sleep_s = 0;                 // q-lowpower : pas de sleep orphelin sans client
    ota_pre_len = 0;
    // PAS de reset de auth_fail_count / auth_lockout_until : le lockout
    // anti-bruteforce doit survivre a la deconnexion du client.
    scan_stop_all_silent();      // stoppe le scan sans repondre (pas de client)
    ota_abort();                 // arrete l'erase slot B en cours AVANT de reveiller core1
    core1_pause = 0;             // reveille core1 si parque (OTA interrompue)
    __compiler_memory_barrier();
    __sev();
    moteurs_stop();              // plus de client -> moteurs a 0
    // black box / macros : annule dump en cours et ops flash differees ; le log
    // lui-meme (bb_active) continue â€” c'est une black box, il survit au client.
    bb_dump_stop();
    macro_rec_stop_silent();
    macro_play_stop_silent();
    req_log_erase = req_log_dump = 0;
    req_macro_save = req_macro_erase = 0;
    led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
    printf("Client perdu -> STOP moteurs\n");
}

void client_perdu(void) {
    if (cli_pcb) {
        struct tcp_pcb *p = cli_pcb;
        tcp_arg(p, NULL);
        tcp_recv(p, NULL);
        tcp_err(p, NULL);
        tcp_poll(p, NULL, 0);
        if (tcp_close(p) != ERR_OK) tcp_abort(p);
    }
    client_oublie();
}

// --- etat du canal BLE (appele par ble.c) ---
void net_ble_reset(void) {
    auth_ok[SRC_BLE] = 0;
    req_drop[SRC_BLE] = 0;
    rate_reset(SRC_BLE);
    req_go = 0; req_turn = 0;   // abandon go/turn en cours sur perte du canal BLE
    odo_abort = 1;
}

int net_ble_consume_drop(void) {
    if (req_drop[SRC_BLE]) { req_drop[SRC_BLE] = 0; return 1; }
    return 0;
}

// ----------------------------- wrapper rate-limit generique --------------------
// Applique rate_allow(src) puis cmd_handle_line(line, src) ; "err rate" sinon.
// Utilise par tls.c (SRC_TLS) comme handle_line_tcp l'est pour SRC_TCP.
void net_handle_line_remote(char *line, int src) {
    if (!rate_allow(src)) {
        cur_src = src;
        send_line("err rate\n");   // au-dela : commande ignoree
        return;
    }
    cmd_handle_line(line, src);
}

// 1 si une reception OTA ("flash <len>"/"flashs <len> <sig>") est en attente dans
// la boucle principale : le canal qui vient de parser la ligne doit stage le
// binaire qui suit dans le meme segment (ota_pre cote canal).
int net_req_ota_pending(void) { return req_ota_len != 0 || req_ota_sig_len != 0; }

// ----------------------------- etat du canal TLS (tls.c) -----------------------
#if ROVER_TLS
void net_tls_reset(void) {
    auth_ok[SRC_TLS] = 0;
    req_drop[SRC_TLS] = 0;
    rate_reset(SRC_TLS);
    req_go = 0; req_turn = 0;   // abandon go/turn en cours sur perte du canal TLS
    odo_abort = 1;
}

int net_tls_consume_drop(void) {
    if (req_drop[SRC_TLS]) { req_drop[SRC_TLS] = 0; return 1; }
    return 0;
}

void net_tls_accepted(void) {
    cur_src = SRC_TLS;
    net_tls_reset();
    send_line("hello\n");   // le client doit repondre "auth <ROVER_TOKEN>"
}
#endif

// ----------------------------- protocole texte --------------------------------
// comparaison du token (simple ; le token est un secret partage, pas un hash)
static bool token_eq(const char *s) {
    const char *t = cfg.rover_token;   // token courant (modifiable par "settoken", persiste par cfgstore)
    size_t i = 0;
    while (t[i] && s[i]) { if (t[i] != s[i]) return false; i++; }
    return t[i] == 0 && s[i] == 0;
}

// ----------------------------- commande help ----------------------------------
static void cmd_help(void) {
    static const char *h[] = {
        "help: commandes (TCP 4242 + TLS 4243 si ROVER_TLS + BLE NUS + console USB ; auth requise sur TCP/TLS/BLE)",
        "auth <token>     auth TCP/BLE ; 5 echecs -> err lockout <s> (60 s)",
        "ping             -> pong",
        "stop             arret moteurs immediat (+ abandon go/turn)",
        "speed [min..max] vitesse % -> speed <p> (clamp cfg.speed_min..max)",
        "move vx vy w     mecanum [-100..100] (anti-collision actif)",
        "mot m1 m2 m3 m4  canaux directs [-3600..3600] -> mot ok",
        "telemetry 1|0    flux 'tl ...' toutes les 50 ms (TCP+BLE) -> telemetry on|off",
        "imu              -> imu ax ay az temp gx gy gz | imu None",
        "dist             -> dist <cm> | dist None (SRF05)",
        "scan             -> scan_begin, pt <angle> <cm|None> x19, scan_end",
        "scan_start       balayage continu ; scan_stop -> scan_end",
        "pinscan          recherche paire TRIG/ECHO -> pinscan: ...",
        "i2csc            -> i2csc: <bus>:<adr> ...",
        "i2cr <adr_hex> <reg> [len]  lecture reg I2C0 -> i2cr <adr> <reg>: ...",
        "bat              -> bat <V> | bat None",
        "bias             calibration biais IMU au repos ~10 s -> bias ...",
        "diag             -> diag wd=.. ota_code=.. magic=.. match=..",
        "status           -> status uptime_s=.. wifi=.. ssid=.. ip=.. bat=.. temp_c=.. tilt=.. lockout=.. ota=..",
        "odo [reset]      -> odo c0 c1 c2 c3 dist_m | odo reset ok",
        "go <m>           avance/recule de m m -> go_end <m> (err obstacle si < 25 cm)",
        "turn <deg>       rotation sur place -> turn_end <deg>",
        "stall            -> stall <n> (blocages detectes ; warn stall en direct)",
        "time             -> time <ts_ms> synced=<0|1> iso=<...>",
        "log start|stop|status|dump|erase  black box -> log on / log off recs=n / log status ... / log ... log_end / log erased sectors=15",
        "rec <nom>|rec stop   enregistre mot/move/speed/stop -> ok rec <nom> / ok rec_stop n=<n>",
        "play <nom>           rejoue -> ok play <nom> n=<n> ... play_end <nom>",
        "macro list|del <nom>|save|load|erase -> macro <nom> n=<n> ... macro_end / ok macro_*",
        "settoken <t>     nouveau token (RAM+flash) -> ok settoken",
        "wifi list|add <ssid> <pass>|del <ssid> -> wifi <i> <ssid> ... ok wifi_*",
        "set <cle> <v>    speed_min|speed_max|bat_warn_v|bat_crit_v|tilt_threshold_g|anti_patinage|powersave|powersave_auto|ota_allow_unsigned -> ok set <cle> <v>",
        "get [cle]        -> cfg <cle> <v> ... ok get",
        "conf save|reset  persiste la config en flash / retour usine -> ok conf_save|ok conf_reset",
        "powersave [off|min|perf]  PM CYW43 -> powersave <mode> (persiste ; OPT-IN, freezes connus CALIBRAGE 5c ; off=NONE_PM defaut)",
        "sleep [s]        sleep logiciel 1..3600 s (moteurs stop, PM max, CPU 48 MHz) -> sleep <s> puis wake ; OPT-IN",
        "flash <len>      OTA : ready + <len> octets + ok <crc> ; reboot applique (err need_sign si cle Ed25519 definie et ota_allow_unsigned=0)",
        "flashs <len> <sig_hex128>  OTA signÃ©e : ready + <len> octets (hash seul) + ok_sig|ko badsig, puis ready + <len> octets + ok <crc>",
        "reboot           -> bye + redemarrage",
        "bootloader       -> bootloader + reset BOOTSEL (flash USB)",
        "help             cette liste",
        NULL
    };
    for (int i = 0; h[i]; i++) {
        char b[160];
        snprintf(b, sizeof b, "%s\n", h[i]);
        send_line(b);
    }
}

// ----------------------------- parser commun ----------------------------------
// Appelable hors contexte TCP (BLE, console USB) : cur_src decide du puits de
// send_line (fifo TCP / notify BLE / printf USB). Modifie "line" (strtok).
static void handle_line(char *line) {
    // garde-fou : pendant une reception OTA (binaire ou pass 1 hash "flashs"),
    // seules les commandes de lecture passent
    // (+ "stop" : arreter les moteurs ne touche pas a la flash, c'est une securite)
    if ((ota_mode || ota_hash_mode) && strncmp(line, "ping", 4) && strncmp(line, "diag", 4) &&
        strncmp(line, "imu", 3) && strncmp(line, "dist", 4) && strncmp(line, "stop", 4) &&
        strncmp(line, "status", 6) && strncmp(line, "help", 4)) {
        send_line("err busy_ota\n");
        return;
    }
#if LOG_VERBOSE
    printf("RX: %s\n", line);
#endif
    // snapshot de la ligne brute AVANT strtok (strtok modifie line) :
    // sert a enregistrer la commande dans une macro ("rec <nom>").
    char rawline[96];
    strncpy(rawline, line, sizeof rawline - 1);
    rawline[sizeof rawline - 1] = 0;
    char *parts[8];
    int n = 0;
    for (char *p = strtok(line, " \t"); p && n < 8; p = strtok(NULL, " \t"))
        parts[n++] = p;
    if (n == 0) return;

    // Auth obligatoire sur TCP et BLE : tant que la source n'a pas envoye
    // "auth <token>", AUCUNE commande n'est executee (le port TCP peut etre
    // public via un relais VPS ; le canal BLE est sniffable a proximite).
    // Lockout anti-bruteforce (partage TCP+BLE, survit aux deconnexions) :
    // apres AUTH_MAX_FAILS echecs consecutifs, toute tentative est refusee
    // pendant AUTH_LOCKOUT_S ("err lockout <s>").
    if (cur_src != SRC_USB && !auth_ok[cur_src]) {
        uint32_t now = time_us_32();
        if (auth_lockout_until && (int32_t)(now - auth_lockout_until) < 0) {
            uint32_t rem = (auth_lockout_until - now + 999999u) / 1000000u;
            char b[40];
            snprintf(b, sizeof b, "err lockout %lu\n", (unsigned long)rem);
            send_line(b);
            req_drop[cur_src] = 1;   // deconnexion apres flush, traitee dans la boucle principale
            return;
        }
        if (n >= 2 && !strcmp(parts[0], "auth") && token_eq(parts[1])) {
            auth_ok[cur_src] = 1;
            auth_fail_count = 0;      // compteur remis a 0 apres un "ok auth"
            auth_lockout_until = 0;
            send_line("ok auth\n");
            printf("Client authentifie (src=%d)\n", cur_src);
        } else {
            auth_fail_count++;
            printf("Auth echec %d/%d (src=%d)%s\n", auth_fail_count, AUTH_MAX_FAILS, cur_src,
                   auth_fail_count >= AUTH_MAX_FAILS ? " -> LOCKOUT" : "");
            if (auth_fail_count >= AUTH_MAX_FAILS) {
                auth_lockout_until = now + (uint32_t)AUTH_LOCKOUT_S * 1000000u;
                char b[40];
                snprintf(b, sizeof b, "err lockout %d\n", AUTH_LOCKOUT_S);
                send_line(b);
            } else {
                send_line("err auth\n");
            }
            req_drop[cur_src] = 1;   // deconnexion apres flush, traitee dans la boucle principale
        }
        return;
    }
    // Console USB locale = confiance physique : PAS d'auth. "auth" repond "ok auth"
    // SANS toucher a auth_ok (qui est l'etat des canaux distants, pas de la console).
    if (cur_src == SRC_USB && !strcmp(parts[0], "auth")) {
        send_line("ok auth\n");
        return;
    }

    if (!strcmp(parts[0], "ping")) {
        send_line("pong\n");
    } else if (!strcmp(parts[0], "help")) {
        cmd_help();
    } else if (!strcmp(parts[0], "stop")) {
        macro_rec_hook(rawline);       // enregistre dans la macro en cours (si rec)
        moteurs_stop();
        odo_abort = 1;                 // abandon aussi un go/turn en cours
        dernier_move = time_us_32();
    } else if (!strcmp(parts[0], "speed")) {
        macro_rec_hook(rawline);
        // speed -> affiche ; speed <min..max> -> % applique a la commande move
        if (n >= 2) {
            char *e = NULL;
            long p = strtol(parts[1], &e, 10);
            if (e == parts[1] || *e) send_line("err bad_args\n");
            else {
                if (p < cfg.speed_min) p = cfg.speed_min;   // clamp [speed_min..speed_max] % (cfgstore)
                if (p > cfg.speed_max) p = cfg.speed_max;
                speed_pct = (int)p;
            }
        }
        char b[32];
        snprintf(b, sizeof b, "speed %d\n", speed_pct);
        send_line(b);
    } else if (!strcmp(parts[0], "move") && n >= 4) {
        // move vx vy w : vx=avant, vy=droite, w=rotation droite, chacun [-100..100]
        macro_rec_hook(rawline);
        // lockout (bat_crit ou tilt, voir alerts.c) : mouvement refuse, moteurs a 0
        if (alerts_lockout()) {
            moteurs_stop();
            send_line("err lockout\n");
            printf("move refuse: lockout (bat_crit/tilt)\n");
        } else {
            char *e1 = NULL, *e2 = NULL, *e3 = NULL;
            long vx = strtol(parts[1], &e1, 10);
            long vy = strtol(parts[2], &e2, 10);
            long w  = strtol(parts[3], &e3, 10);
            if (e1 == parts[1] || *e1 || e2 == parts[2] || *e2 || e3 == parts[3] || *e3)
                send_line("err bad_args\n");
            else {
                // anti-collision : ralentissement proportionnel ou blocage avant
                int gvx = (int)vx, gvy = (int)vy, gw = (int)w;
                if (collision_gate_move(&gvx, &gvy, &gw) == 0) {
                    send_line("err obstacle\n");
                    printf("AC: move bloque (obstacle %.0f cm)\n", obstacle_cm());
                } else {
                    if (gvx != vx || gvy != vy || gw != w)
                        printf("AC: ralentissement %.0f cm -> (%d,%d,%d)\n",
                               obstacle_cm(), gvx, gvy, gw);
                    move_set(gvx, gvy, gw);
                    dernier_move = time_us_32();
                }
            }
        }
    } else if (!strcmp(parts[0], "mot") && n >= 5) {
        macro_rec_hook(rawline);
        // lockout (bat_crit ou tilt) : canaux directs refuses aussi
        if (alerts_lockout()) {
            moteurs_stop();
            send_line("err lockout\n");
            printf("mot refuse: lockout (bat_crit/tilt)\n");
        } else {
            // mot m1 m2 m3 m4 : canaux directs, clamp [-3600..3600] (doc Yahboom)
            char *e[4]; int32_t c[4]; bool okm = true;
            for (int i = 0; i < 4; i++) {
                c[i] = (int32_t)strtol(parts[i+1], &e[i], 10);
                if (e[i] == parts[i+1] || *e[i] != 0) okm = false;
            }
            if (!okm) send_line("err bad_args\n");
            else {
                // anti-collision : bloque "mot" si obstacle proche et composante avant
                // (Yahboom : canaux negatifs = avant)
                float d = obstacle_cm();
                int32_t sum = c[0] + c[1] + c[2] + c[3];
                if (d >= 0 && d < OBSTACLE_STOP_CM && sum < 0) {
                    send_line("err obstacle\n");
                    printf("AC: mot bloque (obstacle %.0f cm)\n", d);
                } else {
                    set_cons(c[0], c[1], c[2], c[3]);   // core1 appliquera avec la rampe
                    dernier_move = time_us_32();
                    send_line("mot ok\n");
                }
            }
        }
    } else if (!strcmp(parts[0], "telemetry")) {
        // telemetry 1|0 : flux de donnees pour la carte cote PC, toutes les 50 ms :
        // "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz <seq> <vbat> <temp>" (15 champs ;
        // les 12 premiers identiques a l'ancien format) ; imu corrigee du biais calibre
        // (commande "bias"), '-' si IMU KO ; seq = compteur anti-doublon/retard
        telemetry_on = (n >= 2 && parts[1][0] == '1');
        send_line(telemetry_on ? "telemetry on\n" : "telemetry off\n");
    } else if (!strcmp(parts[0], "pinscan")) {
        // ~1 s avec cyw43_arch_poll() re-entrant : JAMAIS depuis un callback lwIP
        req_pinscan = 1;
    } else if (!strcmp(parts[0], "i2csc")) {
        // 224 transactions I2C (~224 ms) : differe dans la boucle principale,
        // traite par i2c_scan_line() borne + sous mutex (fix C8)
        req_i2csc = 1;
    } else if (!strcmp(parts[0], "bat")) {
        float v = lire_batterie_v();
        char b[32];
        if (v < 0) strcpy(b, "bat None\n");
        else snprintf(b, sizeof b, "bat %.1f\n", v);
        send_line(b);
    } else if (!strcmp(parts[0], "i2cr") && n >= 3) {
        // sonde lecture registre I2C0 : i2cr <adr_hex> <reg> <len 1..16>
        char *e1 = NULL, *e2 = NULL, *e3 = NULL;
        long adr = strtol(parts[1], &e1, 16);
        long reg = strtol(parts[2], &e2, 0);
        long len = n >= 4 ? strtol(parts[3], &e3, 0) : 4;
        if (e1 == parts[1] || *e1 || e2 == parts[2] || *e2 || (n >= 4 && (e3 == parts[3] || *e3)) ||
            adr < 0x08 || adr > 0x77 || reg < 0 || reg > 0xFF || len < 1 || len > 16) {
            send_line("err bad_args\n");
        } else {
            uint8_t b[16] = {0};
            motors_i2c_read((uint8_t)adr, (uint8_t)reg, b, (int)len);
            char b2[96]; int p = snprintf(b2, sizeof b2, "i2cr %02lx %02lx:", adr, reg);
            for (int i = 0; i < len; i++) p += snprintf(b2 + p, sizeof b2 - p, " %02x", b[i]);
            p += snprintf(b2 + p, sizeof b2 - p, "\n");
            send_line(b2);
        }
    } else if (!strcmp(parts[0], "bias")) {
        // calibration biais IMU au repos (~10 s, rover immobile) :
        // traitee dans la boucle principale, PAS dans ce callback lwIP
        req_bias_cal = 1;
    } else if (!strcmp(parts[0], "imu")) {
        int16_t v[7];
        char b[96];
        if (lire_imu(v) == 0)
            snprintf(b, sizeof b, "imu %d %d %d %d %d %d %d\n",
                     v[0],v[1],v[2],v[3],v[4],v[5],v[6]);
        else strcpy(b, "imu None\n");
        send_line(b);
    } else if (!strcmp(parts[0], "dist")) {
        // mesure differee dans la boucle principale : lire_distance_cm busy-wait
        // jusqu'a 40 ms, interdit dans un callback lwIP (poll re-entrant)
        req_dist = 1;
    } else if (!strcmp(parts[0], "scan")) {
        scan_start_oneshot();
    } else if (!strcmp(parts[0], "scan_start")) {
        scan_start_continu();
    } else if (!strcmp(parts[0], "scan_stop")) {
        scan_stop_all();
    } else if (!strcmp(parts[0], "diag")) {
        // ota_diag_line balaie jusqu'a 520 Ko (CRC) : hors callback lwIP
        req_diag = 1;
    } else if (!strcmp(parts[0], "status")) {
        // ligne construite dans la boucle principale (hors callback lwIP) :
        // alerts_status_line() appelle ota_diag_line() (CRC slot B ~100 ms)
        req_status = 1;
    } else if (!strcmp(parts[0], "odo")) {
        // odo -> "odo <c0> <c1> <c2> <c3> <dist_m>" : compteurs encodeurs cumules
        // depuis le boot + distance moyenne des 4 roues en metres ;
        // "odo reset" remet les compteurs a 0.
        if (n >= 2 && !strcmp(parts[1], "reset")) {
            odo_reset();
            send_line("odo reset ok\n");
        } else {
            int32_t c[4];
            odo_get(c);
            char b[96];
            snprintf(b, sizeof b, "odo %ld %ld %ld %ld %.4f\n",
                     (long)c[0], (long)c[1], (long)c[2], (long)c[3], odo_dist_m());
            send_line(b);
        }
    } else if (!strcmp(parts[0], "go") && n >= 2) {
        // go <m> : avance de m metres (signe = avant/arriere), arret auto quand le
        // parcours encodeurs est atteint -> "go_end <m_atteint>" ; traite hors
        // callback lwIP via req_go (boucle principale, watchdog nourri)
        char *e = NULL;
        double m = strtod(parts[1], &e);
        if (e == parts[1] || *e || m > 10.0 || m < -10.0) send_line("err bad_args\n");
        else if (m > 0 && obstacle_cm() < OBSTACLE_STOP_CM) {
            // securite : refuse d'avancer vers un obstacle (lecture seule)
            send_line("err obstacle\n");
            printf("AC: go avant refuse (obstacle %.0f cm)\n", obstacle_cm());
        } else {
            req_go_m = m;
            req_go = 1;
        }
    } else if (!strcmp(parts[0], "turn") && n >= 2) {
        // turn <deg> : rotation sur place (signe = droite/gauche), arret auto sur
        // difference de parcours roues gauche/droite (voie ~0.16 m), gyro Z en
        // secours -> "turn_end <deg_atteint>" ; traite hors callback via req_turn
        char *e = NULL;
        double d = strtod(parts[1], &e);
        if (e == parts[1] || *e || d > 1080.0 || d < -1080.0) send_line("err bad_args\n");
        else {
            req_turn_deg = d;
            req_turn = 1;
        }
    } else if (!strcmp(parts[0], "stall")) {
        // nb de blocages (stall) detectes depuis le boot ; "warn stall" est aussi
        // envoye en direct au moment de la detection
        char b[32];
        snprintf(b, sizeof b, "stall %d\n", odo_stall_count);
        send_line(b);
    } else if (!strcmp(parts[0], "time")) {
        // heure courante : ts ms (unix si RTC cale SNTP, sinon uptime) + iso
        char b[96], iso[32];
        clock_format(iso, sizeof iso);
        snprintf(b, sizeof b, "time %lld synced=%d iso=%s\n",
                 (long long)clock_ts_ms(), clock_is_synced(), iso);
        send_line(b);
    } else if (!strcmp(parts[0], "log")) {
        // black box flash : log start | stop | status | dump | erase
        const char *sub = n >= 2 ? parts[1] : "status";
        if (!strcmp(sub, "start")) {
            if (bb_start() == 0) send_line("log on\n");
            else send_line("err already_on\n");
        } else if (!strcmp(sub, "stop")) {
            if (bb_is_active()) {
                int t = bb_stop();
                char b[48];
                snprintf(b, sizeof b, "log off recs=%d\n", t);
                send_line(b);
            } else send_line("err not_on\n");
        } else if (!strcmp(sub, "status")) {
            char b[192];
            bb_status_line(b, sizeof b);
            send_line(b);
        } else if (!strcmp(sub, "dump")) {
            // flux de "log <ts> ..." + "log_end", emis par paquets depuis la
            // boucle principale (req traite hors callback lwIP)
            if (bb_is_dumping()) send_line("err busy_dump\n");
            else req_log_dump = 1;
        } else if (!strcmp(sub, "erase")) {
            // erase des 15 secteurs en boucle principale (park core1 + flash)
            if (bb_is_dumping()) send_line("err busy_dump\n");
            else req_log_erase = 1;
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "rec")) {
        // rec <nom> : demarre l'enregistrement des commandes mot/move/speed/stop
        // rec stop  : arrete
        if (n >= 2 && !strcmp(parts[1], "stop")) {
            int nn = macro_rec_stop();
            if (nn < 0) send_line("err not_recording\n");
            else {
                char b[48];
                snprintf(b, sizeof b, "ok rec_stop n=%d\n", nn);
                send_line(b);
            }
        } else if (n >= 2) {
            int r = macro_rec_start(parts[1]);
            if (r == 0) {
                char b[48];
                snprintf(b, sizeof b, "ok rec %s\n", parts[1]);
                send_line(b);
            } else if (r == -2) send_line("err macro_full\n");
            else send_line("err busy\n");   // rec ou play deja en cours
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "play") && n >= 2) {
        // rejoue la macro (execute dans la boucle principale, avec les delais relatifs)
        int r = macro_play_start(parts[1]);
        if (r > 0) {
            char b[64];
            snprintf(b, sizeof b, "ok play %s n=%d\n", parts[1], r);
            send_line(b);
        } else if (r == -2) send_line("err not_found\n");
        else send_line("err busy\n");
    } else if (!strcmp(parts[0], "macro")) {
        const char *sub = n >= 2 ? parts[1] : "list";
        if (!strcmp(sub, "list")) {
            macro_list_send();
        } else if (!strcmp(sub, "del") && n >= 3) {
            int r = macro_del(parts[2]);
            if (r == 0) {
                char b[48];
                snprintf(b, sizeof b, "ok macro_del %s\n", parts[2]);
                send_line(b);
            } else send_line("err not_found\n");
        } else if (!strcmp(sub, "save")) {
            req_macro_save = 1;    // erase+program flash en boucle principale
        } else if (!strcmp(sub, "load")) {
            int m = 0, c = 0;
            if (macro_flash_load(&m, &c) == 0) {
                char b[64];
                snprintf(b, sizeof b, "ok macro_loaded macros=%d cmds=%d\n", m, c);
                send_line(b);
            } else {
                send_line("err empty\n");
            }
        } else if (!strcmp(sub, "erase")) {
            req_macro_erase = 1;   // erase secteur 0x1EF000 en boucle principale
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "settoken")) {
        // settoken <nouveau> : change le token en RAM (cfg.rover_token) + flash
        if (n < 2 || !parts[1][0] || strlen(parts[1]) >= CFG_TOKEN_LEN) send_line("err bad_args\n");
        else {
            memset(cfg.rover_token, 0, sizeof cfg.rover_token);
            strcpy(cfg.rover_token, parts[1]);
            cfg_schedule_save("ok settoken\n");
            printf("CFG: token modifie (save flash programmee)\n");
        }
    } else if (!strcmp(parts[0], "wifi")) {
        // wifi list | wifi add <ssid> <pass> | wifi del <ssid>
        if (n < 2) send_line("err bad_args\n");
        else if (!strcmp(parts[1], "list")) {
            char b[80];
            for (int i = 0; i < WIFI_NB_SSID; i++) {
                const char *s = wifi_cfg_ssid(i);
                if (s && s[0]) { snprintf(b, sizeof b, "wifi %d %s\n", i, s); send_line(b); }
            }
            send_line("ok wifi_list\n");
        } else if (!strcmp(parts[1], "add") && n >= 4) {
            if (strlen(parts[2]) > CFG_SSID_LEN || strlen(parts[3]) > CFG_PASS_LEN)
                send_line("err bad_args\n");
            else if (wifi_cfg_add(parts[2], parts[3]) < 0)
                send_line("err wifi_full\n");
            else
                cfg_schedule_save("ok wifi_add\n");
        } else if (!strcmp(parts[1], "del") && n >= 3) {
            if (wifi_cfg_del(parts[2]) != 0) send_line("err wifi_notfound\n");
            else cfg_schedule_save("ok wifi_del\n");
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "set")) {
        // set <cle> <valeur> : speed_min speed_max bat_warn_v bat_crit_v tilt_threshold_g anti_patinage
        if (n < 3) send_line("err bad_args\n");
        else {
            const char *k = parts[1];
            const char *v = parts[2];
            char *e = NULL;
            bool bad = false, unknown = false;
            if (!strcmp(k, "speed_min") || !strcmp(k, "speed_max")) {
                long p = strtol(v, &e, 10);
                if (e == v || *e || p < 1 || p > 100) bad = true;
                else {
                    int32_t mn = !strcmp(k, "speed_min") ? (int32_t)p : cfg.speed_min;
                    int32_t mx = !strcmp(k, "speed_max") ? (int32_t)p : cfg.speed_max;
                    if (mn > mx) bad = true;
                    else if (!strcmp(k, "speed_min")) cfg.speed_min = (int32_t)p;
                    else                               cfg.speed_max = (int32_t)p;
                }
            } else if (!strcmp(k, "bat_warn_v") || !strcmp(k, "bat_crit_v")) {
                float f = strtof(v, &e);
                if (e == v || *e || f < 0.0f || f > 25.0f) bad = true;
                else if (!strcmp(k, "bat_warn_v")) cfg.bat_warn_v = f;
                else                               cfg.bat_crit_v = f;
            } else if (!strcmp(k, "tilt_threshold_g")) {
                float f = strtof(v, &e);
                if (e == v || *e || f < 0.0f || f > 5.0f) bad = true;
                else cfg.tilt_threshold_g = f;
            } else if (!strcmp(k, "anti_patinage")) {
                long p = strtol(v, &e, 10);
                if (e == v || *e || (p != 0 && p != 1)) bad = true;
                else cfg.anti_patinage = (uint8_t)p;
            } else if (!strcmp(k, "powersave")) {
                // q-lowpower : 0=off (CYW43_NONE_PM, defaut), 1=min (AGGRESSIVE_PM), 2=perf (PERFORMANCE_PM)
                // PAS de cyw43_wifi_pm ici (callback lwIP : ioctl SDIO busy-wait interdit) :
                // le mode est applique par power_poll() dans la boucle principale (<= 1 s).
                long p = strtol(v, &e, 10);
                if (e == v || *e || p < 0 || p > 2) bad = true;
                else cfg.powersave = (uint8_t)p;
            } else if (!strcmp(k, "powersave_auto")) {
                // q-lowpower : 0/1, auto = PM perf si batterie + inactif > POWERSAVE_IDLE_S
                long p = strtol(v, &e, 10);
                if (e == v || *e || (p != 0 && p != 1)) bad = true;
                else cfg.powersave_auto = (uint8_t)p;
            } else if (!strcmp(k, "ota_allow_unsigned")) {
                // autorise "flash <len>" (CRC seul) meme si une cle Ed25519 est
                // embarquee (defaut 0 : "flash" -> "err need_sign", "flashs" requis)
                long p = strtol(v, &e, 10);
                if (e == v || *e || (p != 0 && p != 1)) bad = true;
                else cfg.ota_allow_unsigned = (uint8_t)p;
            } else {
                unknown = true;
            }
            if (unknown) send_line("err unknown_key\n");
            else if (bad) send_line("err bad_args\n");
            else {
                char b[64];
                snprintf(b, sizeof b, "ok set %s %s\n", k, v);
                cfg_schedule_save(b);
            }
        }
    } else if (!strcmp(parts[0], "get")) {
        // get [cle] : reponses "cfg <cle> <valeur>" ; sans cle = tout
        char b[96] = {0};
        if (n < 2) {
            snprintf(b, sizeof b, "cfg rover_token %s\n", cfg.rover_token); send_line(b);
            for (int i = 0; i < WIFI_NB_SSID; i++) {
                const char *s = wifi_cfg_ssid(i);
                snprintf(b, sizeof b, "cfg wifi%d %s\n", i, (s && s[0]) ? s : "-");
                send_line(b);
            }
            snprintf(b, sizeof b, "cfg speed_min %ld\n", (long)cfg.speed_min); send_line(b);
            snprintf(b, sizeof b, "cfg speed_max %ld\n", (long)cfg.speed_max); send_line(b);
            snprintf(b, sizeof b, "cfg bat_warn_v %.2f\n", (double)cfg.bat_warn_v); send_line(b);
            snprintf(b, sizeof b, "cfg bat_crit_v %.2f\n", (double)cfg.bat_crit_v); send_line(b);
            snprintf(b, sizeof b, "cfg tilt_threshold_g %.2f\n", (double)cfg.tilt_threshold_g); send_line(b);
            snprintf(b, sizeof b, "cfg anti_patinage %d\n", (int)cfg.anti_patinage); send_line(b);
            snprintf(b, sizeof b, "cfg powersave %d\n", (int)cfg.powersave); send_line(b);
            snprintf(b, sizeof b, "cfg powersave_auto %d\n", (int)cfg.powersave_auto); send_line(b);
            snprintf(b, sizeof b, "cfg ota_allow_unsigned %d\n", (int)cfg.ota_allow_unsigned); send_line(b);
            send_line("ok get\n");
        } else {
            const char *k = parts[1];
            bool known = true, sent = false;
            if (!strcmp(k, "wifi")) {
                for (int i = 0; i < WIFI_NB_SSID; i++) {
                    const char *s = wifi_cfg_ssid(i);
                    snprintf(b, sizeof b, "cfg wifi%d %s\n", i, (s && s[0]) ? s : "-");
                    send_line(b);
                }
                send_line("ok get\n");
                sent = true;
            } else if (!strcmp(k, "rover_token"))
                snprintf(b, sizeof b, "cfg rover_token %s\n", cfg.rover_token);
            else if (!strcmp(k, "speed_min"))
                snprintf(b, sizeof b, "cfg speed_min %ld\n", (long)cfg.speed_min);
            else if (!strcmp(k, "speed_max"))
                snprintf(b, sizeof b, "cfg speed_max %ld\n", (long)cfg.speed_max);
            else if (!strcmp(k, "bat_warn_v"))
                snprintf(b, sizeof b, "cfg bat_warn_v %.2f\n", (double)cfg.bat_warn_v);
            else if (!strcmp(k, "bat_crit_v"))
                snprintf(b, sizeof b, "cfg bat_crit_v %.2f\n", (double)cfg.bat_crit_v);
            else if (!strcmp(k, "tilt_threshold_g"))
                snprintf(b, sizeof b, "cfg tilt_threshold_g %.2f\n", (double)cfg.tilt_threshold_g);
            else if (!strcmp(k, "anti_patinage"))
                snprintf(b, sizeof b, "cfg anti_patinage %d\n", (int)cfg.anti_patinage);
            else if (!strcmp(k, "powersave"))
                snprintf(b, sizeof b, "cfg powersave %d\n", (int)cfg.powersave);
            else if (!strcmp(k, "powersave_auto"))
                snprintf(b, sizeof b, "cfg powersave_auto %d\n", (int)cfg.powersave_auto);
            else if (!strcmp(k, "ota_allow_unsigned"))
                snprintf(b, sizeof b, "cfg ota_allow_unsigned %d\n", (int)cfg.ota_allow_unsigned);
            else if (!strncmp(k, "wifi", 4) && k[4] >= '0' && k[4] < ('0' + WIFI_NB_SSID) && !k[5]) {
                int i = k[4] - '0';
                const char *s = wifi_cfg_ssid(i);
                snprintf(b, sizeof b, "cfg wifi%d %s\n", i, (s && s[0]) ? s : "-");
            } else {
                known = false;
            }
            if (!known) send_line("err unknown_key\n");
            else if (!sent) { send_line(b); send_line("ok get\n"); }
        }
    } else if (!strcmp(parts[0], "conf")) {
        // conf save | conf reset (usine)
        if (n < 2) send_line("err bad_args\n");
        else if (!strcmp(parts[1], "save")) {
            cfg_schedule_save("ok conf_save\n");
        } else if (!strcmp(parts[1], "reset")) {
            cfg_defaults();
            wifi_cfg_defaults();
            cfg_schedule_save("ok conf_reset\n");
            printf("CFG: reset usine (save flash programmee)\n");
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "powersave")) {
        // q-lowpower : powersave -> "powersave <mode>" (mode courant) ;
        // powersave off|min|perf -> change le mode PM du CYW43 + persiste en flash.
        // OPT-IN : par defaut "off" = CYW43_NONE_PM (freezes CYW43 connus, CALIBRAGE 5c).
        // Le PM est applique par power_poll() dans la boucle principale (pas d'ioctl
        // SDIO dans ce callback lwIP) -> reponse "powersave <mode>" apres le conf save.
        if (n < 2) {
            char b[32];
            snprintf(b, sizeof b, "powersave %s\n", ps_mode_str((int)cfg.powersave));
            send_line(b);
        } else {
            int m;
            if      (!strcmp(parts[1], "off"))  m = PS_OFF;
            else if (!strcmp(parts[1], "min"))  m = PS_MIN;
            else if (!strcmp(parts[1], "perf")) m = PS_PERF;
            else { send_line("err bad_args\n"); return; }
            cfg.powersave = (uint8_t)m;
            char b[32];
            snprintf(b, sizeof b, "powersave %s\n", ps_mode_str(m));
            cfg_schedule_save(b);   // persiste en flash (secteur 0x1F0000), reponse apres save
        }
    } else if (!strcmp(parts[0], "sleep")) {
        // q-lowpower : sleep <s> (1..3600) -> "sleep <s>" puis sleep logiciel BLOQUANT
        // traite dans la boucle principale (power_do_sleep : moteurs stop, core1 parque,
        // PM max, CPU ralenti, watchdog nourri, reveil timer/commande/client/BOOTSEL/VBUS)
        // -> "wake" au reveil. sleep sans argument -> secondes restantes (0 si reveille).
        if (n < 2) {
            char b[32];
            snprintf(b, sizeof b, "sleep %lu\n", (unsigned long)power_sleep_remaining());
            send_line(b);
        } else {
            char *e = NULL;
            long s = strtol(parts[1], &e, 10);
            if (e == parts[1] || *e || s < SLEEP_MIN_S || s > SLEEP_MAX_S) {
                send_line("err bad_args\n");
            } else if (ota_mode || ota_erasing_now() || ota_hash_mode) {
                send_line("err busy_ota\n");
            } else if (req_go || req_turn) {
                send_line("err busy\n");
            } else if (req_sleep_s) {
                send_line("err busy\n");   // un sleep est deja en attente
            } else {
                req_sleep_s = (uint32_t)s;   // execute dans la boucle principale
            }
        }
    } else if (!strcmp(parts[0], "reboot")) {
        send_line("bye\n");
        req_reboot = 1;                   // applique dans la boucle (PAS de poll ici : callback !)
    } else if (!strcmp(parts[0], "bootloader")) {
        send_line("bootloader\n");
        req_reboot = 2;
    } else if (!strcmp(parts[0], "flash") && n >= 2) {
        char *ef = NULL;
        long len = strtol(parts[1], &ef, 10);
        if (ef == parts[1] || *ef) len = -1;
        if (len <= 0 || (uint32_t)len > SLOT_B_MAX) {
            send_line("ko too_big\n");
        } else if (ota_mode || ota_erasing_now() || ota_hash_mode) {
            send_line("err busy_ota\n");   // erase/reception deja en cours
        } else if (ota_sig_enabled() && !cfg.ota_allow_unsigned) {
            // cle Ed25519 embarquee et "flash" non signe non autorise :
            // il faut "flashs <len> <sig_hex>" (verification AVANT toute ecriture flash)
            send_line("err need_sign\n");
        } else {
            // differe dans la boucle principale : le park de core1 busy-wait
            // jusqu'a 200 ms, interdit sans poll dans un callback lwIP
            req_ota_len = len;
        }
    } else if (!strcmp(parts[0], "flashs") && n >= 3) {
        // OTA signÃ©e (q-otasign) : "flashs <len> <sig_hex 128 caracteres>"
        // sig = Ed25519(sk, SHA512(image)) cote PC -> hex 128 car.
        char *ef = NULL;
        long len = strtol(parts[1], &ef, 10);
        if (ef == parts[1] || *ef) len = -1;
        int sigok = (strlen(parts[2]) == 128);
        for (int i = 0; sigok && i < 128; i++) {
            char c = parts[2][i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
                sigok = 0;
        }
        if (len <= 0 || (uint32_t)len > SLOT_B_MAX) {
            send_line("ko too_big\n");
        } else if (!sigok) {
            send_line("err bad_args\n");
        } else if (ota_mode || ota_erasing_now() || ota_hash_mode) {
            send_line("err busy_ota\n");
        } else if (!ota_sig_enabled()) {
            send_line("err no_key\n");   // OTA_ED25519_PUB vide : pas de cle embarquee
        } else {
            // stocke la signature + len, differe dans la boucle principale
            // (pass 1 = hash SHA-512 SEUL, aucune ecriture flash)
            for (int i = 0; i < 64; i++) {
                char c1 = parts[2][2 * i], c2 = parts[2][2 * i + 1];
                int hi = (c1 >= '0' && c1 <= '9') ? c1 - '0' : (c1 | 0x20) - 'a' + 10;
                int lo = (c2 >= '0' && c2 <= '9') ? c2 - '0' : (c2 | 0x20) - 'a' + 10;
                req_ota_sig[i] = (uint8_t)((hi << 4) | lo);
            }
            req_ota_sig_len = len;
        }
    } else {
        send_line("err unknown\n");
    }
}

// Parser commun multi-sources : cur_src dirige send_line() vers la bonne source
// (fifo TCP, notify BLE ou printf USB). "Sticky" : on ne restaure pas l'ancienne
// valeur, comme ca les reponses DIFFEREES de la boucle principale (req_dist,
// req_bias_cal, ota_rx_pump/ota_feed pendant un flash, go/turn...) partent aussi
// vers la source de la derniere commande recue (les commandes sont serialisees
// sur core0).
void cmd_handle_line(char *line, int src) {
    cur_src = src;
    power_touch();   // q-lowpower : toute commande = activite (mode auto retombe au mode cfg)
    handle_line(line);
}

// Wrapper TCP : rate-limit (max RATE_MAX_PER_S commandes/s) puis parser commun.
static void handle_line_tcp(char *line) {
    net_handle_line_remote(line, SRC_TCP);
}

// Execute une ligne de commande comme si elle venait de la source courante
// (rejeu de macro). A appeler UNIQUEMENT depuis la boucle principale.
void net_exec_line(char *line) {
    cmd_handle_line(line, cur_src);
}

// ----------------------------- console locale USB CDC --------------------------
// A appeler a chaque tour de la boucle principale : lit les caracteres stdin
// (USB CDC, non bloquant) et passe chaque ligne '\n' au parser avec SRC_USB
// (pas d'auth, reponses en printf).
void console_usb_poll(void) {
    static char ubuf[256];
    static size_t ulen = 0;
    int c;
    while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (c == '\r') continue;
        if (c == '\n') {
            ubuf[ulen] = 0;
            if (ulen > 0) {
#if LOG_VERBOSE
                printf("USB RX: %s\n", ubuf);
#endif
                cmd_handle_line(ubuf, SRC_USB);
            }
            ulen = 0;
        } else if (c == 127 || c == 8) {          // backspace
            if (ulen > 0) ulen--;
        } else if (ulen < sizeof(ubuf) - 1) {
            ubuf[ulen++] = (char)c;
        } else {
            ulen = 0;   // ligne aberrante -> jette
        }
    }
}

// ----------------------------- BOOTSEL : arret d'urgence ------------------------
// Appui > BOOTSEL_HOLD_MS (2 s) -> moteurs_stop() + LED erreur + printf.
// Tant que le bouton reste maintenu, l'arret est re-affirme (vrai e-stop).
// Logique rover (CALIBRAGE.md 4b) : relache = 0, appuye = 1.
void bootsel_poll(void) {
    static uint32_t press_since = 0;
    static uint32_t last_stop = 0;
    static int estop = 0;
    uint32_t now = time_us_32();
    if (bootsel_button()) {
        if (!press_since) press_since = now;
        if ((int32_t)(now - press_since) >= (int32_t)(BOOTSEL_HOLD_MS * 1000)) {
            if (!estop || (int32_t)(now - last_stop) > 100000) {
                moteurs_stop();
                last_stop = now;
            }
            led_state = LED_ERROR;
            if (!estop) {
                estop = 1;
                printf("BOOTSEL > %d ms -> ARRET D'URGENCE (moteurs_stop, LED_ERROR)\n",
                       BOOTSEL_HOLD_MS);
            }
        }
    } else {
        if (estop) printf("BOOTSEL relache -> fin arret d'urgence\n");
        estop = 0;
        press_since = 0;
        if (led_state == LED_ERROR)
            led_state = cli_pcb ? LED_CLIENT : (wifi_mode_sta ? LED_WIFI_OK : LED_AP);
    }
}

// ----------------------------- callbacks lwIP ---------------------------------
static err_t tcp_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (!p) {   // FIN du client : ne fermer que si c'est le client courant
        if (tpcb == cli_pcb) client_perdu();
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        // pcb residuel (pas le client courant) : aucun etat partage a toucher
        if (tpcb == cli_pcb) client_perdu();
        return ERR_OK;
    }
    if (in_recv) {   // reentrance (poll imbrique) : acquitter et jeter, ne rien traiter
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    in_recv = 1;
    dernier_rx = time_us_32();
    led_flash_until = time_us_32() + 100000;   // flash court sur chaque paquet recu

    // Erase du slot B en cours (pas encore "ready") : on jette les octets recus
    // (un client qui n'attend pas "ready" ne doit pas desynchroniser l'image OTA)
    if (ota_erasing_now()) {
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- mode binaire OTA ----
    if (ota_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed((const uint8_t *)q->payload, q->len);
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- pass 1 "flashs" : binaire HACHE seulement (SHA-512), AUCUNE ecriture flash ----
    if (ota_hash_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed_hash((const uint8_t *)q->payload, q->len);
        tcp_recved(tpcb, p->tot_len);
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
    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    rxbuf[rxlen] = 0;
    char *start = rxbuf;
    for (size_t i = 0; i < rxlen; i++) {
        if (rxbuf[i] == '\n') {
            rxbuf[i] = 0;
            if (i > 0 && rxbuf[i-1] == '\r') rxbuf[i-1] = 0;   // strip CR (telnet/nc)
            handle_line_tcp(start);
            start = rxbuf + i + 1;
            if (req_ota_len || req_ota_sig_len) {
                // "flash <len>" / "flashs <len> <sig>" accepte dans CE paquet : la
                // suite est deja l'image binaire -> on la stage (le mode binaire
                // n'arrive qu'apres l'erase, ou apres le hash pour "flashs")
                size_t n = rxlen - (i + 1);
                if (n > sizeof ota_pre) n = sizeof ota_pre;
                memcpy(ota_pre, rxbuf + i + 1, n);
                ota_pre_len = n;
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
            if (ota_mode) {
                // le reste du paquet appartient deja a l'image OTA
                ota_feed((const uint8_t *)rxbuf + i + 1, rxlen - (i + 1));
                rxlen = 0;
                in_recv = 0;
                return ERR_OK;
            }
        }
    }
    ptrdiff_t reste = (rxbuf + rxlen) - start;
    if (reste < 0 || (size_t)reste > rxlen) {   // durcissement : jamais de memmove fou
        rxlen = 0;
        in_recv = 0;
        return ERR_OK;
    }
    memmove(rxbuf, start, (size_t)reste);
    rxlen = (size_t)reste;
    if (rxlen >= sizeof(rxbuf) - 1) {           // ligne aberrante -> jet + trace
        rxlen = 0;
        send_line("err line_too_long\n");
    }
    in_recv = 0;
    return ERR_OK;
}

static void tcp_err_cb(void *arg, err_t err) {
    (void)err;
    // RST/timeout : le pcb est deja desalloue par lwIP. Ne reset l'etat que si
    // c'est bien le client courant (arg == cli_pcb), sinon pcb residuel ignore.
    if (arg && arg == (void *)cli_pcb) client_oublie();
}

static err_t tcp_accept_cb(void *arg, struct tcp_pcb *newpcb, err_t err) {
    (void)arg;
    if (err != ERR_OK) return ERR_VAL;   // lwIP abort() le pcb lui-meme : pas de tcp_close ici
    if (cli_pcb) {
        printf("Nouveau client -> remplace l'ancien\n");
        client_perdu();
    }
    cli_pcb = newpcb;
    led_state = LED_CLIENT;
    tcp_arg(newpcb, newpcb);   // identite pour tcp_err_cb
    tcp_recv(newpcb, tcp_recv_cb);
    tcp_err(newpcb, tcp_err_cb);
    tcp_poll(newpcb, NULL, 0);
    tcp_nagle_disable(newpcb);
    rxlen = 0;
    auth_ok[SRC_TCP] = 0;
    rate_reset(SRC_TCP);              // rate-limit : fenetre neuve par client
    cur_src = SRC_TCP;
    dernier_rx = time_us_32();
    power_touch();   // q-lowpower : connexion client = activite (retour au mode cfg)
    send_line("hello\n");   // le client doit repondre "auth <ROVER_TOKEN>"
    printf("Client connecte\n");
    return ERR_OK;
}

// ----------------------------- serveur -----------------------------------------
void serveur_tcp_init(void) {
    struct tcp_pcb *lpcb = tcp_new();
    if (lpcb && tcp_bind(lpcb, IP_ADDR_ANY, TCP_PORT) == ERR_OK) {
        srv_pcb = tcp_listen(lpcb);
        // echec de listen -> lwIP rend NULL sans liberer lpcb (cf. tcp_listen_with_backlog_and_err)
        if (!srv_pcb && lpcb) tcp_close(lpcb);
    } else {
        if (lpcb) tcp_close(lpcb);   // libere le pcb si bind echoue (sinon fuite)
        srv_pcb = NULL;
    }
    if (!srv_pcb) { printf("TCP: bind/listen fail\n"); return; }
    tcp_accept(srv_pcb, tcp_accept_cb);
    // PAS de tcp_err sur un listen pcb : lwIP PANIC "invalid socket state for err
    // callback" (LWIP_ASSERT pcb->state != LISTEN dans tcp_err). Un listen pcb raw
    // ne recoit pas d'erreur ; la boucle recree le listen si srv_pcb == NULL.
    printf("Serveur TCP pret port %d\n", TCP_PORT);
}

void serveur_tcp(void) {
    while (!srv_pcb) {
        watchdog_update();
        serveur_tcp_init();
        if (!srv_pcb) {
            printf("TCP: retry dans 2 s\n");
            for (int i = 0; i < 200; i++) { watchdog_update(); if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }
        }
    }

    uint32_t last_alive = 0;
    while (true) {
        if (!srv_pcb) { serveur_tcp_init(); sleep_ms(100); }   // pas de retry a 1 ms
        watchdog_update();
        {   // log si le poll bloque > 100 ms (diagnostic freeze PIO CYW43)
            uint32_t t0 = time_us_32();
            if (cyw43_up) cyw43_arch_poll();
            else { watchdog_update(); sleep_ms(10); }   // chip down : ne pas poller sur NULL
            uint32_t dt = time_us_32() - t0;
            if (dt > 100000) printf("POLL BLOQUE %lu ms\n", (unsigned long)dt);
        }
        console_usb_poll();   // console locale USB CDC (stdin -> cmd_handle_line SRC_USB)
        bootsel_poll();       // BOOTSEL > 2 s -> arret d'urgence moteurs + LED_ERROR
        {   // heartbeat log : le dernier "alive" avant un reset localise le blocage
            uint32_t now = time_us_32();
            if ((int32_t)(now - last_alive) > 5000000) {
                last_alive = now;
#if LOG_VERBOSE
                printf("alive %lu s\n", (unsigned long)(now / 1000000));
#endif
            }
        }
        wifi_keepalive();
        // CYW43 bloque (PIO fatal, bus errors x3, ou WiFi down > 10 s) -> hard reset sans reboot
        {
            static uint32_t last_bus_err = 0;
            uint32_t delta_bus_err = cyw43_bus_error_count - last_bus_err;
            bool bus_err = delta_bus_err >= 3;
            if (bus_err) last_bus_err = cyw43_bus_error_count;
            if (cyw43_pio_fatal || bus_err ||
                (wifi_mode_sta && wifi_down_since &&
                 (int32_t)(time_us_32() - wifi_down_since) > 10000000)) {
                printf("CYW43 bloque (pio_fatal=%d bus_err=%lu) -> hard recover\n",
                       (int)cyw43_pio_fatal, (unsigned long)delta_bus_err);
                if (wifi_hard_recover()) {
                    wifi_down_since = 0; wifi_touch_last_check();
                    last_bus_err = 0; cyw43_bus_error_count = 0;
                } else {
                    wifi_down_since = time_us_32();   // re-essaie dans 10 s
                }
            }
        }
        scan_step();
        anti_collision_poll();   // mesure ultrason avant (servo 90) toutes les 200 ms
        alerts_poll();           // alertes : IMU/tilt toutes les 200 ms, batterie toutes les 5 s,
                                 // lockout + LED (jamais dans un callback lwIP)
        {   // q-lowpower : power-save auto (vbus + PM CYW43), poll 1 Hz, boucle principale
            static uint32_t last_ps = 0;
            uint32_t now_ps = time_us_32();
            if ((int32_t)(now_ps - last_ps) >= 1000000) {
                last_ps = now_ps;
                power_poll();     // jamais dans un callback lwIP
            }
        }
        // horloge RTC/SNTP : applique l'heure recue (hors callback lwIP), re-arm si besoin
        clock_poll();
        // black box : 1 record / 100 ms si actif + dump en cours (hors callback lwIP)
        bb_tick();
        bb_dump_tick();
        // macros : rejoue les commandes dont le ts relatif est atteint
        macro_play_tick();
        // telemetry brute (carte calculee cote PC) : "tl <t_us> c0..c3 ax ay az gx gy gz"
        {
            static uint32_t last_tl = 0;
            if (telemetry_on && tx_room() && (int32_t)(time_us_32() - last_tl) > 50000) {
                uint32_t now = time_us_32();
                last_tl = now;
                int32_t c[4];
                get_cons(c);
                int16_t im[7];
                static uint32_t tl_seq = 0;
                static float bat_cache = -1.0f;
                static uint32_t bat_last = 0;
                tl_seq++;
                // batterie cachee 1x/s (I2C0 partage avec core1 : lecture hors callback)
                if ((int32_t)(now - bat_last) > 1000000) { bat_last = now; bat_cache = lire_batterie_v(); }
                char b[128];
                // IMU corrigee du biais calibre (commande "bias")
                if (lire_imu_corrige(im) == 0)
                    // im[] = ax ay az TEMP gx gy gz -> on saute TEMP (im[3]), on envoie gz (im[6])
                    snprintf(b, sizeof b, "tl %lu %ld %ld %ld %ld %d %d %d %d %d %d %lu %.1f %d\n",
                             (unsigned long)now,
                             (long)c[0], (long)c[1], (long)c[2], (long)c[3],
                             im[0], im[1], im[2], im[4], im[5], im[6],
                             (unsigned long)tl_seq, bat_cache, (int)im[3]);
                else
                    snprintf(b, sizeof b, "tl %lu %ld %ld %ld %ld - - - - - - %lu %.1f 0\n",
                             (unsigned long)now,
                             (long)c[0], (long)c[1], (long)c[2], (long)c[3],
                             (unsigned long)tl_seq, bat_cache);
                send_line_all(b);   // fan-out : TCP si client + BLE si connecte/auth
            }
        }
        // log erase (flag pose dans le callback) : erase des 15 secteurs, core1 parque
        if (req_log_erase) {
            req_log_erase = 0;
            if (ota_mode || ota_erasing_now()) send_line("err busy_ota\n");
            else if (bb_is_dumping()) send_line("err busy_dump\n");
            else {
                int s = bb_erase_all();
                char b[48];
                if (s > 0) snprintf(b, sizeof b, "log erased sectors=%d\n", s);
                else strcpy(b, "err busy\n");   // OTA en cours ou core1 non parque
                send_line(b);
            }
        }
        // log dump (flag) : demarre le flux "log ..." + "log_end" (bb_dump_tick)
        if (req_log_dump) {
            req_log_dump = 0;
            if (ota_mode || ota_erasing_now()) send_line("err busy_ota\n");
            else bb_dump_start();
        }
        // macro save (flag) : persistance flash secteur 0x1EF000, core1 parque
        if (req_macro_save) {
            req_macro_save = 0;
            int m = 0, c = 0;
            char b[64];
            if (ota_mode || ota_erasing_now()) strcpy(b, "err busy_ota\n");
            else if (macro_flash_save(&m, &c) == 0)
                snprintf(b, sizeof b, "ok macro_saved macros=%d cmds=%d\n", m, c);
            else strcpy(b, "err busy\n");   // core1 non parque
            send_line(b);
        }
        // macro erase (flag) : efface le secteur macros
        if (req_macro_erase) {
            req_macro_erase = 0;
            if (ota_mode || ota_erasing_now()) send_line("err busy_ota\n");
            else if (macro_flash_erase() == 0) send_line("ok macro_erased\n");
            else send_line("err busy\n");
        }
        ota_rx_pump();   // efface le slot B secteur par secteur si un flash est en attente
        // "flashs <len> <sig>" differe : pass 1 = hash SHA-512 SEUL (aucune ecriture
        // flash) ; la signature est verifiee ensuite (ota_hash_done) AVANT l'erase
        if (req_ota_sig_len) {
            long len = req_ota_sig_len; req_ota_sig_len = 0;
            uint8_t sig[64];
            memcpy(sig, req_ota_sig, 64);
            if (ota_mode || ota_erasing_now() || ota_hash_mode) {
                send_line("err busy_ota\n");
            } else if (!net_any_client()) {
                // client perdu entre-temps : on abandonne le flash signe
            } else {
                int r = ota_rx_begin_sig((uint32_t)len, sig);
                if (r == -2) send_line("err no_key\n");
                else if (r != 0) send_line("ko too_big\n");
                else {
                    send_line("ready\n");   // pass 1 : le client envoie l'image, on la hashe
                    printf("OTA sig: pass 1, hash de %ld octets (aucune ecriture flash)...\n", len);
                }
            }
        }
        // pass 1 "flashs" terminee : VERIFIE LA SIGNATURE AVANT toute erase/ecriture
        // du slot B. Si OK -> le req_ota_len ci-dessous reprend le flow OTA normal
        // (park core1, erase slot B via ota_rx_pump, "ready", le client renvoie
        // l'image, "ok <crc>"). Si KO -> "ko badsig", AUCUNE ecriture flash.
        if (ota_hash_done) {
            watchdog_update();
            if (ota_verify_sig()) {
                send_line("ok_sig\n");
                req_ota_len = (long)ota_sig_pending_len();
                printf("OTA sig OK -> flow normal : erase slot B + re-reception %lu octets\n",
                       (unsigned long)ota_sig_pending_len());
            } else {
                send_line("ko badsig\n");
                printf("OTA sig KO -> AUCUNE ecriture flash (slot B inchange)\n");
            }
            watchdog_update();
        }
        // octets binaires stages dans le meme segment que "flash <len>"/"flashs" :
        // ingestes maintenant que le mode binaire est arme ("ready" parti)
        if (ota_mode && ota_pre_len) {
            size_t n = ota_pre_len; ota_pre_len = 0;
            ota_feed(ota_pre, n);
        }
        if (ota_hash_mode && ota_pre_len) {
            size_t n = ota_pre_len; ota_pre_len = 0;
            ota_feed_hash(ota_pre, n);
        }
        // travaux longs differes hors callback lwIP (pinscan ~1 s, i2csc ~224 ms, diag CRC)
        if (req_pinscan) { req_pinscan = 0; sensors_pinscan(); }
        if (req_i2csc)   { req_i2csc = 0;   i2c_scan_line(); }
        if (req_diag) {
            req_diag = 0;
            char db[160];
            ota_diag_line(db, sizeof db);
            send_line(db);
        }
        // flash <len> differe : park core1 EN RAM (avec poll entre les attentes)
        if (req_ota_len) {
            long len = req_ota_len; req_ota_len = 0;
            if (ota_mode || ota_erasing_now()) {
                send_line("err busy_ota\n");
            } else if (!net_any_client()) {
                // client perdu entre-temps : on abandonne le flash
            } else {
            rxlen = 0;   // purge le residu texte : le binaire ne passe plus par rxbuf
            moteurs_stop();
            core1_pause = 1;
            __compiler_memory_barrier();
            uint32_t tpark = time_us_32();
            while (!core1_parked && (int32_t)(time_us_32() - tpark) < 200000) {
                if (cyw43_up) cyw43_arch_poll();   // le reseau reste vivant pendant le park
                sleep_us(200);
            }
            if (!core1_parked) {
                core1_pause = 0;
                __compiler_memory_barrier();
                __sev();
                send_line("ko busy\n");
                printf("OTA refusee: core1 non parque\n");
            } else if (ota_rx_begin((uint32_t)len) != 0) {
                core1_pause = 0;
                __compiler_memory_barrier();
                __sev();
                send_line("ko too_big\n");
            } else {
                // l'erase du slot B se poursuit en fond via ota_rx_pump ;
                // "ready" est envoye quand le slot est pret
                printf("OTA: %ld octets demandes, erase slot B en cours...\n", len);
            }
            }
        }
        // calibration biais IMU differee (~10 s, hors callback lwIP) ; moteurs coupes d'abord
        if (req_bias_cal) {
            req_bias_cal = 0;
            moteurs_stop();
            char bb[160];
            imu_bias_calibrate(bb, sizeof bb);
            send_line(bb);
        }
        // dist differee : mesure ultrason hors callback lwIP
        if (req_dist) {
            req_dist = 0;
            char b[48];
            float d = lire_distance_cm();
            if (d < 0) strcpy(b, "dist None\n");
            else snprintf(b, sizeof b, "dist %ld\n", (long)(d + 0.5f));
            send_line(b);
        }
        // status differee : alerts_status_line() appelle ota_diag_line() (CRC du slot B,
        // ~100 ms) -> construction HORS callback lwIP, ici dans la boucle principale
        if (req_status) {
            req_status = 0;
            char b[192];   // send_line tronque a 191 : la ligne status (avec vbus=/pm=) tient dans 192
            alerts_status_line(b, sizeof b);
            send_line(b);
        }
        // q-lowpower : "sleep <s>" differe â€” BLOQUANT mais dans la boucle principale
        // (watchdog + cyw43_arch_poll nourris dans power_do_sleep), jamais un callback
        if (req_sleep_s) {
            uint32_t s = req_sleep_s; req_sleep_s = 0;
            char b[32];
            snprintf(b, sizeof b, "sleep %lu\n", (unsigned long)s);
            send_line(b);
            tx_flush();                 // le client voit "sleep <s>" avant le blocage
            power_do_sleep(s);          // ... dort ...
            send_line("wake\n");        // reveil (timer/commande/client/BOOTSEL/VBUS)
        }
        // go/turn : deplacements en boucle fermee sur encodeurs, traites ICI hors
        // callback lwIP (watchdog + cyw43_arch_poll nourris pendant l'operation)
        if (req_go) { double m = req_go_m; req_go = 0; odo_do_go(m); }
        if (req_turn) { double d = req_turn_deg; req_turn = 0; odo_do_turn(d); }
        odo_stall_check();   // detection de blocage (stall), throttle interne 100 ms

        // sauvegarde config flash differee (settoken / wifi add|del / set / conf) :
        // park core1 + erase/program hors callback lwIP, watchdog nourri dans cfg_save
        if (req_cfg_save) {
            req_cfg_save = 0;
            if (cfg_save() == 0) send_line(cfg_save_resp);
            else send_line("err flash\n");
        }
        tx_flush();
#if ROVER_BLE
        ble_poll();   // flush des reponses BLE (notify TX) + deconnexion apres "err auth" BLE
#endif
#if ROVER_TLS
        tls_poll();   // canal TLS 4243 : flush fifo TX + drop apres "err auth" + zombie
#endif
        httpd_min_pump();    // mini HTTP 8080 : traite les requetes en attente + flush TX
        led_update();
        core0_heartbeat++;          // signale a core1 que core0 est vivant
        motors_deadman_check();     // stop auto apres 3 s sans commande mouvement

        // reboot/bootloader demandes par le client : traites ICI, hors callback lwIP
        if (req_reboot) {
            int m = req_reboot; req_reboot = 0;
            for (int i = 0; i < 20; i++) { if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }
            tx_flush();   // vide la fifo (bye/bootloader) avant le reset
            if (m == 1) { printf("reboot demande\n"); watchdog_reboot(0, 0, 0); }
            else { printf("BOOTSEL demande\n"); reset_usb_boot(0, 0); }
        }

        // auth echouee (TCP) -> drop apres avoir flush "err auth" / "err lockout"
        // (le drop BLE est consomme par ble_poll() ci-dessus)
        if (req_drop[SRC_TCP]) {
            req_drop[SRC_TCP] = 0;
            for (int i = 0; i < 10; i++) { tx_flush(); if (cyw43_up) cyw43_arch_poll(); sleep_ms(10); }
            sleep_ms(900);   // freine le brute force par reconnexion immediate
            printf("Auth KO -> drop client\n");
            client_perdu();
        }

        // zombie : client inactif > CLIENT_IDLE_S -> drop
        if (cli_pcb && (int32_t)(time_us_32() - dernier_rx) > CLIENT_IDLE_S * 1000000) {
            printf("Client inactif -> drop\n");
            client_perdu();
        }
        sleep_ms(1);
    }
}

// ------------------- hooks de test host (HOST_TEST uniquement) ----------------
// Compile UNIQUEMENT avec -DHOST_TEST (build host tests/host, gcc hote) :
// AUCUN effet sur le firmware Pico (le bloc est elimine sans -DHOST_TEST).
// Expose le parser de lignes + la fifo TX pour les tests de parsing host.
#ifdef HOST_TEST
void host_test_handle_line(char *line) { cmd_handle_line(line, SRC_TCP); }
void host_test_reset_state(void) {
    for (int i = 0; i < NB_SRC; i++) { auth_ok[i] = 0; req_drop[i] = 0; }
    rxlen = 0;
    tx_head = tx_tail = 0;
    req_dist = 0; telemetry_on = 0; req_ota_len = 0; req_reboot = 0;
    req_go = 0; req_turn = 0; req_sleep_s = 0; req_ota_sig_len = 0;
}
int host_test_tx_count(void) { return (tx_head - tx_tail + 8) % 8; }
const char *host_test_tx_get(int i) { return tx_fifo[(tx_tail + i) % 8]; }
void host_test_tx_clear(void) { tx_head = tx_tail = 0; }
#endif
=======
// net.c â€” serveur TCP raw lwIP (NO_SYS=1, API raw) + protocole texte '\n'
//          + canal de secours BLE (ble.c) + console locale USB CDC
//          + securite d'acces (lockout anti-bruteforce, rate-limit)
//          + arret d'urgence physique BOOTSEL.
// FUSION _work/integration de tous les chantiers :
//   p-secu    : LINE_USB console, lockout auth, rate-limit, help, BOOTSEL
//   p-ble     : SRC_TCP/SRC_BLE, auth_ok[] par source, cmd_handle_line, send_line_all
//   p-odo     : req_go/req_turn, odo/odo reset/go/turn/stall
//   p-alertes : req_status, alerts_poll, err lockout sur move/mot
//   p-conf    : req_cfg_save, settoken/wifi/set/get/conf, token = cfg.rover_token
//   p-logbox  : log*/rec/play/macro*/time, net_exec_line, macro_rec_hook
//   p-netplus : httpd_min_pump dans la boucle
//   p-tests   : hooks HOST_TEST (compiles uniquement avec -DHOST_TEST)
//
// Protocole (port 4242 TCP, BLE NUS, console USB ; lignes texte '\n') :
//   auth <token>  -> "ok auth" ; AUTH_MAX_FAILS echecs consecutifs -> "err lockout <s>"
//                    pendant AUTH_LOCKOUT_S (60 s), toute tentative refusee (meme bon token) ;
//                    compteur remis a 0 apres "ok auth" ; drop apres echec.
//                    Auth OBLIGATOIRE sur TCP et BLE, PAS sur la console USB (confiance physique).
//                    Le lockout partage TCP+BLE et survit a la deconnexion.
//   (rate-limit : max RATE_MAX_PER_S commandes/s par canal TCP/BLE, sinon "err rate")
//   ping                 -> pong
//   help                 -> liste des commandes
//   stop                 -> arret moteurs immediat (+ abandon go/turn en cours)
//   speed [min..max]     -> "speed <p>" (clamp = cfg.speed_min..cfg.speed_max, p-conf)
//   move vx vy w         -> mecanum [-100..100], anti-collision actif, "err obstacle"/"err lockout"
//   mot m1 m2 m3 m4      -> canaux directs [-3600..3600] -> "mot ok" ("err obstacle"/"err lockout")
//   telemetry 1|0        -> flux "tl ..." toutes les 50 ms (fan-out TCP+BLE via send_line_all)
//   imu                  -> imu ax ay az temp gx gy gz   (None si bus KO)
//   dist                 -> dist <cm> (ultrason SRF05, None si timeout) [HORS callback : req_dist]
//   scan                 -> scan_begin + 19x "pt <angle> <cm|None>" + scan_end
//   scan_start/scan_stop -> balayage continu / arret
//   pinscan              -> recherche paire TRIG/ECHO -> "pinscan: ..."
//   i2csc                -> "i2csc: 0:26 1:68 ..."
//   i2cr <adr_hex> <reg> [len] -> "i2cr <adr> <reg>: ..."
//   bat                  -> "bat <V>" | "bat None"
//   bias                 -> calibration biais IMU au repos (~10 s) -> "bias ..." [HORS callback]
//   diag                 -> diag wd=... ota_code=... magic=... match=...
//   status               -> status uptime_s=.. wifi=.. ssid=.. ip=.. bat=.. temp_c=.. tilt=.. lockout=.. ota=..
//                           [HORS callback : alerts_status_line appelle ota_diag_line, CRC ~100 ms]
//   odo                  -> "odo <c0> <c1> <c2> <c3> <dist_m>" ; "odo reset" -> "odo reset ok"
//   go <m>               -> avance/recule de m m, arret auto encodeurs -> "go_end <m>" [HORS callback]
//   turn <deg>           -> rotation sur place -> "turn_end <deg>" [HORS callback]
//   stall                -> "stall <n>" (nb de blocages detectes ; "warn stall" en direct)
//   time                 -> "time <ts_ms> synced=<0|1> iso=<...>" (RTC+SNTP)
//   log start|stop|status|dump|erase   -> black box flash : "log on" / "log off recs=<n>" /
//                           "log status ..." / flux "log ..."+"log_end" / "log erased sectors=15"
//   rec <nom> | rec stop -> "ok rec <nom>" / "ok rec_stop n=<n>" (enregistre mot/move/speed/stop)
//   play <nom>           -> "ok play <nom> n=<n>" ... "play_end <nom>"
//   macro list|del <nom>|save|load|erase -> "macro <nom> n=<n>"...+"macro_end" / "ok macro_*"
//   settoken <t>         -> change le token (RAM+flash) -> "ok settoken"
//   wifi list|add <ssid> <pass>|del <ssid> -> "wifi <i> <ssid>"...+"ok wifi_list" / "ok wifi_add"/"ok wifi_del"
//   set <cle> <v>        -> speed_min|speed_max|bat_warn_v|bat_crit_v|tilt_threshold_g|anti_patinage
//                           |powersave (0|1|2)|powersave_auto (0|1)
//                           -> "ok set <cle> <v>" (persistÃ© flash)
//   powersave [off|min|perf] -> "powersave <mode>" (PM CYW43, persistÃ©, OPT-IN CALIBRAGE 5c)
//   sleep [s]            -> "sleep <s>" puis sleep logiciel (1..3600 s) -> "wake"
//   get [cle]            -> "cfg <cle> <v>"... + "ok get" ("err unknown_key" si cle inconnue)
//   conf save|reset      -> "ok conf_save" / "ok conf_reset" (persistÃ© flash / retour usine)
//   reboot               -> bye + reboot
//   bootloader           -> BOOTSEL (reset_usb_boot) : flash USB sans bouton
//   flash <len>          -> OTA : "ready", <len> octets binaires, "ok <crc>" ;
//                           puis "reboot" applique l'OTA au boot.
//                           Si une cle Ed25519 est embarquee (OTA_ED25519_PUB) et
//                           cfg.ota_allow_unsigned==0 -> "err need_sign" (q-otasign)
//   flashs <len> <sig>   -> OTA SIGNEE (q-otasign) : sig = 128 car. hex (Ed25519 sur
//                           SHA-512 de l'image). Pass 1 : "ready", <len> octets recus
//                           et HASHES SEULEMENT (aucune ecriture flash), puis
//                           "ok_sig" (signature OK -> erase slot B + "ready" ->
//                           le client RENVOIE <len> octets -> "ok <crc>") ou
//                           "ko badsig" (AUCUNE ecriture flash, slot B inchange).
//                           len invalide -> "ko too_big" ; sig invalide -> "err bad_args" ;
//                           cle non definie -> "err no_key".
//
// REGLES lwIP (ne pas violer) :
//  - JAMAIS de tcp_write/tcp_output dans un callback : send_line empile, tx_flush envoie.
//  - ne JAMAIS retourner une erreur depuis tcp_recv_cb (lwIP tuerait le pcb).
//  - fermer le bon pcb (tpcb du callback), tcp_arg/recv/err/poll a NULL avant tcp_close.
//  - aucun busy-wait bloquant dans un callback lwIP : les traitements longs
//    (req_dist, req_bias_cal, req_go/turn, req_status, req_cfg_save, req_log_*,
//    req_macro_*, req_ota_len) sont des flags traites dans la boucle principale.
#include "config.h"
#include "net.h"
#include "ota.h"
#include "sensors.h"
#include "wifi.h"
#include "led.h"
#include "motors.h"
#include "odo.h"        // req_go/req_turn, odo_abort, odo_do_go/turn, odo_stall_check
#include "alerts.h"     // alerts_lockout, alerts_poll, alerts_status_line, req_status
#include "cfgstore.h"   // cfg (token, seuils), cfg_save
#include "clock.h"      // RTC/SNTP : time, clock_poll
#include "blackbox.h"   // log start/stop/dump/erase/status, bb_tick, req_log_*
#include "macro.h"      // rec/play/macro, macro_play_tick, req_macro_*
#include "httpd_min.h"  // httpd_min_pump : mini HTTP 8080 (meme boucle core0)
#include "ble.h"        // canal BLE (ROVER_BLE=0 -> tout compile sans)
#include "tls.h"        // canal TLS 4243 (ROVER_TLS=0 -> tout compile sans, tls.h vide)
#include "bootsel.h"    // BOOTSEL e-stop
#include "power.h"      // q-lowpower : vbus, PM CYW43, powersave_auto, sleep

struct tcp_pcb *srv_pcb = NULL;
struct tcp_pcb *cli_pcb = NULL;
volatile int req_reboot = 0;
static volatile int auth_ok[NB_SRC];  // par source (TCP/BLE/USB/TLS) : 1 apres "auth <token>"
static volatile int req_drop[NB_SRC]; // par source : 1 = deconnecter apres flush (auth KO)
static int cur_src = SRC_TCP;      // source courante (sticky) des reponses send_line()

// lockout anti-bruteforce : les echecs persistent ENTRE les clients et entre
// TCP/BLE (c'est le but) ; remis a 0 apres un "ok auth".
static int auth_fail_count = 0;          // echecs d'auth consecutifs
static uint32_t auth_lockout_until = 0;  // 0 = pas de lockout actif

// rate-limit : fenetre glissante d'exactement RATE_MAX_PER_S commandes / 1 s, par canal
// [0]=SRC_TCP [1]=SRC_BLE [2]=SRC_TLS (SRC_USB non limite) â€” PARTAGE sur tous les
// canaux distants (q-tls : le canal TLS a son propre ring, meme borne).
static uint32_t rate_ring[3][RATE_MAX_PER_S];
static int rate_n[3] = {0, 0, 0}, rate_pos[3] = {0, 0, 0};
static int rate_idx(int src) { return src == SRC_TCP ? 0 : (src == SRC_BLE ? 1 : 2); }

static char rxbuf[4096];
static size_t rxlen = 0;
static uint32_t dernier_rx = 0;
static volatile int req_dist = 0;      // mesure ultrason differee (hors callback)
static volatile int req_go = 0;        // "go <m>" differe : boucle fermee encodeurs, hors callback
static volatile double req_go_m = 0.0;
static volatile int req_turn = 0;      // "turn <deg>" differe : rotation encodeurs + gyro Z
static volatile double req_turn_deg = 0.0;
static volatile int telemetry_on = 0;  // 1 = envoie des lignes brutes "tl ..." toutes les 50 ms
static volatile long req_ota_len = 0;  // flash <len> differe (park core1 hors callback)
static volatile long req_ota_sig_len = 0;  // flashs <len> <sig> differe (pass 1 hash seule, AUCUNE flash)
static uint8_t req_ota_sig[64];            // signature recue avec "flashs"
static volatile int req_pinscan = 0;   // pinscan differe (~1 s, JAMAIS dans un callback lwIP)
static volatile int req_i2csc = 0;     // scan bus I2C differe (224 x ~1 ms, hors callback)
static volatile int req_diag = 0;      // diag differe (CRC 520 Ko, hors callback)
static volatile uint32_t req_sleep_s = 0;  // q-lowpower : "sleep <s>" differe (bloque la boucle
                                            // principale, watchdog nourri dans power_do_sleep)
static volatile int in_recv = 0;       // garde anti-reentrance de tcp_recv_cb
// staging : octets binaires recus dans le MEME segment que "flash <len>\n"
static uint8_t ota_pre[1024];
static size_t  ota_pre_len = 0;

// file circulaire 8 x 192 : on ne perd rien si tcp_write -> ERR_MEM
// (192 = la ligne "status" complete tient meme avec un long ssid + vbus=/pm=)
static char tx_fifo[8][192];
static int tx_head = 0, tx_tail = 0;

// programme une sauvegarde flash de la config (p-conf) : faite dans la boucle
// principale, hors callback lwIP (park core1 + erase/program, watchdog nourri
// dans cfg_save), puis envoie resp si OK ("err flash" sinon).
static volatile int req_cfg_save = 0;
static char cfg_save_resp[96];

static void cfg_schedule_save(const char *resp) {
    strncpy(cfg_save_resp, resp, sizeof cfg_save_resp - 1);
    cfg_save_resp[sizeof cfg_save_resp - 1] = 0;
    req_cfg_save = 1;
}

void send_line(const char *s) {
    // console USB locale : la source de la ligne en cours est USB -> reponse en printf
    if (cur_src == SRC_USB) { fputs(s, stdout); return; }
#if ROVER_BLE
    if (cur_src == SRC_BLE) { ble_send_line(s); return; }
#endif
#if ROVER_TLS
    if (cur_src == SRC_TLS) { tls_send_line(s); return; }   // canal TLS 4243 (tls.c)
#endif
    // TCP (defaut) : fifo, jamais de tcp_write en callback
    int next = (tx_head + 1) % 8;
    if (next != tx_tail) {
        strncpy(tx_fifo[tx_head], s, 191);
        tx_fifo[tx_head][191] = 0;
        tx_head = next;
    }
}

// Fan-out telemetrie : vers tous les canaux distants connectes ET authentifies
// (fifo TCP si client TCP ; notify BLE si central BLE connecte + auth_ok[SRC_BLE]).
// La console USB locale n'est pas noyee (elle ne recoit que les reponses a ses
// propres commandes, via send_line).
void send_line_all(const char *s) {
    if (cli_pcb && auth_ok[SRC_TCP]) {   // C7 : jamais de telemetrie a un pair non authentifie
        int next = (tx_head + 1) % 8;
        if (next != tx_tail) {
            strncpy(tx_fifo[tx_head], s, 191);
            tx_fifo[tx_head][191] = 0;
            tx_head = next;
        }
    }
#if ROVER_BLE
    if (ble_is_connected() && auth_ok[SRC_BLE]) ble_send_line(s);
#endif
#if ROVER_TLS
    if (tls_is_connected() && auth_ok[SRC_TLS]) tls_send_line(s);   // C7 : jamais a un pair TLS non auth
#endif
}

static bool tx_room(void) { return ((tx_head + 1) % 8) != tx_tail; }

void tx_flush(void) {
    if (!cli_pcb) { tx_head = tx_tail = 0; return; }
    while (cli_pcb && tx_tail != tx_head) {
        const char *s = tx_fifo[tx_tail];
        err_t e = ERR_OK;
        if (tcp_sndbuf(cli_pcb) >= strlen(s))
            e = tcp_write(cli_pcb, s, strlen(s), TCP_WRITE_FLAG_COPY);
        if (e == ERR_OK) {
            tcp_output(cli_pcb);
            tx_tail = (tx_tail + 1) % 8;
        } else if (e == ERR_MEM) {
            break;                            // temporaire : reessai au prochain tour
        } else {
            tx_tail = (tx_tail + 1) % 8;       // erreur definitive : ligne perdue, pas de blocage
        }
    }
}

static void rate_reset(int src) {
    if (src == SRC_USB) return;   // USB local : pas de rate-limit
    int i = rate_idx(src);
    rate_n[i] = 0; rate_pos[i] = 0;
}

// Fenetre glissante 1 s : autorise si moins de RATE_MAX_PER_S commandes
// ont ete acceptees dans la derniere seconde (par canal).
static bool rate_allow(int src) {
    if (src == SRC_USB) return true;   // USB local : pas de rate-limit
    int i = rate_idx(src);
    uint32_t now = time_us_32();
    if (rate_n[i] == RATE_MAX_PER_S && (int32_t)(now - rate_ring[i][rate_pos[i]]) < 1000000)
        return false;   // ring plein et le plus vieux est < 1 s -> 21e commande en 1 s
    rate_ring[i][rate_pos[i]] = now;
    rate_pos[i] = (rate_pos[i] + 1) % RATE_MAX_PER_S;
    if (rate_n[i] < RATE_MAX_PER_S) rate_n[i]++;
    return true;
}

int net_any_client(void) {
#if ROVER_BLE
    if (ble_is_connected()) return 1;
#endif
#if ROVER_TLS
    if (tls_is_connected()) return 1;
#endif
    return cli_pcb != NULL;
}

// q-lowpower : 1 si un mouvement/OTA est en cours ou en attente (go/turn/OTA,
// y compris la pass 1 "flashs" qui hashe) : le mode auto power-save ne
// s'engage pas pendant (consigne "pas de go/turn en cours").
int net_move_busy(void) {
    return req_go || req_turn || ota_mode || ota_erasing_now() || ota_hash_mode;
}

// Scan des deux bus I2C, borne et decoupe en lignes < 160 o, SOUS le mutex I2C0
// (core1 partage I2C0 avec les moteurs). A appeler UNIQUEMENT hors callback lwIP
// (224 x i2c_read_timeout_us ~ 224 ms). Fix C8 : l'ancien code faisait
// "sizeof b - p" en size_t -> snprintf NON borne si le bus ACK en masse.
static void i2c_scan_line(void) {
    char b[160];
    motors_i2c_lock();
    int p = snprintf(b, sizeof b, "i2csc:");
    for (int bus = 0; bus < 2; bus++) {
        i2c_inst_t *ii = bus == 0 ? i2c0 : i2c1;
        for (int adr = 0x08; adr < 0x78; adr++) {
            uint8_t d;
            int r = i2c_read_timeout_us(ii, adr, &d, 1, false, 1000);
            if (r < 0) continue;                                  // pas de device
            if (p > (int)sizeof b - 8) {                          // garde anti-debordement
                motors_i2c_unlock();
                send_line(b);
                motors_i2c_lock();
                p = snprintf(b, sizeof b, "i2csc:");
            }
            p += snprintf(b + p, sizeof b - (size_t)p, " %d:%02x", bus, adr);
        }
    }
    motors_i2c_unlock();
    snprintf(b + p, sizeof b - (size_t)p, "\n");
    send_line(b);
}

void client_oublie(void) {
    cli_pcb = NULL;
    auth_ok[SRC_TCP] = 0;
    req_drop[SRC_TCP] = 0;
    rxlen = 0;
    tx_head = tx_tail = 0;
    rate_reset(SRC_TCP);             // rate-limit : par client TCP
    req_go = 0; req_turn = 0;        // abandon des deplacements en boucle fermee
    odo_abort = 1;
    telemetry_on = 0;                // C7 : plus de fuite de "tl" vers le prochain client
    req_ota_len = 0;                 // sinon un "flash" orphelin parque core1 sans client
    req_ota_sig_len = 0;             // idem pour "flashs" (ota_abort arrete la pass 1 hash)
    req_dist = 0; req_pinscan = 0; req_i2csc = 0; req_diag = 0; req_bias_cal = 0;
    req_sleep_s = 0;                 // q-lowpower : pas de sleep orphelin sans client
    ota_pre_len = 0;
    // PAS de reset de auth_fail_count / auth_lockout_until : le lockout
    // anti-bruteforce doit survivre a la deconnexion du client.
    scan_stop_all_silent();      // stoppe le scan sans repondre (pas de client)
    ota_abort();                 // arrete l'erase slot B en cours AVANT de reveiller core1
    core1_pause = 0;             // reveille core1 si parque (OTA interrompue)
    __compiler_memory_barrier();
    __sev();
    moteurs_stop();              // plus de client -> moteurs a 0
    // black box / macros : annule dump en cours et ops flash differees ; le log
    // lui-meme (bb_active) continue â€” c'est une black box, il survit au client.
    bb_dump_stop();
    macro_rec_stop_silent();
    macro_play_stop_silent();
    req_log_erase = req_log_dump = 0;
    req_macro_save = req_macro_erase = 0;
    led_state = wifi_mode_sta ? LED_WIFI_OK : LED_AP;
    printf("Client perdu -> STOP moteurs\n");
}

void client_perdu(void) {
    if (cli_pcb) {
        struct tcp_pcb *p = cli_pcb;
        tcp_arg(p, NULL);
        tcp_recv(p, NULL);
        tcp_err(p, NULL);
        tcp_poll(p, NULL, 0);
        if (tcp_close(p) != ERR_OK) tcp_abort(p);
    }
    client_oublie();
}

// --- etat du canal BLE (appele par ble.c) ---
void net_ble_reset(void) {
    auth_ok[SRC_BLE] = 0;
    req_drop[SRC_BLE] = 0;
    rate_reset(SRC_BLE);
    req_go = 0; req_turn = 0;   // abandon go/turn en cours sur perte du canal BLE
    odo_abort = 1;
}

int net_ble_consume_drop(void) {
    if (req_drop[SRC_BLE]) { req_drop[SRC_BLE] = 0; return 1; }
    return 0;
}

// ----------------------------- wrapper rate-limit generique --------------------
// Applique rate_allow(src) puis cmd_handle_line(line, src) ; "err rate" sinon.
// Utilise par tls.c (SRC_TLS) comme handle_line_tcp l'est pour SRC_TCP.
void net_handle_line_remote(char *line, int src) {
    if (!rate_allow(src)) {
        cur_src = src;
        send_line("err rate\n");   // au-dela : commande ignoree
        return;
    }
    cmd_handle_line(line, src);
}

// 1 si une reception OTA ("flash <len>"/"flashs <len> <sig>") est en attente dans
// la boucle principale : le canal qui vient de parser la ligne doit stage le
// binaire qui suit dans le meme segment (ota_pre cote canal).
int net_req_ota_pending(void) { return req_ota_len != 0 || req_ota_sig_len != 0; }

// ----------------------------- etat du canal TLS (tls.c) -----------------------
#if ROVER_TLS
void net_tls_reset(void) {
    auth_ok[SRC_TLS] = 0;
    req_drop[SRC_TLS] = 0;
    rate_reset(SRC_TLS);
    req_go = 0; req_turn = 0;   // abandon go/turn en cours sur perte du canal TLS
    odo_abort = 1;
}

int net_tls_consume_drop(void) {
    if (req_drop[SRC_TLS]) { req_drop[SRC_TLS] = 0; return 1; }
    return 0;
}

void net_tls_accepted(void) {
    cur_src = SRC_TLS;
    net_tls_reset();
    send_line("hello\n");   // le client doit repondre "auth <ROVER_TOKEN>"
}
#endif

// ----------------------------- protocole texte --------------------------------
// comparaison du token (simple ; le token est un secret partage, pas un hash)
static bool token_eq(const char *s) {
    const char *t = cfg.rover_token;   // token courant (modifiable par "settoken", persiste par cfgstore)
    size_t i = 0;
    while (t[i] && s[i]) { if (t[i] != s[i]) return false; i++; }
    return t[i] == 0 && s[i] == 0;
}

// ----------------------------- commande help ----------------------------------
static void cmd_help(void) {
    static const char *h[] = {
        "help: commandes (TCP 4242 + TLS 4243 si ROVER_TLS + BLE NUS + console USB ; auth requise sur TCP/TLS/BLE)",
        "auth <token>     auth TCP/BLE ; 5 echecs -> err lockout <s> (60 s)",
        "ping             -> pong",
        "stop             arret moteurs immediat (+ abandon go/turn)",
        "speed [min..max] vitesse % -> speed <p> (clamp cfg.speed_min..max)",
        "move vx vy w     mecanum [-100..100] (anti-collision actif)",
        "mot m1 m2 m3 m4  canaux directs [-3600..3600] -> mot ok",
        "telemetry 1|0    flux 'tl ...' toutes les 50 ms (TCP+BLE) -> telemetry on|off",
        "imu              -> imu ax ay az temp gx gy gz | imu None",
        "dist             -> dist <cm> | dist None (SRF05)",
        "scan             -> scan_begin, pt <angle> <cm|None> x19, scan_end",
        "scan_start       balayage continu ; scan_stop -> scan_end",
        "pinscan          recherche paire TRIG/ECHO -> pinscan: ...",
        "i2csc            -> i2csc: <bus>:<adr> ...",
        "i2cr <adr_hex> <reg> [len]  lecture reg I2C0 -> i2cr <adr> <reg>: ...",
        "bat              -> bat <V> | bat None",
        "bias             calibration biais IMU au repos ~10 s -> bias ...",
        "diag             -> diag wd=.. ota_code=.. magic=.. match=..",
        "status           -> status uptime_s=.. wifi=.. ssid=.. ip=.. bat=.. temp_c=.. tilt=.. lockout=.. ota=..",
        "odo [reset]      -> odo c0 c1 c2 c3 dist_m | odo reset ok",
        "go <m>           avance/recule de m m -> go_end <m> (err obstacle si < 25 cm)",
        "turn <deg>       rotation sur place -> turn_end <deg>",
        "stall            -> stall <n> (blocages detectes ; warn stall en direct)",
        "time             -> time <ts_ms> synced=<0|1> iso=<...>",
        "log start|stop|status|dump|erase  black box -> log on / log off recs=n / log status ... / log ... log_end / log erased sectors=15",
        "rec <nom>|rec stop   enregistre mot/move/speed/stop -> ok rec <nom> / ok rec_stop n=<n>",
        "play <nom>           rejoue -> ok play <nom> n=<n> ... play_end <nom>",
        "macro list|del <nom>|save|load|erase -> macro <nom> n=<n> ... macro_end / ok macro_*",
        "settoken <t>     nouveau token (RAM+flash) -> ok settoken",
        "wifi list|add <ssid> <pass>|del <ssid> -> wifi <i> <ssid> ... ok wifi_*",
        "set <cle> <v>    speed_min|speed_max|bat_warn_v|bat_crit_v|tilt_threshold_g|anti_patinage|powersave|powersave_auto|ota_allow_unsigned -> ok set <cle> <v>",
        "get [cle]        -> cfg <cle> <v> ... ok get",
        "conf save|reset  persiste la config en flash / retour usine -> ok conf_save|ok conf_reset",
        "powersave [off|min|perf]  PM CYW43 -> powersave <mode> (persiste ; OPT-IN, freezes connus CALIBRAGE 5c ; off=NONE_PM defaut)",
        "sleep [s]        sleep logiciel 1..3600 s (moteurs stop, PM max, CPU 48 MHz) -> sleep <s> puis wake ; OPT-IN",
        "flash <len>      OTA : ready + <len> octets + ok <crc> ; reboot applique (err need_sign si cle Ed25519 definie et ota_allow_unsigned=0)",
        "flashs <len> <sig_hex128>  OTA signÃ©e : ready + <len> octets (hash seul) + ok_sig|ko badsig, puis ready + <len> octets + ok <crc>",
        "reboot           -> bye + redemarrage",
        "bootloader       -> bootloader + reset BOOTSEL (flash USB)",
        "help             cette liste",
        NULL
    };
    for (int i = 0; h[i]; i++) {
        char b[160];
        snprintf(b, sizeof b, "%s\n", h[i]);
        send_line(b);
    }
}

// ----------------------------- parser commun ----------------------------------
// Appelable hors contexte TCP (BLE, console USB) : cur_src decide du puits de
// send_line (fifo TCP / notify BLE / printf USB). Modifie "line" (strtok).
static void handle_line(char *line) {
    // garde-fou : pendant une reception OTA (binaire ou pass 1 hash "flashs"),
    // seules les commandes de lecture passent
    // (+ "stop" : arreter les moteurs ne touche pas a la flash, c'est une securite)
    if ((ota_mode || ota_hash_mode) && strncmp(line, "ping", 4) && strncmp(line, "diag", 4) &&
        strncmp(line, "imu", 3) && strncmp(line, "dist", 4) && strncmp(line, "stop", 4) &&
        strncmp(line, "status", 6) && strncmp(line, "help", 4)) {
        send_line("err busy_ota\n");
        return;
    }
#if LOG_VERBOSE
    printf("RX: %s\n", line);
#endif
    // snapshot de la ligne brute AVANT strtok (strtok modifie line) :
    // sert a enregistrer la commande dans une macro ("rec <nom>").
    char rawline[96];
    strncpy(rawline, line, sizeof rawline - 1);
    rawline[sizeof rawline - 1] = 0;
    char *parts[8];
    int n = 0;
    for (char *p = strtok(line, " \t"); p && n < 8; p = strtok(NULL, " \t"))
        parts[n++] = p;
    if (n == 0) return;

    // Auth obligatoire sur TCP et BLE : tant que la source n'a pas envoye
    // "auth <token>", AUCUNE commande n'est executee (le port TCP peut etre
    // public via un relais VPS ; le canal BLE est sniffable a proximite).
    // Lockout anti-bruteforce (partage TCP+BLE, survit aux deconnexions) :
    // apres AUTH_MAX_FAILS echecs consecutifs, toute tentative est refusee
    // pendant AUTH_LOCKOUT_S ("err lockout <s>").
    if (cur_src != SRC_USB && !auth_ok[cur_src]) {
        uint32_t now = time_us_32();
        if (auth_lockout_until && (int32_t)(now - auth_lockout_until) < 0) {
            uint32_t rem = (auth_lockout_until - now + 999999u) / 1000000u;
            char b[40];
            snprintf(b, sizeof b, "err lockout %lu\n", (unsigned long)rem);
            send_line(b);
            req_drop[cur_src] = 1;   // deconnexion apres flush, traitee dans la boucle principale
            return;
        }
        if (n >= 2 && !strcmp(parts[0], "auth") && token_eq(parts[1])) {
            auth_ok[cur_src] = 1;
            auth_fail_count = 0;      // compteur remis a 0 apres un "ok auth"
            auth_lockout_until = 0;
            send_line("ok auth\n");
            printf("Client authentifie (src=%d)\n", cur_src);
        } else {
            auth_fail_count++;
            printf("Auth echec %d/%d (src=%d)%s\n", auth_fail_count, AUTH_MAX_FAILS, cur_src,
                   auth_fail_count >= AUTH_MAX_FAILS ? " -> LOCKOUT" : "");
            if (auth_fail_count >= AUTH_MAX_FAILS) {
                auth_lockout_until = now + (uint32_t)AUTH_LOCKOUT_S * 1000000u;
                char b[40];
                snprintf(b, sizeof b, "err lockout %d\n", AUTH_LOCKOUT_S);
                send_line(b);
            } else {
                send_line("err auth\n");
            }
            req_drop[cur_src] = 1;   // deconnexion apres flush, traitee dans la boucle principale
        }
        return;
    }
    // Console USB locale = confiance physique : PAS d'auth. "auth" repond "ok auth"
    // SANS toucher a auth_ok (qui est l'etat des canaux distants, pas de la console).
    if (cur_src == SRC_USB && !strcmp(parts[0], "auth")) {
        send_line("ok auth\n");
        return;
    }

    if (!strcmp(parts[0], "ping")) {
        send_line("pong\n");
    } else if (!strcmp(parts[0], "help")) {
        cmd_help();
    } else if (!strcmp(parts[0], "stop")) {
        macro_rec_hook(rawline);       // enregistre dans la macro en cours (si rec)
        moteurs_stop();
        odo_abort = 1;                 // abandon aussi un go/turn en cours
        dernier_move = time_us_32();
    } else if (!strcmp(parts[0], "speed")) {
        macro_rec_hook(rawline);
        // speed -> affiche ; speed <min..max> -> % applique a la commande move
        if (n >= 2) {
            char *e = NULL;
            long p = strtol(parts[1], &e, 10);
            if (e == parts[1] || *e) send_line("err bad_args\n");
            else {
                if (p < cfg.speed_min) p = cfg.speed_min;   // clamp [speed_min..speed_max] % (cfgstore)
                if (p > cfg.speed_max) p = cfg.speed_max;
                speed_pct = (int)p;
            }
        }
        char b[32];
        snprintf(b, sizeof b, "speed %d\n", speed_pct);
        send_line(b);
    } else if (!strcmp(parts[0], "move") && n >= 4) {
        // move vx vy w : vx=avant, vy=droite, w=rotation droite, chacun [-100..100]
        macro_rec_hook(rawline);
        // lockout (bat_crit ou tilt, voir alerts.c) : mouvement refuse, moteurs a 0
        if (alerts_lockout()) {
            moteurs_stop();
            send_line("err lockout\n");
            printf("move refuse: lockout (bat_crit/tilt)\n");
        } else {
            char *e1 = NULL, *e2 = NULL, *e3 = NULL;
            long vx = strtol(parts[1], &e1, 10);
            long vy = strtol(parts[2], &e2, 10);
            long w  = strtol(parts[3], &e3, 10);
            if (e1 == parts[1] || *e1 || e2 == parts[2] || *e2 || e3 == parts[3] || *e3)
                send_line("err bad_args\n");
            else {
                // anti-collision : ralentissement proportionnel ou blocage avant
                int gvx = (int)vx, gvy = (int)vy, gw = (int)w;
                if (collision_gate_move(&gvx, &gvy, &gw) == 0) {
                    send_line("err obstacle\n");
                    printf("AC: move bloque (obstacle %.0f cm)\n", obstacle_cm());
                } else {
                    if (gvx != vx || gvy != vy || gw != w)
                        printf("AC: ralentissement %.0f cm -> (%d,%d,%d)\n",
                               obstacle_cm(), gvx, gvy, gw);
                    move_set(gvx, gvy, gw);
                    dernier_move = time_us_32();
                }
            }
        }
    } else if (!strcmp(parts[0], "mot") && n >= 5) {
        macro_rec_hook(rawline);
        // lockout (bat_crit ou tilt) : canaux directs refuses aussi
        if (alerts_lockout()) {
            moteurs_stop();
            send_line("err lockout\n");
            printf("mot refuse: lockout (bat_crit/tilt)\n");
        } else {
            // mot m1 m2 m3 m4 : canaux directs, clamp [-3600..3600] (doc Yahboom)
            char *e[4]; int32_t c[4]; bool okm = true;
            for (int i = 0; i < 4; i++) {
                c[i] = (int32_t)strtol(parts[i+1], &e[i], 10);
                if (e[i] == parts[i+1] || *e[i] != 0) okm = false;
            }
            if (!okm) send_line("err bad_args\n");
            else {
                // anti-collision : bloque "mot" si obstacle proche et composante avant
                // (Yahboom : canaux negatifs = avant)
                float d = obstacle_cm();
                int32_t sum = c[0] + c[1] + c[2] + c[3];
                if (d >= 0 && d < OBSTACLE_STOP_CM && sum < 0) {
                    send_line("err obstacle\n");
                    printf("AC: mot bloque (obstacle %.0f cm)\n", d);
                } else {
                    set_cons(c[0], c[1], c[2], c[3]);   // core1 appliquera avec la rampe
                    dernier_move = time_us_32();
                    send_line("mot ok\n");
                }
            }
        }
    } else if (!strcmp(parts[0], "telemetry")) {
        // telemetry 1|0 : flux de donnees pour la carte cote PC, toutes les 50 ms :
        // "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz <seq> <vbat> <temp>" (15 champs ;
        // les 12 premiers identiques a l'ancien format) ; imu corrigee du biais calibre
        // (commande "bias"), '-' si IMU KO ; seq = compteur anti-doublon/retard
        telemetry_on = (n >= 2 && parts[1][0] == '1');
        send_line(telemetry_on ? "telemetry on\n" : "telemetry off\n");
    } else if (!strcmp(parts[0], "pinscan")) {
        // ~1 s avec cyw43_arch_poll() re-entrant : JAMAIS depuis un callback lwIP
        req_pinscan = 1;
    } else if (!strcmp(parts[0], "i2csc")) {
        // 224 transactions I2C (~224 ms) : differe dans la boucle principale,
        // traite par i2c_scan_line() borne + sous mutex (fix C8)
        req_i2csc = 1;
    } else if (!strcmp(parts[0], "bat")) {
        float v = lire_batterie_v();
        char b[32];
        if (v < 0) strcpy(b, "bat None\n");
        else snprintf(b, sizeof b, "bat %.1f\n", v);
        send_line(b);
    } else if (!strcmp(parts[0], "i2cr") && n >= 3) {
        // sonde lecture registre I2C0 : i2cr <adr_hex> <reg> <len 1..16>
        char *e1 = NULL, *e2 = NULL, *e3 = NULL;
        long adr = strtol(parts[1], &e1, 16);
        long reg = strtol(parts[2], &e2, 0);
        long len = n >= 4 ? strtol(parts[3], &e3, 0) : 4;
        if (e1 == parts[1] || *e1 || e2 == parts[2] || *e2 || (n >= 4 && (e3 == parts[3] || *e3)) ||
            adr < 0x08 || adr > 0x77 || reg < 0 || reg > 0xFF || len < 1 || len > 16) {
            send_line("err bad_args\n");
        } else {
            uint8_t b[16] = {0};
            motors_i2c_read((uint8_t)adr, (uint8_t)reg, b, (int)len);
            char b2[96]; int p = snprintf(b2, sizeof b2, "i2cr %02lx %02lx:", adr, reg);
            for (int i = 0; i < len; i++) p += snprintf(b2 + p, sizeof b2 - p, " %02x", b[i]);
            p += snprintf(b2 + p, sizeof b2 - p, "\n");
            send_line(b2);
        }
    } else if (!strcmp(parts[0], "bias")) {
        // calibration biais IMU au repos (~10 s, rover immobile) :
        // traitee dans la boucle principale, PAS dans ce callback lwIP
        req_bias_cal = 1;
    } else if (!strcmp(parts[0], "imu")) {
        int16_t v[7];
        char b[96];
        if (lire_imu(v) == 0)
            snprintf(b, sizeof b, "imu %d %d %d %d %d %d %d\n",
                     v[0],v[1],v[2],v[3],v[4],v[5],v[6]);
        else strcpy(b, "imu None\n");
        send_line(b);
    } else if (!strcmp(parts[0], "dist")) {
        // mesure differee dans la boucle principale : lire_distance_cm busy-wait
        // jusqu'a 40 ms, interdit dans un callback lwIP (poll re-entrant)
        req_dist = 1;
    } else if (!strcmp(parts[0], "scan")) {
        scan_start_oneshot();
    } else if (!strcmp(parts[0], "scan_start")) {
        scan_start_continu();
    } else if (!strcmp(parts[0], "scan_stop")) {
        scan_stop_all();
    } else if (!strcmp(parts[0], "diag")) {
        // ota_diag_line balaie jusqu'a 520 Ko (CRC) : hors callback lwIP
        req_diag = 1;
    } else if (!strcmp(parts[0], "status")) {
        // ligne construite dans la boucle principale (hors callback lwIP) :
        // alerts_status_line() appelle ota_diag_line() (CRC slot B ~100 ms)
        req_status = 1;
    } else if (!strcmp(parts[0], "odo")) {
        // odo -> "odo <c0> <c1> <c2> <c3> <dist_m>" : compteurs encodeurs cumules
        // depuis le boot + distance moyenne des 4 roues en metres ;
        // "odo reset" remet les compteurs a 0.
        if (n >= 2 && !strcmp(parts[1], "reset")) {
            odo_reset();
            send_line("odo reset ok\n");
        } else {
            int32_t c[4];
            odo_get(c);
            char b[96];
            snprintf(b, sizeof b, "odo %ld %ld %ld %ld %.4f\n",
                     (long)c[0], (long)c[1], (long)c[2], (long)c[3], odo_dist_m());
            send_line(b);
        }
    } else if (!strcmp(parts[0], "go") && n >= 2) {
        // go <m> : avance de m metres (signe = avant/arriere), arret auto quand le
        // parcours encodeurs est atteint -> "go_end <m_atteint>" ; traite hors
        // callback lwIP via req_go (boucle principale, watchdog nourri)
        char *e = NULL;
        double m = strtod(parts[1], &e);
        if (e == parts[1] || *e || m > 10.0 || m < -10.0) send_line("err bad_args\n");
        else if (m > 0 && obstacle_cm() < OBSTACLE_STOP_CM) {
            // securite : refuse d'avancer vers un obstacle (lecture seule)
            send_line("err obstacle\n");
            printf("AC: go avant refuse (obstacle %.0f cm)\n", obstacle_cm());
        } else {
            req_go_m = m;
            req_go = 1;
        }
    } else if (!strcmp(parts[0], "turn") && n >= 2) {
        // turn <deg> : rotation sur place (signe = droite/gauche), arret auto sur
        // difference de parcours roues gauche/droite (voie ~0.16 m), gyro Z en
        // secours -> "turn_end <deg_atteint>" ; traite hors callback via req_turn
        char *e = NULL;
        double d = strtod(parts[1], &e);
        if (e == parts[1] || *e || d > 1080.0 || d < -1080.0) send_line("err bad_args\n");
        else {
            req_turn_deg = d;
            req_turn = 1;
        }
    } else if (!strcmp(parts[0], "stall")) {
        // nb de blocages (stall) detectes depuis le boot ; "warn stall" est aussi
        // envoye en direct au moment de la detection
        char b[32];
        snprintf(b, sizeof b, "stall %d\n", odo_stall_count);
        send_line(b);
    } else if (!strcmp(parts[0], "time")) {
        // heure courante : ts ms (unix si RTC cale SNTP, sinon uptime) + iso
        char b[96], iso[32];
        clock_format(iso, sizeof iso);
        snprintf(b, sizeof b, "time %lld synced=%d iso=%s\n",
                 (long long)clock_ts_ms(), clock_is_synced(), iso);
        send_line(b);
    } else if (!strcmp(parts[0], "log")) {
        // black box flash : log start | stop | status | dump | erase
        const char *sub = n >= 2 ? parts[1] : "status";
        if (!strcmp(sub, "start")) {
            if (bb_start() == 0) send_line("log on\n");
            else send_line("err already_on\n");
        } else if (!strcmp(sub, "stop")) {
            if (bb_is_active()) {
                int t = bb_stop();
                char b[48];
                snprintf(b, sizeof b, "log off recs=%d\n", t);
                send_line(b);
            } else send_line("err not_on\n");
        } else if (!strcmp(sub, "status")) {
            char b[192];
            bb_status_line(b, sizeof b);
            send_line(b);
        } else if (!strcmp(sub, "dump")) {
            // flux de "log <ts> ..." + "log_end", emis par paquets depuis la
            // boucle principale (req traite hors callback lwIP)
            if (bb_is_dumping()) send_line("err busy_dump\n");
            else req_log_dump = 1;
        } else if (!strcmp(sub, "erase")) {
            // erase des 15 secteurs en boucle principale (park core1 + flash)
            if (bb_is_dumping()) send_line("err busy_dump\n");
            else req_log_erase = 1;
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "rec")) {
        // rec <nom> : demarre l'enregistrement des commandes mot/move/speed/stop
        // rec stop  : arrete
        if (n >= 2 && !strcmp(parts[1], "stop")) {
            int nn = macro_rec_stop();
            if (nn < 0) send_line("err not_recording\n");
            else {
                char b[48];
                snprintf(b, sizeof b, "ok rec_stop n=%d\n", nn);
                send_line(b);
            }
        } else if (n >= 2) {
            int r = macro_rec_start(parts[1]);
            if (r == 0) {
                char b[48];
                snprintf(b, sizeof b, "ok rec %s\n", parts[1]);
                send_line(b);
            } else if (r == -2) send_line("err macro_full\n");
            else send_line("err busy\n");   // rec ou play deja en cours
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "play") && n >= 2) {
        // rejoue la macro (execute dans la boucle principale, avec les delais relatifs)
        int r = macro_play_start(parts[1]);
        if (r > 0) {
            char b[64];
            snprintf(b, sizeof b, "ok play %s n=%d\n", parts[1], r);
            send_line(b);
        } else if (r == -2) send_line("err not_found\n");
        else send_line("err busy\n");
    } else if (!strcmp(parts[0], "macro")) {
        const char *sub = n >= 2 ? parts[1] : "list";
        if (!strcmp(sub, "list")) {
            macro_list_send();
        } else if (!strcmp(sub, "del") && n >= 3) {
            int r = macro_del(parts[2]);
            if (r == 0) {
                char b[48];
                snprintf(b, sizeof b, "ok macro_del %s\n", parts[2]);
                send_line(b);
            } else send_line("err not_found\n");
        } else if (!strcmp(sub, "save")) {
            req_macro_save = 1;    // erase+program flash en boucle principale
        } else if (!strcmp(sub, "load")) {
            int m = 0, c = 0;
            if (macro_flash_load(&m, &c) == 0) {
                char b[64];
                snprintf(b, sizeof b, "ok macro_loaded macros=%d cmds=%d\n", m, c);
                send_line(b);
            } else {
                send_line("err empty\n");
            }
        } else if (!strcmp(sub, "erase")) {
            req_macro_erase = 1;   // erase secteur 0x1EF000 en boucle principale
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "settoken")) {
        // settoken <nouveau> : change le token en RAM (cfg.rover_token) + flash
        if (n < 2 || !parts[1][0] || strlen(parts[1]) >= CFG_TOKEN_LEN) send_line("err bad_args\n");
        else {
            memset(cfg.rover_token, 0, sizeof cfg.rover_token);
            strcpy(cfg.rover_token, parts[1]);
            cfg_schedule_save("ok settoken\n");
            printf("CFG: token modifie (save flash programmee)\n");
        }
    } else if (!strcmp(parts[0], "wifi")) {
        // wifi list | wifi add <ssid> <pass> | wifi del <ssid>
        if (n < 2) send_line("err bad_args\n");
        else if (!strcmp(parts[1], "list")) {
            char b[80];
            for (int i = 0; i < WIFI_NB_SSID; i++) {
                const char *s = wifi_cfg_ssid(i);
                if (s && s[0]) { snprintf(b, sizeof b, "wifi %d %s\n", i, s); send_line(b); }
            }
            send_line("ok wifi_list\n");
        } else if (!strcmp(parts[1], "add") && n >= 4) {
            if (strlen(parts[2]) > CFG_SSID_LEN || strlen(parts[3]) > CFG_PASS_LEN)
                send_line("err bad_args\n");
            else if (wifi_cfg_add(parts[2], parts[3]) < 0)
                send_line("err wifi_full\n");
            else
                cfg_schedule_save("ok wifi_add\n");
        } else if (!strcmp(parts[1], "del") && n >= 3) {
            if (wifi_cfg_del(parts[2]) != 0) send_line("err wifi_notfound\n");
            else cfg_schedule_save("ok wifi_del\n");
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "set")) {
        // set <cle> <valeur> : speed_min speed_max bat_warn_v bat_crit_v tilt_threshold_g anti_patinage
        if (n < 3) send_line("err bad_args\n");
        else {
            const char *k = parts[1];
            const char *v = parts[2];
            char *e = NULL;
            bool bad = false, unknown = false;
            if (!strcmp(k, "speed_min") || !strcmp(k, "speed_max")) {
                long p = strtol(v, &e, 10);
                if (e == v || *e || p < 1 || p > 100) bad = true;
                else {
                    int32_t mn = !strcmp(k, "speed_min") ? (int32_t)p : cfg.speed_min;
                    int32_t mx = !strcmp(k, "speed_max") ? (int32_t)p : cfg.speed_max;
                    if (mn > mx) bad = true;
                    else if (!strcmp(k, "speed_min")) cfg.speed_min = (int32_t)p;
                    else                               cfg.speed_max = (int32_t)p;
                }
            } else if (!strcmp(k, "bat_warn_v") || !strcmp(k, "bat_crit_v")) {
                float f = strtof(v, &e);
                if (e == v || *e || f < 0.0f || f > 25.0f) bad = true;
                else if (!strcmp(k, "bat_warn_v")) cfg.bat_warn_v = f;
                else                               cfg.bat_crit_v = f;
            } else if (!strcmp(k, "tilt_threshold_g")) {
                float f = strtof(v, &e);
                if (e == v || *e || f < 0.0f || f > 5.0f) bad = true;
                else cfg.tilt_threshold_g = f;
            } else if (!strcmp(k, "anti_patinage")) {
                long p = strtol(v, &e, 10);
                if (e == v || *e || (p != 0 && p != 1)) bad = true;
                else cfg.anti_patinage = (uint8_t)p;
            } else if (!strcmp(k, "powersave")) {
                // q-lowpower : 0=off (CYW43_NONE_PM, defaut), 1=min (AGGRESSIVE_PM), 2=perf (PERFORMANCE_PM)
                // PAS de cyw43_wifi_pm ici (callback lwIP : ioctl SDIO busy-wait interdit) :
                // le mode est applique par power_poll() dans la boucle principale (<= 1 s).
                long p = strtol(v, &e, 10);
                if (e == v || *e || p < 0 || p > 2) bad = true;
                else cfg.powersave = (uint8_t)p;
            } else if (!strcmp(k, "powersave_auto")) {
                // q-lowpower : 0/1, auto = PM perf si batterie + inactif > POWERSAVE_IDLE_S
                long p = strtol(v, &e, 10);
                if (e == v || *e || (p != 0 && p != 1)) bad = true;
                else cfg.powersave_auto = (uint8_t)p;
            } else if (!strcmp(k, "ota_allow_unsigned")) {
                // autorise "flash <len>" (CRC seul) meme si une cle Ed25519 est
                // embarquee (defaut 0 : "flash" -> "err need_sign", "flashs" requis)
                long p = strtol(v, &e, 10);
                if (e == v || *e || (p != 0 && p != 1)) bad = true;
                else cfg.ota_allow_unsigned = (uint8_t)p;
            } else {
                unknown = true;
            }
            if (unknown) send_line("err unknown_key\n");
            else if (bad) send_line("err bad_args\n");
            else {
                char b[64];
                snprintf(b, sizeof b, "ok set %s %s\n", k, v);
                cfg_schedule_save(b);
            }
        }
    } else if (!strcmp(parts[0], "get")) {
        // get [cle] : reponses "cfg <cle> <valeur>" ; sans cle = tout
        char b[96] = {0};
        if (n < 2) {
            snprintf(b, sizeof b, "cfg rover_token %s\n", cfg.rover_token); send_line(b);
            for (int i = 0; i < WIFI_NB_SSID; i++) {
                const char *s = wifi_cfg_ssid(i);
                snprintf(b, sizeof b, "cfg wifi%d %s\n", i, (s && s[0]) ? s : "-");
                send_line(b);
            }
            snprintf(b, sizeof b, "cfg speed_min %ld\n", (long)cfg.speed_min); send_line(b);
            snprintf(b, sizeof b, "cfg speed_max %ld\n", (long)cfg.speed_max); send_line(b);
            snprintf(b, sizeof b, "cfg bat_warn_v %.2f\n", (double)cfg.bat_warn_v); send_line(b);
            snprintf(b, sizeof b, "cfg bat_crit_v %.2f\n", (double)cfg.bat_crit_v); send_line(b);
            snprintf(b, sizeof b, "cfg tilt_threshold_g %.2f\n", (double)cfg.tilt_threshold_g); send_line(b);
            snprintf(b, sizeof b, "cfg anti_patinage %d\n", (int)cfg.anti_patinage); send_line(b);
            snprintf(b, sizeof b, "cfg powersave %d\n", (int)cfg.powersave); send_line(b);
            snprintf(b, sizeof b, "cfg powersave_auto %d\n", (int)cfg.powersave_auto); send_line(b);
            snprintf(b, sizeof b, "cfg ota_allow_unsigned %d\n", (int)cfg.ota_allow_unsigned); send_line(b);
            send_line("ok get\n");
        } else {
            const char *k = parts[1];
            bool known = true, sent = false;
            if (!strcmp(k, "wifi")) {
                for (int i = 0; i < WIFI_NB_SSID; i++) {
                    const char *s = wifi_cfg_ssid(i);
                    snprintf(b, sizeof b, "cfg wifi%d %s\n", i, (s && s[0]) ? s : "-");
                    send_line(b);
                }
                send_line("ok get\n");
                sent = true;
            } else if (!strcmp(k, "rover_token"))
                snprintf(b, sizeof b, "cfg rover_token %s\n", cfg.rover_token);
            else if (!strcmp(k, "speed_min"))
                snprintf(b, sizeof b, "cfg speed_min %ld\n", (long)cfg.speed_min);
            else if (!strcmp(k, "speed_max"))
                snprintf(b, sizeof b, "cfg speed_max %ld\n", (long)cfg.speed_max);
            else if (!strcmp(k, "bat_warn_v"))
                snprintf(b, sizeof b, "cfg bat_warn_v %.2f\n", (double)cfg.bat_warn_v);
            else if (!strcmp(k, "bat_crit_v"))
                snprintf(b, sizeof b, "cfg bat_crit_v %.2f\n", (double)cfg.bat_crit_v);
            else if (!strcmp(k, "tilt_threshold_g"))
                snprintf(b, sizeof b, "cfg tilt_threshold_g %.2f\n", (double)cfg.tilt_threshold_g);
            else if (!strcmp(k, "anti_patinage"))
                snprintf(b, sizeof b, "cfg anti_patinage %d\n", (int)cfg.anti_patinage);
            else if (!strcmp(k, "powersave"))
                snprintf(b, sizeof b, "cfg powersave %d\n", (int)cfg.powersave);
            else if (!strcmp(k, "powersave_auto"))
                snprintf(b, sizeof b, "cfg powersave_auto %d\n", (int)cfg.powersave_auto);
            else if (!strcmp(k, "ota_allow_unsigned"))
                snprintf(b, sizeof b, "cfg ota_allow_unsigned %d\n", (int)cfg.ota_allow_unsigned);
            else if (!strncmp(k, "wifi", 4) && k[4] >= '0' && k[4] < ('0' + WIFI_NB_SSID) && !k[5]) {
                int i = k[4] - '0';
                const char *s = wifi_cfg_ssid(i);
                snprintf(b, sizeof b, "cfg wifi%d %s\n", i, (s && s[0]) ? s : "-");
            } else {
                known = false;
            }
            if (!known) send_line("err unknown_key\n");
            else if (!sent) { send_line(b); send_line("ok get\n"); }
        }
    } else if (!strcmp(parts[0], "conf")) {
        // conf save | conf reset (usine)
        if (n < 2) send_line("err bad_args\n");
        else if (!strcmp(parts[1], "save")) {
            cfg_schedule_save("ok conf_save\n");
        } else if (!strcmp(parts[1], "reset")) {
            cfg_defaults();
            wifi_cfg_defaults();
            cfg_schedule_save("ok conf_reset\n");
            printf("CFG: reset usine (save flash programmee)\n");
        } else {
            send_line("err bad_args\n");
        }
    } else if (!strcmp(parts[0], "powersave")) {
        // q-lowpower : powersave -> "powersave <mode>" (mode courant) ;
        // powersave off|min|perf -> change le mode PM du CYW43 + persiste en flash.
        // OPT-IN : par defaut "off" = CYW43_NONE_PM (freezes CYW43 connus, CALIBRAGE 5c).
        // Le PM est applique par power_poll() dans la boucle principale (pas d'ioctl
        // SDIO dans ce callback lwIP) -> reponse "powersave <mode>" apres le conf save.
        if (n < 2) {
            char b[32];
            snprintf(b, sizeof b, "powersave %s\n", ps_mode_str((int)cfg.powersave));
            send_line(b);
        } else {
            int m;
            if      (!strcmp(parts[1], "off"))  m = PS_OFF;
            else if (!strcmp(parts[1], "min"))  m = PS_MIN;
            else if (!strcmp(parts[1], "perf")) m = PS_PERF;
            else { send_line("err bad_args\n"); return; }
            cfg.powersave = (uint8_t)m;
            char b[32];
            snprintf(b, sizeof b, "powersave %s\n", ps_mode_str(m));
            cfg_schedule_save(b);   // persiste en flash (secteur 0x1F0000), reponse apres save
        }
    } else if (!strcmp(parts[0], "sleep")) {
        // q-lowpower : sleep <s> (1..3600) -> "sleep <s>" puis sleep logiciel BLOQUANT
        // traite dans la boucle principale (power_do_sleep : moteurs stop, core1 parque,
        // PM max, CPU ralenti, watchdog nourri, reveil timer/commande/client/BOOTSEL/VBUS)
        // -> "wake" au reveil. sleep sans argument -> secondes restantes (0 si reveille).
        if (n < 2) {
            char b[32];
            snprintf(b, sizeof b, "sleep %lu\n", (unsigned long)power_sleep_remaining());
            send_line(b);
        } else {
            char *e = NULL;
            long s = strtol(parts[1], &e, 10);
            if (e == parts[1] || *e || s < SLEEP_MIN_S || s > SLEEP_MAX_S) {
                send_line("err bad_args\n");
            } else if (ota_mode || ota_erasing_now() || ota_hash_mode) {
                send_line("err busy_ota\n");
            } else if (req_go || req_turn) {
                send_line("err busy\n");
            } else if (req_sleep_s) {
                send_line("err busy\n");   // un sleep est deja en attente
            } else {
                req_sleep_s = (uint32_t)s;   // execute dans la boucle principale
            }
        }
    } else if (!strcmp(parts[0], "reboot")) {
        send_line("bye\n");
        req_reboot = 1;                   // applique dans la boucle (PAS de poll ici : callback !)
    } else if (!strcmp(parts[0], "bootloader")) {
        send_line("bootloader\n");
        req_reboot = 2;
    } else if (!strcmp(parts[0], "flash") && n >= 2) {
        char *ef = NULL;
        long len = strtol(parts[1], &ef, 10);
        if (ef == parts[1] || *ef) len = -1;
        if (len <= 0 || (uint32_t)len > SLOT_B_MAX) {
            send_line("ko too_big\n");
        } else if (ota_mode || ota_erasing_now() || ota_hash_mode) {
            send_line("err busy_ota\n");   // erase/reception deja en cours
        } else if (ota_sig_enabled() && !cfg.ota_allow_unsigned) {
            // cle Ed25519 embarquee et "flash" non signe non autorise :
            // il faut "flashs <len> <sig_hex>" (verification AVANT toute ecriture flash)
            send_line("err need_sign\n");
        } else {
            // differe dans la boucle principale : le park de core1 busy-wait
            // jusqu'a 200 ms, interdit sans poll dans un callback lwIP
            req_ota_len = len;
        }
    } else if (!strcmp(parts[0], "flashs") && n >= 3) {
        // OTA signÃ©e (q-otasign) : "flashs <len> <sig_hex 128 caracteres>"
        // sig = Ed25519(sk, SHA512(image)) cote PC -> hex 128 car.
        char *ef = NULL;
        long len = strtol(parts[1], &ef, 10);
        if (ef == parts[1] || *ef) len = -1;
        int sigok = (strlen(parts[2]) == 128);
        for (int i = 0; sigok && i < 128; i++) {
            char c = parts[2][i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
                sigok = 0;
        }
        if (len <= 0 || (uint32_t)len > SLOT_B_MAX) {
            send_line("ko too_big\n");
        } else if (!sigok) {
            send_line("err bad_args\n");
        } else if (ota_mode || ota_erasing_now() || ota_hash_mode) {
            send_line("err busy_ota\n");
        } else if (!ota_sig_enabled()) {
            send_line("err no_key\n");   // OTA_ED25519_PUB vide : pas de cle embarquee
        } else {
            // stocke la signature + len, differe dans la boucle principale
            // (pass 1 = hash SHA-512 SEUL, aucune ecriture flash)
            for (int i = 0; i < 64; i++) {
                char c1 = parts[2][2 * i], c2 = parts[2][2 * i + 1];
                int hi = (c1 >= '0' && c1 <= '9') ? c1 - '0' : (c1 | 0x20) - 'a' + 10;
                int lo = (c2 >= '0' && c2 <= '9') ? c2 - '0' : (c2 | 0x20) - 'a' + 10;
                req_ota_sig[i] = (uint8_t)((hi << 4) | lo);
            }
            req_ota_sig_len = len;
        }
    } else {
        send_line("err unknown\n");
    }
}

// Parser commun multi-sources : cur_src dirige send_line() vers la bonne source
// (fifo TCP, notify BLE ou printf USB). "Sticky" : on ne restaure pas l'ancienne
// valeur, comme ca les reponses DIFFEREES de la boucle principale (req_dist,
// req_bias_cal, ota_rx_pump/ota_feed pendant un flash, go/turn...) partent aussi
// vers la source de la derniere commande recue (les commandes sont serialisees
// sur core0).
void cmd_handle_line(char *line, int src) {
    cur_src = src;
    power_touch();   // q-lowpower : toute commande = activite (mode auto retombe au mode cfg)
    handle_line(line);
}

// Wrapper TCP : rate-limit (max RATE_MAX_PER_S commandes/s) puis parser commun.
static void handle_line_tcp(char *line) {
    net_handle_line_remote(line, SRC_TCP);
}

// Execute une ligne de commande comme si elle venait de la source courante
// (rejeu de macro). A appeler UNIQUEMENT depuis la boucle principale.
void net_exec_line(char *line) {
    cmd_handle_line(line, cur_src);
}

// ----------------------------- console locale USB CDC --------------------------
// A appeler a chaque tour de la boucle principale : lit les caracteres stdin
// (USB CDC, non bloquant) et passe chaque ligne '\n' au parser avec SRC_USB
// (pas d'auth, reponses en printf).
void console_usb_poll(void) {
    static char ubuf[256];
    static size_t ulen = 0;
    int c;
    while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (c == '\r') continue;
        if (c == '\n') {
            ubuf[ulen] = 0;
            if (ulen > 0) {
#if LOG_VERBOSE
                printf("USB RX: %s\n", ubuf);
#endif
                cmd_handle_line(ubuf, SRC_USB);
            }
            ulen = 0;
        } else if (c == 127 || c == 8) {          // backspace
            if (ulen > 0) ulen--;
        } else if (ulen < sizeof(ubuf) - 1) {
            ubuf[ulen++] = (char)c;
        } else {
            ulen = 0;   // ligne aberrante -> jette
        }
    }
}

// ----------------------------- BOOTSEL : arret d'urgence ------------------------
// Appui > BOOTSEL_HOLD_MS (2 s) -> moteurs_stop() + LED erreur + printf.
// Tant que le bouton reste maintenu, l'arret est re-affirme (vrai e-stop).
// Logique rover (CALIBRAGE.md 4b) : relache = 0, appuye = 1.
void bootsel_poll(void) {
    static uint32_t press_since = 0;
    static uint32_t last_stop = 0;
    static int estop = 0;
    uint32_t now = time_us_32();
    if (bootsel_button()) {
        if (!press_since) press_since = now;
        if ((int32_t)(now - press_since) >= (int32_t)(BOOTSEL_HOLD_MS * 1000)) {
            if (!estop || (int32_t)(now - last_stop) > 100000) {
                moteurs_stop();
                last_stop = now;
            }
            led_state = LED_ERROR;
            if (!estop) {
                estop = 1;
                printf("BOOTSEL > %d ms -> ARRET D'URGENCE (moteurs_stop, LED_ERROR)\n",
                       BOOTSEL_HOLD_MS);
            }
        }
    } else {
        if (estop) printf("BOOTSEL relache -> fin arret d'urgence\n");
        estop = 0;
        press_since = 0;
        if (led_state == LED_ERROR)
            led_state = cli_pcb ? LED_CLIENT : (wifi_mode_sta ? LED_WIFI_OK : LED_AP);
    }
}

// ----------------------------- callbacks lwIP ---------------------------------
static err_t tcp_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (!p) {   // FIN du client : ne fermer que si c'est le client courant
        if (tpcb == cli_pcb) client_perdu();
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        // pcb residuel (pas le client courant) : aucun etat partage a toucher
        if (tpcb == cli_pcb) client_perdu();
        return ERR_OK;
    }
    if (in_recv) {   // reentrance (poll imbrique) : acquitter et jeter, ne rien traiter
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        return ERR_OK;
    }
    in_recv = 1;
    dernier_rx = time_us_32();
    led_flash_until = time_us_32() + 100000;   // flash court sur chaque paquet recu

    // Erase du slot B en cours (pas encore "ready") : on jette les octets recus
    // (un client qui n'attend pas "ready" ne doit pas desynchroniser l'image OTA)
    if (ota_erasing_now()) {
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- mode binaire OTA ----
    if (ota_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed((const uint8_t *)q->payload, q->len);
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    // ---- pass 1 "flashs" : binaire HACHE seulement (SHA-512), AUCUNE ecriture flash ----
    if (ota_hash_mode) {
        for (struct pbuf *q = p; q; q = q->next)
            ota_feed_hash((const uint8_t *)q->payload, q->len);
        tcp_recved(tpcb, p->tot_len);
        pbuf_free(p);
        in_recv = 0;
        return ERR_OK;
    }

    for (struct pbuf *q = p; q; q = q->next) {
        size_t room = sizeof(rxbuf) - 1 - rxlen;
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
