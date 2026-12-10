// tests/test_ble_frag.c — tests HOST (gcc mingw) de la fragmentation des
// notifications BLE (src/ble_frag.c, la MEME logique que ble_tx_pump sur cible).
//
// Compile/Lance : tests/run_tests.ps1 :
//   gcc -std=gnu11 -DHOST_TEST=1 -DROVER_BLE=1 -I tests/mock -I src
//       tests/test_ble_frag.c src/ble_frag.c -o test_ble_frag
//
// Objet : prouver qu'a MTU 247 un morceau fait au plus 244 octets (et pas 20,
// le defaut historique a MTU 23), qu'a MTU 23 on retombe bien a 20, que la
// borne haute est respectee meme si un central negociait 517, et que la
// concatenation des morceaux redonne EXACTEMENT la ligne d'origine.
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "config.h"
#include "ble_frag.h"

static int fails = 0, checks = 0;
#define CHECK(cond, msg) do {                                              \
        checks++;                                                          \
        if (cond) printf("  OK   %s\n", msg);                              \
        else { printf("  FAIL %s\n", msg); fails++; }                      \
    } while (0)

int main(void) {
    printf("=== test_ble_frag (HOST) ===\n");

    // ------------------------------------------------- [0] bornes de ble_frag_chunk
    printf("[0] taille d'une notification = min(MTU, %d) - 3\n", BLE_ATT_MTU_MAX);
    CHECK(BLE_ATT_MTU_MAX == 247, "MTU cible 247 (config.h BLE_ATT_MTU_MAX)");
    CHECK(BLE_NOTIFY_PAYLOAD_MAX == 244, "payload utile max = 244 octets");
    CHECK(ble_frag_chunk(23) == 20, "MTU 23 (defaut, non negocie) -> 20 o/notification");
    CHECK(ble_frag_chunk(247) == 244, "MTU 247 -> 244 o/notification");
    CHECK(ble_frag_chunk(185) == 182, "MTU 185 -> 182 o/notification");
    CHECK(ble_frag_chunk(517) == 244, "MTU 517 (central BLE 5) -> borne a 244 o");
    CHECK(ble_frag_chunk(1000) == 244, "MTU 1000 -> borne a 244 o");
    CHECK(ble_frag_chunk(3) == 0, "MTU 3 (absurde) -> 0 (rien a envoyer)");
    CHECK(ble_frag_chunk(0) == 0, "MTU 0 -> 0");

    // ------------------------------------------------- [1] ligne longue a MTU 247
    printf("[1] ligne de 600 octets a MTU 247 : 3 notifications de <= 244 o\n");
    static char line600[601];
    for (int i = 0; i < 600; i++) line600[i] = (char)('A' + (i % 26));
    line600[600] = 0;
    CHECK(strlen(line600) == 600, "ligne de 600 octets construite");
    CHECK(ble_frag_count(strlen(line600), 247) == 3, "3 notifications necessaires");

    char rebuilt[601];
    size_t rl = 0;
    size_t mtu = 247, nb = 0, biggest = 0;
    int over = 0;
    ble_frag_t f;
    ble_frag_begin(&f, line600, strlen(line600), mtu);
    const char *p = NULL;
    size_t n = 0;
    while (ble_frag_next(&f, &p, &n)) {
        nb++;
        if (n > biggest) biggest = n;
        if (n > 244) over = 1;
        if (n > mtu - 3) over = 1;
        memcpy(rebuilt + rl, p, n);
        rl += n;
    }
    rebuilt[rl] = 0;
    CHECK(nb == 3, "3 morceaux emis");
    CHECK(biggest == 244, "le plus gros morceau fait exactement 244 o (pas 20)");
    CHECK(!over, "aucun morceau ne depasse 244 o / MTU-3");
    CHECK(rl == 600, "600 octets transmis au total (aucune perte)");
    CHECK(!strcmp(rebuilt, line600), "concatenation identique a la ligne d'origine");

    // ------------------------------------------------- [2] meme ligne a MTU 23
    printf("[2] la meme ligne a MTU 23 (repli) : 30 notifications de 20 o\n");
    CHECK(ble_frag_count(600, 23) == 30, "600 o a MTU 23 -> 30 notifications");
    nb = 0; biggest = 0; rl = 0; over = 0;
    ble_frag_begin(&f, line600, strlen(line600), 23);
    while (ble_frag_next(&f, &p, &n)) {
        nb++;
        if (n > biggest) biggest = n;
        if (n > 20) over = 1;
        memcpy(rebuilt + rl, p, n);
        rl += n;
    }
    rebuilt[rl] = 0;
    CHECK(nb == 30, "30 morceaux emis");
    CHECK(biggest == 20, "chaque morceau fait 20 o (MTU 23)");
    CHECK(!over, "aucun morceau ne depasse 20 o");
    CHECK(!strcmp(rebuilt, line600), "concatenation identique a la ligne d'origine");

    // ------------------------------------------------- [3] lignes courtes (cas reel)
    printf("[3] lignes reelles : une seule notification si <= 244 o\n");
    const char *reels[] = {
        "hello\n",
        "ok auth\n",
        "tl 1123456 12 -3 40 0 1 2 3 4 5 6 4242 -1.0 21\n",
        "status uptime_s=120 wifi=sta ssid=RoverNet ip=100.64.1.2 bat=7.6 temp_c=24.5 tilt=0 lockout=0 ota=none\n"
    };
    for (size_t i = 0; i < sizeof reels / sizeof reels[0]; i++) {
        size_t len = strlen(reels[i]);
        char b[64];
        snprintf(b, sizeof b, "line %zu o -> %zu notification(s) a MTU 247",
                 len, ble_frag_count(len, 247));
        CHECK(ble_frag_count(len, 247) == 1 && len <= 244, b);
    }
    CHECK(ble_frag_count(0, 247) == 0, "ligne vide -> 0 notification");
    CHECK(ble_frag_count(245, 247) == 2, "245 o -> 2 notifications (244 + 1)");

    // ------------------------------------------------- [4] cas limites de l'iterateur
    printf("[4] cas limites (pas de debordement, pas de boucle infinie)\n");
    ble_frag_begin(&f, "", 0, 247);
    CHECK(ble_frag_next(&f, &p, &n) == 0, "chaine vide -> aucune notification");
    ble_frag_begin(&f, "x", 1, 247);
    CHECK(ble_frag_next(&f, &p, &n) == 1 && n == 1, "1 octet -> 1 notification de 1 o");
    CHECK(ble_frag_next(&f, &p, &n) == 0, "puis plus rien (fin)");
    ble_frag_begin(&f, line600, 600, 3);          // MTU inutilisable
    CHECK(ble_frag_next(&f, &p, &n) == 0, "MTU 3 -> aucune notification (echec propre)");
    ble_frag_begin(&f, line600, 600, 247);
    f.off = 600;                                   // repositionnement a la fin
    CHECK(ble_frag_next(&f, &p, &n) == 0, "offset = longueur -> fin");
    ble_frag_begin(NULL, line600, 600, 247);       // robustesse
    CHECK(ble_frag_next(NULL, &p, &n) == 0, "iterateur NULL -> 0 (pas de crash)");

    printf("=== %d/%d verifications OK, %d echec(s) ===\n", checks - fails, checks, fails);
    return fails ? 1 : 0;
}
