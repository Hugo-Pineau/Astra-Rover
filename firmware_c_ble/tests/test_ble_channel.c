// tests/test_ble_channel.c — tests HOST (gcc mingw) du canal BLE de la variante
// firmware_c_ble : rate-limit identique a TCP, telemetrie 10 Hz sur BLE (20 Hz
// conserve sur TCP), auth toujours obligatoire, OTA refusee par BLE.
//
// Compile/Lance : tests/run_tests.ps1 :
//   gcc -std=gnu11 -DHOST_TEST=1 -DROVER_BLE=1 -DROVER_TLS=0 -I tests/mock -I src
//       tests/mock_stubs.c tests/test_ble_channel.c src/net.c src/motors.c
//       -o test_ble_channel
//
// On appelle net_handle_line_remote() — la VRAIE porte d'entree TCP/TLS/BLE — et
// net_tl_tick() — la VRAIE passe de telemetrie de la boucle principale. Le central
// BLE et la characteristic TX sont simules par tests/mock_stubs.c (mock_ble_*).
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "config.h"
#include "net.h"
#include "motors.h"
#include "cfgstore.h"
#include "ble.h"

// --- etat simule (defini dans tests/mock_stubs.c) ---
extern uint32_t mock_now_us;
extern void mock_time_advance_us(uint32_t us);

// --- compteurs host de net.c (build -DHOST_TEST) ---
extern long host_rate_rejected;
extern long host_move_accepted;
extern long host_stop_handled;
extern long host_tl_tcp_sent;
extern long host_tl_ble_sent;
extern long host_tl_ble_skipped;
extern void host_test_reset_state(void);
extern int host_test_tx_count(void);
extern const char *host_test_tx_get(int i);
extern void host_test_tx_clear(void);
extern void host_test_tl_reset(void);
extern uint32_t host_test_tl_ble_period(void);

// --- central BLE simule (tests/mock_stubs.c, -DROVER_BLE=1) ---
extern void mock_ble_set_connected(int on);
extern int mock_ble_tx_count(void);
extern const char *mock_ble_tx_get(int i);
extern void mock_ble_tx_clear(void);

static int fails = 0, checks = 0;
#define CHECK(cond, msg) do {                                              \
        checks++;                                                          \
        if (cond) printf("  OK   %s\n", msg);                              \
        else { printf("  FAIL %s\n", msg); fails++; }                      \
    } while (0)

// Envoie une ligne comme le ferait le central BLE (characteristic RX NUS).
static void send_ble(const char *line) {
    static char buf[256];
    snprintf(buf, sizeof buf, "%s", line);
    net_handle_line_remote(buf, SRC_BLE);
}

// Envoie une ligne comme le ferait le client TCP (meme porte, source TCP).
static void send_tcp(const char *line) {
    static char buf[256];
    snprintf(buf, sizeof buf, "%s", line);
    net_handle_line_remote(buf, SRC_TCP);
}

static const char *last_ble(void) {
    int n = mock_ble_tx_count();
    return n > 0 ? mock_ble_tx_get(n - 1) : NULL;
}

static int is_last_ble(const char *s) {
    const char *l = last_ble();
    return l && !strcmp(l, s);
}

// Nombre de lignes BLE qui commencent par pfx (les "tl ", les "err rate"...).
static int count_ble_prefix(const char *pfx) {
    int n = mock_ble_tx_count(), c = 0;
    size_t l = strlen(pfx);
    for (int i = 0; i < n; i++) {
        const char *s = mock_ble_tx_get(i);
        if (s && !strncmp(s, pfx, l)) c++;
    }
    return c;
}

// Connexion BLE "propre" : fenetre de rate-limit videe (2 s), auth BLE refaite
// comme le fait ble.c a la connexion (net_ble_reset), compteurs host remis a 0.
// Retourne 1 si le firmware a repondu "ok auth".
static int login_ble(void) {
    mock_time_advance_us(2000000u);        // > 1 s : fenetre glissante vide
    net_ble_reset();                       // auth=0, req_drop=0, ring BLE vide
    host_test_reset_state();
    mock_ble_tx_clear();
    strcpy(cfg.rover_token, ROVER_TOKEN);
    cfg.speed_min = 1;
    cfg.speed_max = 100;
    mock_ble_set_connected(1);
    send_ble("auth " ROVER_TOKEN);
    return is_last_ble("ok auth\n");
}

// n passes de la boucle de telemetrie a 20 Hz (50 ms de temps simule chacune).
static void run_tl_ticks(int n) {
    for (int i = 0; i < n; i++) {
        mock_time_advance_us(TL_PERIOD_US);
        net_tl_tick();
    }
}

// Derniere ligne poussee dans la fifo TCP.
static const char *last_tcp(void) {
    int n = host_test_tx_count();
    return n > 0 ? host_test_tx_get(n - 1) : NULL;
}

int main(void) {
    printf("=== test_ble_channel (HOST, ROVER_BLE=1) ===\n");

    // ---------------------------------------------------------------- preamble
    printf("[0] preambule : reglages BLE de la variante\n");
    CHECK(RATE_MAX_PER_S == 40, "RATE_MAX_PER_S = 40 (identique TCP/TLS/BLE)");
    CHECK(BLE_ATT_MTU_MAX == 247, "MTU ATT cible 247 (244 o utiles/notification)");
    CHECK(TL_PERIOD_US == 50000u, "telemetrie TCP/TLS/HTTP = 20 Hz (50 ms)");
    CHECK(TL_PERIOD_BLE_US == 100000u, "telemetrie BLE = 10 Hz (100 ms)");
    CHECK(host_test_tl_ble_period() == 100000u, "cadence BLE active = 100 ms au boot");

    // ------------------------------------------------ [1] auth obligatoire (BLE)
    printf("[1] auth BLE toujours obligatoire\n");
    mock_ble_set_connected(1);
    net_ble_reset();
    host_test_reset_state();
    mock_ble_tx_clear();
    send_ble("ping");
    CHECK(is_last_ble("err auth\n"),
          "commande sans auth -> \"err auth\" (canal sniffable a proximite)");
    CHECK(net_ble_consume_drop() == 1, "deconnexion BLE demandee apres l'echec d'auth");

    CHECK(login_ble(), "auth BLE acceptee (\"ok auth\")");

    // ------------------------------------- [2] rate-limit BLE (porte commune)
    printf("[2] rate-limit BLE : meme porte que TCP, %d cmd/s\n", RATE_MAX_PER_S);
    host_rate_rejected = 0;
    host_move_accepted = 0;
    int sent = 0;
    while (host_rate_rejected == 0 && sent < 200) { send_ble("move 10 0 0"); sent++; }
    CHECK(host_rate_rejected > 0, "rafale de move en BLE -> \"err rate\" (gate ACTIF sur BLE)");
    {
        char m[96];
        snprintf(m, sizeof m, "seuil atteint apres %d move (RATE_MAX_PER_S = %d, auth incluse)",
                 sent, RATE_MAX_PER_S);
        CHECK(sent >= RATE_MAX_PER_S, m);
    }
    CHECK(count_ble_prefix("err rate") > 0, "les \"err rate\" partent en notify BLE");
    printf("       (%d move envoyes en BLE, %ld refuses)\n", sent, host_rate_rejected);

    long rej = host_rate_rejected, stops = host_stop_handled;
    move_set(40, 0, 0);
    mock_ble_tx_clear();
    send_ble("stop");
    CHECK(host_stop_handled == stops + 1, "\"stop\" EXECUTE malgre la fenetre saturee");
    CHECK(host_rate_rejected == rej, "aucun \"err rate\" pour le \"stop\"");
    CHECK(is_last_ble("ok stop\n"), "reponse \"ok stop\" en notify BLE");

    // ring BLE sature -> le ring TCP (separe) reste vierge
    mock_time_advance_us(200000u);          // > STOP_MOVE_GUARD_US (150 ms)
    host_move_accepted = 0;
    host_test_tx_clear();
    send_tcp("auth " ROVER_TOKEN);
    send_tcp("move 10 0 0");
    CHECK(host_move_accepted == 1, "ring BLE sature : le TCP garde son propre ring");

    // ------------------------- [3] telemetrie : 20 Hz TCP / 10 Hz BLE
    printf("[3] telemetrie : 20 Hz en interne, 10 Hz sur BLE\n");
    CHECK(login_ble(), "re-login BLE (fenetre et compteurs remis a zero)");
    send_ble("telemetry 1");
    CHECK(is_last_ble("telemetry on\n"), "telemetry on (BLE)");
    host_test_tl_reset();
    mock_ble_tx_clear();
    run_tl_ticks(20);                       // 20 x 50 ms = 1 s de temps simule
    CHECK(host_tl_tcp_sent == 20, "generateur : 20 \"tl\"/s (20 Hz conserve)");
    CHECK(host_tl_ble_sent == 10, "BLE : 10 \"tl\"/s (10 Hz, sous-echantillonnage)");
    CHECK(count_ble_prefix("tl ") == 10, "10 lignes \"tl\" recues en notify BLE");
    CHECK(host_tl_ble_sent + host_tl_ble_skipped == 20,
          "chaque passe est soit envoyee, soit sautee (aucun doublon)");

    // une tl reelle tient dans UNE notification de 244 o (MTU 247)
    const char *tl = NULL;
    for (int i = 0; i < mock_ble_tx_count(); i++) {
        const char *s = mock_ble_tx_get(i);
        if (s && !strncmp(s, "tl ", 3)) { tl = s; break; }
    }
    CHECK(tl != NULL && strlen(tl) <= BLE_ATT_MTU_MAX - 3,
          "une ligne \"tl\" tient dans une notification de 244 o (MTU 247)");
    if (tl) printf("       (%u octets : %s)", (unsigned)strlen(tl), tl);

    // ------------------------- [4] commande "tlble" (cadence a chaud)
    printf("[4] commande tlble : cadence BLE reglable, TCP inchange\n");
    mock_ble_tx_clear();
    send_ble("tlble 5");
    CHECK(is_last_ble("tlble 5\n"), "\"tlble 5\" -> \"tlble 5\"");
    CHECK(host_test_tl_ble_period() == 200000u, "periode BLE = 200 ms (5 Hz)");
    host_test_tl_reset();
    mock_ble_tx_clear();
    run_tl_ticks(20);                       // 1 s
    {
        char m[96];
        snprintf(m, sizeof m, "tlble 5 -> %ld \"tl\"/s en BLE (attendu 5)", host_tl_ble_sent);
        CHECK(host_tl_ble_sent == 5, m);
    }
    CHECK(host_tl_tcp_sent == 20, "TCP toujours 20 \"tl\"/s (tlble ne le touche pas)");

    host_test_tl_reset();
    mock_ble_tx_clear();
    send_ble("tlble 20");
    run_tl_ticks(20);
    CHECK(host_tl_ble_sent == 20, "tlble 20 -> 20 \"tl\"/s en BLE (retour plein debit)");

    mock_ble_tx_clear();
    send_ble("tlble 0");
    CHECK(is_last_ble("err bad_args\n"), "\"tlble 0\" refuse (plage 1..20 Hz)");
    mock_ble_tx_clear();
    send_ble("tlble 21");
    CHECK(is_last_ble("err bad_args\n"), "\"tlble 21\" refuse (plage 1..20 Hz)");

    // ------------------------- [5] OTA refusee par BLE
    printf("[5] OTA refusee par BLE (le binaire passe par TCP/TLS)\n");
    CHECK(login_ble(), "re-login BLE");
    mock_ble_tx_clear();
    send_ble("flash 1000");
    CHECK(is_last_ble("err no_ota_bt\n"), "\"flash\" par BLE -> \"err no_ota_bt\"");

    char sig[129], flashs[160];
    memset(sig, '0', sizeof sig - 1);
    sig[sizeof sig - 1] = 0;
    snprintf(flashs, sizeof flashs, "flashs 1000 %s", sig);
    mock_ble_tx_clear();
    send_ble(flashs);
    CHECK(is_last_ble("err no_ota_bt\n"), "\"flashs\" par BLE -> \"err no_ota_bt\"");

    // le meme verbe n'est PAS refuse par le garde-fou BLE quand il vient du TCP
    host_test_tx_clear();
    send_tcp("auth " ROVER_TOKEN);
    host_test_tx_clear();
    send_tcp("flash 1000");
    {
        const char *r = last_tcp();
        CHECK(r == NULL || strcmp(r, "err no_ota_bt\n"),
              "le meme \"flash\" en TCP n'est pas concerne par le garde-fou BLE");
        printf("       (reponse TCP : %s)\n",
               r ? r : "(aucune - \"flash\" accepte et differe dans la boucle)\n");
    }

    printf("=== %d/%d verifications OK, %d echec(s) ===\n", checks - fails, checks, fails);
    return fails ? 1 : 0;
}
