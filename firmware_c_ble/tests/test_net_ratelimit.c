// tests/test_net_ratelimit.c — tests HOST (gcc mingw) du rate-limit et de la
// securite "stop" de src/net.c (fix "touches actives / stop perdu").
//
// Compile/Lance : tests/run_tests.ps1 (gcc mingw) :
//   gcc -DHOST_TEST=1 -DROVER_BLE=0 -DROVER_TLS=0 -I tests/mock -I src
//       tests/mock_stubs.c tests/test_net_ratelimit.c src/net.c src/motors.c
//       -o test_net_ratelimit
//
// On appelle net_handle_line_remote() — la VRAIE porte d'entree TCP/TLS/BLE —
// et on observe : les compteurs host de net.c, la consigne moteur reelle
// (set_cons/moteurs_stop de src/motors.c, linke), et la fifo TX.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "config.h"
#include "net.h"
#include "motors.h"
#include "cfgstore.h"

// --- etat simule (defini dans tests/mock_stubs.c) ---
extern uint32_t mock_now_us;
extern void mock_time_advance_us(uint32_t us);
extern int16_t mock_last_pwm[4];

// --- compteurs host de net.c (build -DHOST_TEST) ---
extern long host_rate_rejected;
extern long host_move_accepted;
extern long host_stale_dropped;
extern long host_stop_handled;
extern uint32_t host_stop_epoch(void);
// --- hooks host de net.c (bloc #ifdef HOST_TEST en fin de fichier) ---
extern void host_test_reset_state(void);
extern int  host_test_tx_count(void);
extern const char *host_test_tx_get(int i);
extern void host_test_tx_clear(void);

static int fails = 0, checks = 0;
#define CHECK(cond, msg) do {                                              \
        checks++;                                                          \
        if (cond) printf("  OK   %s\n", msg);                              \
        else { printf("  FAIL %s\n", msg); fails++; }                      \
    } while (0)

// Envoie une ligne comme le ferait le client TCP (porte d'entree rate-limit).
static void send_tcp(const char *line) {
    static char buf[256];
    snprintf(buf, sizeof buf, "%s", line);
    net_handle_line_remote(buf, SRC_TCP);
}

// Derniere ligne de la fifo TX (NULL si vide).
static const char *last_tx(void) {
    int n = host_test_tx_count();
    return n > 0 ? host_test_tx_get(n - 1) : NULL;
}

// Nombre de lignes de la fifo TX qui valent exactement s.
static int count_tx(const char *s) {
    int n = host_test_tx_count(), c = 0;
    for (int i = 0; i < n; i++) if (!strcmp(host_test_tx_get(i), s)) c++;
    return c;
}

// Client qui se connecte : fenetre de rate-limit videe (2 s sans commande),
// puis "auth <token>" comme le vrai client. 1 = connecte.
static int login(void) {
    mock_time_advance_us(2000000u);        // > 1 s : fenetre glissante vide
    host_test_reset_state();
    strcpy(cfg.rover_token, ROVER_TOKEN);
    cfg.speed_min = 1;
    cfg.speed_max = 100;
    send_tcp("auth " ROVER_TOKEN);
    int ok = (last_tx() && !strcmp(last_tx(), "ok auth\n"));
    host_test_tx_clear();
    return ok;
}

int main(void) {
    printf("=== test_net_ratelimit (HOST) ===\n");

    // ---------------------------------------------------------------- preamble
    printf("[0] preambule : auth + valeurs par defaut\n");
    mock_time_advance_us(0);
    CHECK(login(), "auth acceptee -> \"ok auth\"");
    CHECK(RATE_MAX_PER_S == 40, "RATE_MAX_PER_S = 40 (client web a 25 cmd/s)");

    // ------------------------------------------- [1] stop jamais rate-limite
    printf("[1] stop JAMAIS rate-limite (rafale de move qui sature la fenetre)\n");
    CHECK(login(), "re-auth apres vidage de la fenetre");
    host_rate_rejected = 0;
    int sent = 0;
    // 60 "move" colles (bien plus que RATE_MAX_PER_S) : la fenetre sature.
    while (host_rate_rejected == 0 && sent < 200) { send_tcp("move 10 0 0"); sent++; }
    CHECK(host_rate_rejected > 0, "la rafale de \"move\" finit par etre rate-limitee (gate actif)");
    printf("       (%d move envoyes, %ld refuses)\n", sent, host_rate_rejected);

    long rejected_before = host_rate_rejected;
    long stops_before = host_stop_handled;
    int32_t c[4];
    move_set(40, 0, 0);                        // rover en mouvement
    get_cons(c);
    CHECK(c[0] != 0 || c[1] != 0 || c[2] != 0 || c[3] != 0, "consigne non nulle avant le stop");

    host_test_tx_clear();
    send_tcp("stop");                          // pendant que la fenetre est saturee
    CHECK(host_stop_handled == stops_before + 1, "le \"stop\" est EXECUTE malgre la fenetre saturee");
    CHECK(host_rate_rejected == rejected_before, "aucun \"err rate\" pour le \"stop\"");
    CHECK(last_tx() && !strcmp(last_tx(), "ok stop\n"), "reponse \"ok stop\" (ACK)");
    get_cons(c);
    CHECK(c[0] == 0 && c[1] == 0 && c[2] == 0 && c[3] == 0, "consigne remise a 0 par le stop");
    CHECK(mock_last_pwm[0] == 0 && mock_last_pwm[1] == 0 &&
          mock_last_pwm[2] == 0 && mock_last_pwm[3] == 0, "PWM 0 ecrit sur le bus I2C");
    CHECK(host_stop_epoch() == mock_now_us, "stop_epoch memorise (anti-rafale arme)");

    // stop sous toutes ses formes : jamais refuse
    host_test_tx_clear();
    send_tcp("   stop");                       // espaces de tete
    CHECK(host_stop_handled == stops_before + 2, "\"   stop\" (espaces) execute");
    send_tcp("stop\t");                        // tabulation de queue
    CHECK(host_stop_handled == stops_before + 3, "\"stop\\t\" (tabulation) execute");
    CHECK(host_rate_rejected == rejected_before, "toujours aucun \"err rate\" sur un stop");
    // un verbe VOISIN n'est PAS exempte : la fenetre reste saturee pour lui
    send_tcp("stops");
    CHECK(host_rate_rejected == rejected_before + 1, "\"stops\" (verbe inconnu) reste rate-limite");

    // ------------------------------------------- [2] 25 cmd/s tous acceptes
    printf("[2] client web en maintien : 25 \"move\"/s -> tous acceptes\n");
    CHECK(login(), "re-auth (fenetre videe)");
    host_rate_rejected = 0;
    host_move_accepted = 0;
    host_stale_dropped = 0;
    for (int i = 0; i < 25; i++) {
        send_tcp("move 10 0 0");
        mock_time_advance_us(40000u);          // 40 ms = 25 Hz
    }
    CHECK(host_move_accepted == 25, "25 \"move\" a 25 Hz : 25 acceptes");
    CHECK(host_rate_rejected == 0, "25 \"move\" a 25 Hz : 0 \"err rate\"");
    CHECK(host_stale_dropped == 0, "aucun move ignore (pas de stop avant)");
    CHECK(count_tx("ok move\n") >= 1, "ACK \"ok move\" emis");

    // rafale NON humaine : la protection reste en place
    CHECK(login(), "re-auth");
    host_rate_rejected = 0;
    for (int i = 0; i < 2 * RATE_MAX_PER_S; i++) send_tcp("move 10 0 0");
    CHECK(host_rate_rejected > 0, "rafale de 80 move en 0 ms : rate-limitee (protection conservee)");

    // ------------------------------------------- [3] anti-rafale post-stop
    printf("[3] \"move\" dans les 150 ms apres un stop = ignore (stale reseau)\n");
    CHECK(login(), "re-auth");
    host_move_accepted = 0;
    host_stale_dropped = 0;
    host_stop_handled = 0;
    send_tcp("stop");                          // stop a t0
    CHECK(host_stop_handled == 1, "stop execute");

    send_tcp("move 60 0 0");                   // t0+0 ms : stale
    CHECK(host_stale_dropped == 1 && host_move_accepted == 0, "move a t0+0 ms : ignore");
    int32_t c2[4];
    get_cons(c2);
    CHECK(c2[0] == 0 && c2[1] == 0 && c2[2] == 0 && c2[3] == 0, "consigne toujours 0 (rover ne repart pas)");

    mock_time_advance_us(100000u);             // t0+100 ms
    send_tcp("move 60 0 0");
    CHECK(host_stale_dropped == 2 && host_move_accepted == 0, "move a t0+100 ms : ignore");

    mock_time_advance_us(60000u);             // t0+160 ms > 150 ms
    send_tcp("move 60 0 0");
    CHECK(host_move_accepted == 1, "move a t0+160 ms : accepte (le maintien reel repart)");
    get_cons(c2);
    CHECK(c2[0] != 0, "consigne re-appliquee apres la garde");

    // un "stop" ne doit pas non plus effacer la consigne d'un move ulterieur
    CHECK(host_stop_epoch() != 0, "stop_epoch non nul");

    // le rejeu de macro n'est PAS filtre (stop+move rapproches enregistres)
    host_stale_dropped = 0;
    host_move_accepted = 0;
    send_tcp("stop");                          // re-arme la garde (t < 150 ms)
    mock_time_advance_us(1000u);
    char mac[] = "move 30 0 0";
    net_exec_line(mac);                        // rejeu interne (macro)
    CHECK(host_move_accepted == 1 && host_stale_dropped == 0,
          "rejeu de macro (net_exec_line) non filtre par l'anti-rafale");

    // ------------------------------------------- resume
    printf("=== %d/%d verifications OK, %d echec(s) ===\n", checks - fails, checks, fails);
    return fails ? 1 : 0;
}
