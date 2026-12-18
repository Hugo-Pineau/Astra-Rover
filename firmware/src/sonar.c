// sonar.c — capteur ultrason SRF05 (GP16 TRIG / GP17 ECHO) + servo SG90 (GP22, PWM 50 Hz).
// Mêmes broches et mêmes échelles que firmware_c (config.h), sans lwIP ni cyw43_arch_poll.
#include "config.h"
#include "sonar.h"
#include "ble_link.h"
#include "motors.h"

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/watchdog.h"

#include <stdio.h>

// ----------------------------- servo SG90 (GP22) ------------------------------
void servo_angle(float a) {
    if (a < 0) a = 0; if (a > 180) a = 180;
    // wrap=20000, clkdiv=125 -> 1 tick = 1 us, periode 20 ms.
    // SG90 : impulsion 500 us (0 deg) .. 2500 us (180 deg) -> niveau en ticks = us.
    uint16_t niveau = (uint16_t)(500.0f + (a / 180.0f) * 2000.0f);
    pwm_set_gpio_level(PIN_SERVO, niveau);
}

// ----------------------------- ultrason SRF05 ---------------------------------
// Mesure busy-wait bornee (~40 ms max) : acceptable dans la boucle principale core0
// (watchdog 8 s, core1 moteurs independant). PAS appelable depuis un handler btstack.
float lire_distance_cm(void) {
    gpio_put(PIN_TRIG, 0);
    sleep_us(2);
    gpio_put(PIN_TRIG, 1);
    sleep_us(10);
    gpio_put(PIN_TRIG, 0);
    uint32_t t0 = time_us_32();
    while (gpio_get(PIN_ECHO) == 0) {
        watchdog_update();
        if ((int32_t)(time_us_32() - t0) > 20000) return -1.0f;   // timeout -> None
    }
    uint32_t debut = time_us_32();
    while (gpio_get(PIN_ECHO) == 1) {
        watchdog_update();
        if ((int32_t)(time_us_32() - debut) > 20000) return -1.0f;
    }
    return (float)(time_us_32() - debut) * 0.0343f / 2.0f;
}

// ----------------------------- init -------------------------------------------
void sonar_hw_init(void) {
    gpio_init(PIN_TRIG); gpio_set_dir(PIN_TRIG, GPIO_OUT); gpio_put(PIN_TRIG, 0);
    gpio_init(PIN_ECHO); gpio_set_dir(PIN_ECHO, GPIO_IN); gpio_pull_down(PIN_ECHO);

    gpio_set_function(PIN_SERVO, GPIO_FUNC_PWM);
    uint sl = pwm_gpio_to_slice_num(PIN_SERVO);
    pwm_set_clkdiv(sl, 125.0f);            // 125 MHz / 125 = 1 MHz -> 20000 ticks = 20 ms
    pwm_set_wrap(sl, 20000);
    pwm_set_enabled(sl, true);
    servo_angle(90);
}

// ----------------------------- scan (servo + ultrason) -------------------------
static int scan_on = 0, scan_oneshot = 0, scan_angle = 0, scan_dir = 1;
static uint32_t scan_dernier = 0;

void scan_start_oneshot(void) {
    scan_on = 1; scan_oneshot = 1; scan_angle = 0; scan_dir = 1; scan_dernier = 0;
    ble_send_line("scan_begin\n");
}

void scan_stop_all(void) {
    scan_on = 0; scan_oneshot = 0;
    servo_angle(90);
    ble_send_line("scan_end\n");
}

// Un pas toutes les 150 ms, non bloquant entre deux pas (la boucle principale reste
// réactive aux commandes BLE). Chaque pas : servo, ~70 ms de pose, mesure, "pt ...".
void scan_step(void) {
    if (!scan_on) return;
    uint32_t now = time_us_32();
    if ((int32_t)(now - scan_dernier) < 150000) return;
    scan_dernier = now;
    servo_angle((float)scan_angle);
    sleep_ms(70);                          // le SG90 met ~60 ms pour 10 deg
    float d = lire_distance_cm();
    char line[64];
    if (d < 0) snprintf(line, sizeof line, "pt %d None\n", scan_angle);
    else       snprintf(line, sizeof line, "pt %d %ld\n", scan_angle, (long)(d + 0.5f));
    ble_send_line(line);
    scan_angle += 10 * scan_dir;
    if (scan_angle >= 180 || scan_angle <= 0) {
        ble_send_line("scan_end\n");
        if (scan_oneshot) { scan_on = 0; scan_oneshot = 0; servo_angle(90); }
        else scan_dir = -scan_dir;         // continu : rebond 180 <-> 0
    }
}

// ----------------------------- pinscan (debug câblage SRF05) -------------------
// Ne touche PAS aux pins reserves : I2C0 moteurs (4,5), I2C1 (6,7), servo (22),
// CYW43 (23,24,25,29 : toucher = reset WiFi/BT). Les moteurs sont coupes avant
// (le scan reconfigure des GPIO) et l'I2C0 est re-initie apres.
void sonar_pinscan(void) {
    moteurs_stop();
    static const int skip[] = {4, 5, 6, 7, 22, 23, 24, 25, 29};
    char buf[200];
    int p = snprintf(buf, sizeof buf, "pinscan:");
    for (int trig = 0; trig < 30; trig++) {
        bool st = false;
        for (unsigned k = 0; k < sizeof skip / sizeof skip[0]; k++) if (trig == skip[k]) st = true;
        if (st) continue;
        for (int e = 0; e < 30; e++) {
            if (e == trig) continue;
            bool se = false;
            for (unsigned k = 0; k < sizeof skip / sizeof skip[0]; k++) if (e == skip[k]) se = true;
            if (se) continue;
            gpio_init(e); gpio_set_dir(e, GPIO_IN); gpio_pull_down(e);
        }
        gpio_init(trig); gpio_set_dir(trig, GPIO_OUT); gpio_put(trig, 0);
        sleep_us(2);
        gpio_put(trig, 1); sleep_us(10); gpio_put(trig, 0);
        uint32_t t0 = time_us_32();
        while ((int32_t)(time_us_32() - t0) < 40000) {   // fenetre echo 40 ms (inclut no-echo ~38 ms)
            for (int e = 0; e < 30; e++) {
                if (e == trig) continue;
                bool se = false;
                for (unsigned k = 0; k < sizeof skip / sizeof skip[0]; k++) if (e == skip[k]) se = true;
                if (se) continue;
                if (gpio_get(e)) {
                    uint32_t deb = time_us_32();
                    while (gpio_get(e)) {
                        watchdog_update();
                        if ((int32_t)(time_us_32() - deb) > 38000) break;
                    }
                    uint32_t w = time_us_32() - deb;
                    if (w > 100 && w < 38000) {   // ~1,7 cm .. 6,5 m
                        float cm = (float)w * 0.0343f / 2.0f;
                        p += snprintf(buf + p, sizeof buf - p, " T%d>E%d %.0fcm", trig, e, cm);
                        if (p > 150) { ble_send_line(buf); printf("%s", buf); p = snprintf(buf, sizeof buf, "pinscan:"); }
                    }
                }
            }
        }
        gpio_init(trig); gpio_set_dir(trig, GPIO_IN); gpio_pull_down(trig);
        watchdog_update();
    }
    p += snprintf(buf + p, sizeof buf - p, "\n");
    ble_send_line(buf);
    printf("%s", buf);
    // restaure le materiel reel
    sonar_hw_init();
    motors_hw_init();
}

// ----------------------------- surveillance obstacle ----------------------------
// Mesure periodique du SRF05 (hors scan) : si un obstacle est a moins de
// OBST_SEUIL_CM, les moteurs sont coupes et les "move" vers l'avant seront
// refuses par cmd.c jusqu'a ce que la voie se libere (> OBST_RELACHE_CM).
// Hysteresis pour eviter le battement. Capteur KO/timeout (-1) = voie libre.
#define OBST_SEUIL_CM    10.0f
#define OBST_RELACHE_CM  15.0f
#define OBST_POLL_US     100000u

static volatile float s_dist = -1.0f;
static volatile int   s_obstacle = 0;
static uint32_t s_dernier_poll = 0;
static uint32_t s_dernier_err = 0;

int sonar_obstacle_actif(void) { return s_obstacle; }
float sonar_derniere_dist(void) { return s_dist; }

void sonar_poll(void) {
    if (scan_on) return;                       // le balayage utilise deja le capteur
    uint32_t now = time_us_32();
    if ((int32_t)(now - s_dernier_poll) < (int32_t)OBST_POLL_US) return;
    s_dernier_poll = now;

    float d = lire_distance_cm();
    s_dist = d;

    if (d >= 0.0f && d < OBST_SEUIL_CM) {
        if (!s_obstacle) {
            s_obstacle = 1;
            s_dernier_err = now;
            int32_t c[4]; get_cons(c);
            if (c[0] || c[1] || c[2] || c[3]) moteurs_stop();
            char l[48];
            snprintf(l, sizeof l, "err obstacle %ldcm\n", (long)(d + 0.5f));
            ble_send_line(l);
            printf("OBSTACLE %.0f cm -> stop\n", d);
        } else {
            // un move a pu passer entre deux polls : on recoupe si consigne non nulle
            int32_t c[4]; get_cons(c);
            if (c[0] || c[1] || c[2] || c[3]) moteurs_stop();
            if ((int32_t)(now - s_dernier_err) > 1000000) {   // notif rate-limitee 1 Hz
                s_dernier_err = now;
                char l[48];
                snprintf(l, sizeof l, "err obstacle %ldcm\n", (long)(d + 0.5f));
                ble_send_line(l);
            }
        }
    } else if (s_obstacle && (d < 0.0f || d > OBST_RELACHE_CM)) {
        s_obstacle = 0;
        ble_send_line("ok obstacle_leve\n");
        printf("obstacle leve (%.0f cm)\n", d);
    }
}
