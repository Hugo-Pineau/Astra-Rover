// tests/test_motors_deadman.c — tests HOST (gcc mingw) du dead-man et de la rampe
// asymetrique de src/motors.c (fix "stop perdu / mouvement indefini").
//
// Compile/Lance : tests/run_tests.ps1 (gcc mingw) :
//   gcc -DHOST_TEST=1 -DROVER_BLE=0 -DROVER_TLS=0 -I tests/mock -I src
//       tests/mock_stubs.c tests/test_motors_deadman.c src/motors.c
//       -o test_motors_deadman
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "config.h"
#include "motors.h"
#include "cfgstore.h"

extern uint32_t mock_now_us;
extern void mock_time_advance_us(uint32_t us);
extern void mock_time_set_us(uint32_t t);
extern int16_t mock_last_pwm[4];
extern int mock_watchdog_updates;

// hooks host de src/motors.c
extern int host_deadman_us(void);
extern int host_rampe_up(void);
extern int host_rampe_down(void);

static int fails = 0, checks = 0;
#define CHECK(cond, msg) do {                                              \
        checks++;                                                          \
        if (cond) printf("  OK   %s\n", msg);                              \
        else { printf("  FAIL %s\n", msg); fails++; }                      \
    } while (0)

static int cons_nonzero(void) {
    int32_t c[4];
    get_cons(c);
    return c[0] || c[1] || c[2] || c[3];
}

// Rafraichit dernier_move comme le fait net.c sur un "move" accepte.
static void touch_move(void) {
    move_set(20, 0, 0);
    dernier_move = time_us_32();
}

int main(void) {
    printf("=== test_motors_deadman (HOST) ===\n");

    // ------------------------------------------------------- constantes
    printf("[1] constantes de securite\n");
    CHECK(host_deadman_us() == 500000, "DEADMAN_US = 500 ms (avant : 3 s)");
    CHECK(host_deadman_us() < 3000000, "dead-man plus court qu'avant (3 s)");
    int up = host_rampe_up(), down = host_rampe_down();
    printf("       rampe : UP=%d DOWN=%d par tick de 10 ms (ratio %.2f)\n",
           up, down, (double)down / (double)up);
    CHECK(down >= 3 * up && down <= 4 * up, "RAMPE_STEP_DOWN entre 3x et 4x RAMPE_STEP_UP");
    CHECK(3600 / down * 10 <= 100, "deceleration 3600 -> 0 en <= 100 ms (pas de trainee)");
    CHECK(3600 / up * 10 >= 250, "acceleration 0 -> 3600 toujours douce (>= 250 ms)");

    // ------------------------------------------------------- dead-man 500 ms
    printf("[2] dead-man : arret automatique apres 500 ms sans commande\n");
    mock_time_set_us(10000000u);
    cfg.anti_patinage = 0;
    speed_pct = 25;
    touch_move();
    CHECK(cons_nonzero(), "consigne non nulle apres un \"move\"");
    mock_time_advance_us(400000u);            // 400 ms : sous le seuil
    motors_deadman_check();
    CHECK(cons_nonzero(), "a +400 ms : PAS d'arret (le client a encore le droit de vivre)");

    mock_time_advance_us(200000u);            // 600 ms au total
    motors_deadman_check();
    CHECK(!cons_nonzero(), "a +600 ms : STOP automatique (dead-man 500 ms)");
    CHECK(mock_last_pwm[0] == 0 && mock_last_pwm[1] == 0 &&
          mock_last_pwm[2] == 0 && mock_last_pwm[3] == 0, "PWM 0 ecrit sur le bus I2C");

    // ------------------------------------------------------- non-regression client
    printf("[3] non-regression : un client a 25 Hz n'est jamais coupe\n");
    mock_time_set_us(20000000u);
    int stopped = 0;
    for (int i = 0; i < 25; i++) {            // 1 s de maintien a 25 Hz
        touch_move();
        mock_time_advance_us(40000u);
        motors_deadman_check();
        if (!cons_nonzero()) stopped++;
    }
    CHECK(stopped == 0, "25 \"move\" a 25 Hz : 0 arret intempestif");
    CHECK(cons_nonzero(), "le rover roule toujours a la fin du maintien");

    // ------------------------------------------------------- consigne nulle
    printf("[4] dead-man inactif quand la consigne est deja nulle\n");
    moteurs_stop();
    dernier_move = time_us_32();
    mock_time_advance_us(1000000u);           // 1 s sans commande
    int wd = mock_watchdog_updates;
    motors_deadman_check();
    CHECK(!cons_nonzero(), "consigne nulle : pas de faux positif");
    CHECK(mock_watchdog_updates == wd, "aucun effet de bord (pas de moteurs_stop inutile)");

    // ------------------------------------------------------- rampe asymetrique
    printf("[5] rampe asymetrique : DOWN plus rapide que UP\n");
    CHECK(down > up, "deceleration plus rapide que l'acceleration");
    int t_up = (3600 + up - 1) / up, t_dn = (3600 + down - 1) / down;
    printf("       3600 -> 0 en %d ticks (%d ms), 0 -> 3600 en %d ticks (%d ms)\n",
           t_dn, t_dn * 10, t_up, t_up * 10);
    CHECK(t_dn * 10 < 100, "inversion de sens : la chute de consigne prend < 100 ms");

    printf("=== %d/%d verifications OK, %d echec(s) ===\n", checks - fails, checks, fails);
    return fails ? 1 : 0;
}
