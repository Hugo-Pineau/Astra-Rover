// motors.c — driver Yahboom 4CH + boucle core1 100 Hz (variante BLE-native).
//
// Sécurités (héritées de firmware_c_ble, prouvées sur le rover réel) :
//  - clamp [-3600..3600] par canal, rampe asymétrique (montée lente ~0,3 s,
//    descente 3,5x plus rapide : pas de traînée au stop) ;
//  - dead-man 500 ms : un client muet (lien BLE mort au milieu d'un "move")
//    ne laisse pas le rover rouler à l'aveugle ;
//  - core1 détecte un core0 figé (heartbeat stale > 1 s) -> moteurs à 0 ;
//  - core1 ne nourrit le watchdog QUE si core0 est vivant (< 6 s) : un gel de
//    core0 (comme les wd=1 diagnostiqués) provoque un reset au lieu de rouler.
#include "config.h"
#include "motors.h"
#include "odo.h"                 // odo_update(), appele dans la boucle core1
#include "pico/multicore.h"
#include "pico/mutex.h"
#include "pico/time.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"

#include <stdint.h>
#include <stdio.h>

#define I2C_MOT     i2c0
#define PIN_SDA_MOT 4
#define PIN_SCL_MOT 5

#define RAMPE_STEP_UP    120     // par tick 10 ms : 3600 en ~0,3 s
#define RAMPE_STEP_DOWN 420     // 3,5x : arrêt net
#define DEADMAN_US      500000u

static mutex_t mx_i2c0;

volatile int      speed_pct = MOT_SPEED_DEF;
volatile uint32_t dernier_move = 0;
volatile uint32_t core0_heartbeat = 0;
volatile uint32_t core1_loops = 0;
static volatile float bat_cache = -1.0f;   // batterie 1 Hz (core1), lue par 'tl' (core0)

// consigne 4 canaux, seqlock (core0 écrit, core1 lit à 100 Hz)
static volatile int32_t  cons[4] = {0, 0, 0, 0};
static volatile uint32_t cons_seq = 0;

void set_cons(int32_t c0, int32_t c1, int32_t c2, int32_t c3) {
    cons_seq++;
    __compiler_memory_barrier();
    cons[0] = c0; cons[1] = c1; cons[2] = c2; cons[3] = c3;
    __compiler_memory_barrier();
    cons_seq++;
}

void get_cons(int32_t c[4]) {
    for (int k = 0; k < 1000; k++) {
        uint32_t s1 = cons_seq;
        __compiler_memory_barrier();
        c[0] = cons[0]; c[1] = cons[1]; c[2] = cons[2]; c[3] = cons[3];
        __compiler_memory_barrier();
        uint32_t s2 = cons_seq;
        if (s1 == s2 && !(s1 & 1)) return;
    }
}

void motors_hw_init(void) {
    mutex_init(&mx_i2c0);
    i2c_init(I2C_MOT, 100000);
    gpio_set_function(PIN_SDA_MOT, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL_MOT, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA_MOT);
    gpio_pull_up(PIN_SCL_MOT);
    bat_cache = lire_batterie_v();   // 1re mesure immediate pour le cache 'tl'
}

int moteurs_write(const int16_t m[4]) {
    uint8_t t[9];
    t[0] = REG_PWM;
    for (int i = 0; i < 4; i++) {
        int v = m[i];
        if (v > MOT_MAX) v = MOT_MAX;
        if (v < -MOT_MAX) v = -MOT_MAX;
        uint16_t u = (uint16_t)(int16_t)v;
        t[1 + 2*i] = (u >> 8) & 0xFF;
        t[2 + 2*i] = u & 0xFF;
    }
    mutex_enter_blocking(&mx_i2c0);
    int r = i2c_write_timeout_us(I2C_MOT, ADR_MOT, t, 9, false, 20000);
    if (r < 0) r = i2c_write_timeout_us(I2C_MOT, ADR_MOT, t, 9, false, 20000);
    mutex_exit(&mx_i2c0);
    return r < 0 ? -1 : 0;
}

static volatile bool stop_now = false;

void moteurs_stop(void) {
    set_cons(0, 0, 0, 0);
    stop_now = true;
    moteurs_write((const int16_t[]){0, 0, 0, 0});
}

// move mécanum (pattern Yahboom, inversion vy constatée sur le rover réel)
void move_set(int vx, int vy, int w) {
    if (vx > 100) vx = 100; if (vx < -100) vx = -100;
    if (vy > 100) vy = 100; if (vy < -100) vy = -100;
    if (w > 100) w = 100;   if (w < -100) w = -100;
    vy = -vy;
    int sp = speed_pct; if (sp < 0) sp = 0; if (sp > 100) sp = 100;
    int32_t s = 36 * sp / 100;
    if (sp > 0 && s == 0) s = 1;
    int32_t c[4] = {(-vx - vy - w) * s, (-vx + vy - w) * s,
                    (-vx + vy + w) * s, (-vx - vy + w) * s};
    int32_t m = 0;
    for (int i = 0; i < 4; i++) { int32_t a = c[i] < 0 ? -c[i] : c[i]; if (a > m) m = a; }
    if (m > MOT_MAX) for (int i = 0; i < 4; i++) c[i] = (int32_t)((int64_t)c[i] * MOT_MAX / m);
    set_cons(c[0], c[1], c[2], c[3]);
}

float lire_batterie_v(void) {
    uint8_t b[2] = {0, 0};
    mutex_enter_blocking(&mx_i2c0);
    int r1 = i2c_write_timeout_us(I2C_MOT, ADR_MOT, (const uint8_t[]){REG_BAT}, 1, true, 5000);
    int r2 = r1 >= 0 ? i2c_read_timeout_us(I2C_MOT, ADR_MOT, b, 2, false, 8000) : -1;
    mutex_exit(&mx_i2c0);
    if (r2 < 0) return -1.0f;
    return ((b[0] << 8) | b[1]) / 10.0f;   // doc Yahboom : /10 = volts
}

// Lecture registre quelconque sur I2C0 (encodeurs odo 0x20+i, sonde) ; -1 si bus KO.
// Meme mutex que les ecritures moteurs : core0 et core1 peuvent appeler sans
// collision de bus (temps d'attente borne par les timeouts I2C).
int motors_i2c_read(uint8_t adr, uint8_t reg, uint8_t *b, int len) {
    mutex_enter_blocking(&mx_i2c0);
    int r = i2c_write_timeout_us(I2C_MOT, adr, &reg, 1, true, 5000);
    if (r >= 0) r = i2c_read_timeout_us(I2C_MOT, adr, b, len, false, 8000);
    mutex_exit(&mx_i2c0);
    return r < 0 ? -1 : 0;
}

// Batterie mise a jour par core1 a 1 Hz : la telemetrie 'tl' de core0 lit ce
// cache au lieu de faire un I2C bloquant dans la boucle principale.
float lire_batterie_cachee_v(void) { return bat_cache; }

// Boucle core1 100 Hz : rampe + I2C + sécurité heartbeat core0 + watchdog,
// + odometrie encodeurs (ODO_PERIODE_MS) + batterie (1 Hz, cache pour 'tl').
void core1_moteurs(void) {
    int32_t cur[4] = {0, 0, 0, 0};
    while (true) {
        core1_loops++;
        if (stop_now) { stop_now = false; for (int i = 0; i < 4; i++) cur[i] = 0; }
        // core0 figé -> moteurs à 0 (et plus de nourissage watchdog -> reset)
        {
            static uint32_t dernier_hb = 0, hb_maj = 0;
            uint32_t hb = core0_heartbeat;
            if (hb != dernier_hb) { dernier_hb = hb; hb_maj = time_us_32(); }
            if ((int32_t)(time_us_32() - hb_maj) < 1000000) {
                watchdog_update();
            } else {
                for (int i = 0; i < 4; i++) cur[i] = 0;
            }
        }
        int32_t c[4];
        get_cons(c);
        for (int i = 0; i < 4; i++) {
            int32_t t = c[i];
            if (cur[i] < t) { cur[i] += RAMPE_STEP_UP;   if (cur[i] > t) cur[i] = t; }
            else if (cur[i] > t) { cur[i] -= RAMPE_STEP_DOWN; if (cur[i] < t) cur[i] = t; }
        }
        moteurs_write((const int16_t[]){(int16_t)cur[0], (int16_t)cur[1],
                                        (int16_t)cur[2], (int16_t)cur[3]});
        {   // odometrie encodeurs : dans core1, le core qui tient l'I2C en
            // permanence -> core0 ne bloque jamais sur une lecture encodeur.
            static uint32_t last_odo = 0;
            uint32_t now = time_us_32();
            if ((int32_t)(now - last_odo) >= (int32_t)(ODO_PERIODE_MS * 1000u)) {
                last_odo = now;
                odo_update();
            }
        }
        {   // batterie 1 Hz dans core1 : alimente le cache lu par 'tl' (core0)
            static uint32_t last_bat = 0;
            uint32_t now = time_us_32();
            if ((int32_t)(now - last_bat) >= 1000000) {
                last_bat = now;
                bat_cache = lire_batterie_v();
            }
        }
        sleep_us(10000);   // 100 Hz
    }
}

// Dead-man : > 500 ms sans ordre de mouvement -> stop (appelé boucle core0).
void motors_deadman_check(void) {
    int32_t c[4];
    get_cons(c);
    if (c[0] || c[1] || c[2] || c[3]) {
        if ((int32_t)(time_us_32() - dernier_move) > (int32_t)DEADMAN_US) {
            moteurs_stop();
            dernier_move = time_us_32();
            printf("Dead man switch -> STOP\n");
        }
    }
}
