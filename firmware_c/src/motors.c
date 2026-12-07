<<<<<<< HEAD
// motors.c â€” driver moteurs Yahboom 4CH (STM32 @ 0x26 sur I2C0 GP4/GP5, 100 kHz).
// Reference : exemples officiels Yahboom (moteurs.py, test_moteur.py, test_batterie.py).
//
// Securite :
//  - clamp [-3600..3600] sur chaque canal (doc Yahboom)
//  - rampe dans core1 : 0 -> 3600 en ~0,3 s (pas de demarrage a fond)
//  - dead-man 3 s sur dernier_move (core0) : stop auto
//  - pendant TOUTE ecriture flash (OTA, cfg, black box, macros), core1 est parque
//    EN RAM (core1_spin, __no_inline_not_in_flash_func) avec handshake
//    core1_parked + __sev() au reveil : jamais de code flash pendant une
//    erase/program flash.
//  - anti-patinage (CALIBRAGE.md 5g, p-odo) dans la boucle core1, actif selon
//    cfg.anti_patinage (persiste, p-conf).
#include "config.h"
#include "motors.h"
#include "odo.h"
#include "cfgstore.h"   // cfg.anti_patinage (p-conf : seuil effectif persistÃ©)
#include "pico/multicore.h"
#include "pico/mutex.h"

#define I2C_MOT     i2c0
#define PIN_SDA_MOT 4
#define PIN_SCL_MOT 5

#define RAMPE_STEP  120          // par tick de 10 ms : 3600 en 30 ticks (~0,3 s)
#define DEADMAN_US  3000000u

// ---- anti-patinage (CALIBRAGE.md 5g, ancien code MicroPython, p-odo) ----
// Dans la boucle core1 (100 Hz) : lire les 4 encodeurs, calculer la vitesse de
// chaque roue ; si une roue depasse la mediane de +SEUIL_PATINAGE % dans le meme
// sens, sa consigne est reduite a FACTEUR_CORRECTION %.
// L'actif/inactif est cfg.anti_patinage (0/1, persistÃ© en flash, commande "set anti_patinage").
#define SEUIL_PATINAGE      35      // % au-dessus de la mediane (meme sens)
#define FACTEUR_CORRECTION  60      // consigne de la roue qui patine reduite a 60 %
#define PATINAGE_PERIODE_US 100000u // lecture encodeurs toutes les 100 ms
#define PATINAGE_MIN_IMP    5.0f    // mediane min (imp/100 ms) pour declencher

static mutex_t mx_i2c0;

volatile int speed_pct = MOT_SPEED_DEF;
volatile uint32_t dernier_move = 0;
volatile int core1_pause = 0;
volatile int core1_parked = 0;
volatile uint32_t core0_heartbeat = 0;
// 1 (defaut, OTA) : core1 zero la consigne ET ecrit 0 sur le bus avant de se
// parquer (le rover ne doit pas rouler pendant une longue programmation flash).
// 0 (black box / macros, p-logbox) : on garde cur[] et la derniere PWM (program
// de 256 o ~ 1 ms, erase secteur ~ 45 ms) -> aucun a-coup moteur.
volatile int park_zero_motors = 1;

// consigne 4 canaux, seqlock (core0 ecrit, core1 lit a 100 Hz)
static volatile int32_t cons[4] = {0, 0, 0, 0};
static volatile uint32_t cons_seq = 0;

void set_cons(int32_t c0, int32_t c1, int32_t c2, int32_t c3) {
    cons_seq++;
    __compiler_memory_barrier();
    cons[0] = c0; cons[1] = c1; cons[2] = c2; cons[3] = c3;
    __compiler_memory_barrier();
    cons_seq++;
}

#ifdef HOST_TEST
// Compteur de test host (build -DHOST_TEST uniquement) : nombre de get_cons
// ayant epuise les 1000 re-essais (retour du dernier etat lu, potentiellement
// non coherent). Sur la cible M0+ (acces memoire dans l'ordre) une lecture
// acceptee par le test s1==s2 pair est toujours coherente.
volatile long host_seq_exhausted = 0;
// Hooks de test host (build -DHOST_TEST uniquement) : pilotent le seqlock pas
// a pas pour un test deterministe du protocole (aucun effet sur le firmware).
uint32_t host_test_cons_seq(void) { return cons_seq; }
void host_test_force_cons_seq(uint32_t s) { cons_seq = s; }
void host_test_raw_cons(const int32_t c[4]) { for (int i = 0; i < 4; i++) cons[i] = c[i]; }
#endif

void get_cons(int32_t c[4]) {
    for (int k = 0; k < 1000; k++) {
        uint32_t s1 = cons_seq;
        __compiler_memory_barrier();
        c[0] = cons[0]; c[1] = cons[1]; c[2] = cons[2]; c[3] = cons[3];
        __compiler_memory_barrier();
        uint32_t s2 = cons_seq;
        if (s1 == s2 && !(s1 & 1)) return;
    }
#ifdef HOST_TEST
    host_seq_exhausted++;   // repli borne atteint (teste uniquement en build host)
#endif
}

void motors_hw_init(void) {
    mutex_init(&mx_i2c0);
    i2c_init(I2C_MOT, 100000);   // 100 kHz (exemples Yahboom)
    gpio_set_function(PIN_SDA_MOT, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL_MOT, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA_MOT);
    gpio_pull_up(PIN_SCL_MOT);
}

// Ecrit la consigne vitesse : reg 0x07 + 4 x int16 big-endian (doc Yahboom).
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
    if (r < 0) r = i2c_write_timeout_us(I2C_MOT, ADR_MOT, t, 9, false, 20000);  // 1 retry
    mutex_exit(&mx_i2c0);
    return r < 0 ? -1 : 0;
}

static volatile bool stop_now = false;   // stop immediat : core1 remet cur[] a 0

void moteurs_stop(void) {
    set_cons(0, 0, 0, 0);
    stop_now = true;   // sinon core1 reecrit cur[] (rampe) 10 ms plus tard
    moteurs_write((const int16_t[]){0, 0, 0, 0});
}

// move mecanum, base derivee des exemples Yahboom :
//   avancer (vx>0)        -> (-vx,-vx,-vx,-vx)
//   translation droite    -> (-vy,+vy,+vy,-vy)
//   rotation droite (w>0) -> (-w,-w,+w,+w)
// donc c = (-vx-vy-w, -vx+vy-w, -vx+vy+w, -vx-vy+w), vx/vy/w en [-100..100]
// mis a l'echelle x36 puis par speed_pct.
void move_set(int vx, int vy, int w) {
    if (vx > 100) vx = 100; if (vx < -100) vx = -100;
    if (vy > 100) vy = 100; if (vy < -100) vy = -100;
    if (w > 100) w = 100;   if (w < -100) w = -100;
    vy = -vy;   // INVERSION constatÃ©e sur le rover reel : le pattern Yahboom
                // "droite" (-v,+v,+v,-v) partait a GAUCHE -> on inverse vy pour que
                // vy > 0 = translation droite physique.
    int sp = speed_pct; if (sp < 0) sp = 0; if (sp > 100) sp = 100;
    int32_t s = 36 * sp / 100;   // 100 -> 3600 a 100 %
    if (sp > 0 && s == 0) s = 1; // speed 1..2 doit encore bouger (unite minimale)
    int32_t c[4] = {(-vx - vy - w) * s, (-vx + vy - w) * s,
                    (-vx + vy + w) * s, (-vx - vy + w) * s};
    // normalisation si le mix depasse MOT_MAX (sinon clamp canal par canal = direction faussee)
    int32_t m = 0;
    for (int i = 0; i < 4; i++) { int32_t a = c[i] < 0 ? -c[i] : c[i]; if (a > m) m = a; }
    if (m > MOT_MAX) for (int i = 0; i < 4; i++) c[i] = (int32_t)((int64_t)c[i] * MOT_MAX / m);
    set_cons(c[0], c[1], c[2], c[3]);
}

float lire_batterie_v(void) {
    uint8_t b[2] = {0, 0};
    if (motors_i2c_read(ADR_MOT, REG_BAT, b, 2) < 0) return -1.0f;
    return ((b[0] << 8) | b[1]) / 10.0f;   // doc Yahboom : /10 = volts
}

void motors_i2c_lock(void) { mutex_enter_blocking(&mx_i2c0); }
void motors_i2c_unlock(void) { mutex_exit(&mx_i2c0); }

// Lecture registre quelconque sur I2C0 (sonde "i2cr", encodeurs odo) ; -1 si bus KO.
int motors_i2c_read(uint8_t adr, uint8_t reg, uint8_t *b, int len) {
    mutex_enter_blocking(&mx_i2c0);
    int r = i2c_write_timeout_us(I2C_MOT, adr, &reg, 1, true, 5000);
    if (r >= 0) r = i2c_read_timeout_us(I2C_MOT, adr, b, len, false, 8000);
    mutex_exit(&mx_i2c0);
    return r < 0 ? -1 : 0;
}

// Park core1 EN RAM pendant les ecritures flash (OTA/cfg/blackbox/macros) :
// ne retourne en flash que quand core1_pause retombe a 0 (pose par core0 avec __sev()).
void __no_inline_not_in_flash_func(core1_spin)(void) {
    core1_parked = 1;
    __compiler_memory_barrier();
    while (core1_pause) __wfe();
    core1_parked = 0;
}

// Boucle core1 100 Hz : applique la consigne avec une rampe (anti demarrage a fond).
void core1_moteurs(void) {
    int32_t cur[4] = {0, 0, 0, 0};
    int pat[4] = {0, 0, 0, 0};                  // roue i detectee en patinage
    static int32_t prev_enc[4] = {0, 0, 0, 0};
    static uint32_t last_anti = 0;
    while (true) {
        if (core1_pause) {
            // park : par defaut (OTA) on zero cur[] ET on ecrit 0 sur le bus
            // AVANT de dormir, sinon la carte Yahboom garde la derniere
            // consigne pendant toute l'OTA (rover qui roule tout seul).
            // park_zero_motors=0 (black box / macros) : on garde la consigne,
            // le park est court (page 256 o / erase secteur) -> pas de coupure moteur.
            if (park_zero_motors) {
                for (int i = 0; i < 4; i++) cur[i] = 0;
                moteurs_write((const int16_t[]){0, 0, 0, 0});
            }
            core1_spin();   // dort en RAM pendant l'operation flash
        }
        if (stop_now) { stop_now = false; for (int i = 0; i < 4; i++) cur[i] = 0; }
        // watchdog : core1 ne nourrit que si core0 est vivant (heartbeat < 6 s)
        {
            static uint32_t dernier_hb = 0, hb_maj = 0;
            uint32_t hb = core0_heartbeat;
            if (hb != dernier_hb) { dernier_hb = hb; hb_maj = time_us_32(); }
            if ((int32_t)(time_us_32() - hb_maj) < 6000000) watchdog_update();
        }
        // ---- anti-patinage (CALIBRAGE 5g, p-odo) : toutes les 100 ms, lire les 4
        // encodeurs et calculer la vitesse de chaque roue ; si une roue depasse
        // la mediane de +SEUIL_PATINAGE % dans le meme sens, sa consigne est
        // reduite a FACTEUR_CORRECTION %. Actif selon cfg.anti_patinage (p-conf).
        if (cfg.anti_patinage) {
            uint32_t now = time_us_32();
            if ((int32_t)(now - last_anti) >= (int32_t)PATINAGE_PERIODE_US) {
                last_anti = now;
                odo_update();
                int32_t enc[4];
                odo_get(enc);
                float v[4], s[4];
                for (int i = 0; i < 4; i++) {
                    v[i] = (float)(enc[i] - prev_enc[i]);
                    prev_enc[i] = enc[i];
                    s[i] = v[i];
                }
                for (int a = 0; a < 4; a++)       // tri croissant (4 elements)
                    for (int b = a + 1; b < 4; b++)
                        if (s[b] < s[a]) { float t = s[a]; s[a] = s[b]; s[b] = t; }
                float med = (s[1] + s[2]) / 2.0f;   // mediane des 4 vitesses
                for (int i = 0; i < 4; i++) {
                    pat[i] = 0;
                    if (med != 0.0f && fabsf(med) >= PATINAGE_MIN_IMP &&
                        ((v[i] > 0.0f) == (med > 0.0f)) &&          // meme sens
                        fabsf(v[i]) > fabsf(med) * (1.0f + SEUIL_PATINAGE / 100.0f))
                        pat[i] = 1;
                }
            }
        }
        int32_t c[4];
        get_cons(c);
        for (int i = 0; i < 4; i++) {
            int32_t t = c[i];
            if (pat[i]) t = (int32_t)((int64_t)t * FACTEUR_CORRECTION / 100);
            if (cur[i] < t) { cur[i] += RAMPE_STEP; if (cur[i] > t) cur[i] = t; }
            else if (cur[i] > t) { cur[i] -= RAMPE_STEP; if (cur[i] < t) cur[i] = t; }
        }
        moteurs_write((const int16_t[]){(int16_t)cur[0], (int16_t)cur[1],
                                        (int16_t)cur[2], (int16_t)cur[3]});
        sleep_us(10000);   // 100 Hz
    }
}

// Dead-man, appele depuis la boucle core0 : > 3 s sans commande mouvement -> stop.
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
=======
// motors.c â€” driver moteurs Yahboom 4CH (STM32 @ 0x26 sur I2C0 GP4/GP5, 100 kHz).
// Reference : exemples officiels Yahboom (moteurs.py, test_moteur.py, test_batterie.py).
//
// Securite :
//  - clamp [-3600..3600] sur chaque canal (doc Yahboom)
//  - rampe dans core1 : 0 -> 3600 en ~0,3 s (pas de demarrage a fond)
//  - dead-man 3 s sur dernier_move (core0) : stop auto
//  - pendant TOUTE ecriture flash (OTA, cfg, black box, macros), core1 est parque
//    EN RAM (core1_spin, __no_inline_not_in_flash_func) avec handshake
//    core1_parked + __sev() au reveil : jamais de code flash pendant une
//    erase/program flash.
//  - anti-patinage (CALIBRAGE.md 5g, p-odo) dans la boucle core1, actif selon
//    cfg.anti_patinage (persiste, p-conf).
#include "config.h"
#include "motors.h"
#include "odo.h"
#include "cfgstore.h"   // cfg.anti_patinage (p-conf : seuil effectif persistÃ©)
#include "pico/multicore.h"
#include "pico/mutex.h"

#define I2C_MOT     i2c0
#define PIN_SDA_MOT 4
#define PIN_SCL_MOT 5

#define RAMPE_STEP  120          // par tick de 10 ms : 3600 en 30 ticks (~0,3 s)
#define DEADMAN_US  3000000u

// ---- anti-patinage (CALIBRAGE.md 5g, ancien code MicroPython, p-odo) ----
// Dans la boucle core1 (100 Hz) : lire les 4 encodeurs, calculer la vitesse de
// chaque roue ; si une roue depasse la mediane de +SEUIL_PATINAGE % dans le meme
// sens, sa consigne est reduite a FACTEUR_CORRECTION %.
// L'actif/inactif est cfg.anti_patinage (0/1, persistÃ© en flash, commande "set anti_patinage").
#define SEUIL_PATINAGE      35      // % au-dessus de la mediane (meme sens)
#define FACTEUR_CORRECTION  60      // consigne de la roue qui patine reduite a 60 %
#define PATINAGE_PERIODE_US 100000u // lecture encodeurs toutes les 100 ms
#define PATINAGE_MIN_IMP    5.0f    // mediane min (imp/100 ms) pour declencher

static mutex_t mx_i2c0;

volatile int speed_pct = MOT_SPEED_DEF;
volatile uint32_t dernier_move = 0;
volatile int core1_pause = 0;
volatile int core1_parked = 0;
volatile uint32_t core0_heartbeat = 0;
// 1 (defaut, OTA) : core1 zero la consigne ET ecrit 0 sur le bus avant de se
// parquer (le rover ne doit pas rouler pendant une longue programmation flash).
// 0 (black box / macros, p-logbox) : on garde cur[] et la derniere PWM (program
// de 256 o ~ 1 ms, erase secteur ~ 45 ms) -> aucun a-coup moteur.
volatile int park_zero_motors = 1;

// consigne 4 canaux, seqlock (core0 ecrit, core1 lit a 100 Hz)
static volatile int32_t cons[4] = {0, 0, 0, 0};
static volatile uint32_t cons_seq = 0;

void set_cons(int32_t c0, int32_t c1, int32_t c2, int32_t c3) {
    cons_seq++;
    __compiler_memory_barrier();
    cons[0] = c0; cons[1] = c1; cons[2] = c2; cons[3] = c3;
    __compiler_memory_barrier();
    cons_seq++;
}

#ifdef HOST_TEST
// Compteur de test host (build -DHOST_TEST uniquement) : nombre de get_cons
// ayant epuise les 1000 re-essais (retour du dernier etat lu, potentiellement
// non coherent). Sur la cible M0+ (acces memoire dans l'ordre) une lecture
// acceptee par le test s1==s2 pair est toujours coherente.
volatile long host_seq_exhausted = 0;
// Hooks de test host (build -DHOST_TEST uniquement) : pilotent le seqlock pas
// a pas pour un test deterministe du protocole (aucun effet sur le firmware).
uint32_t host_test_cons_seq(void) { return cons_seq; }
void host_test_force_cons_seq(uint32_t s) { cons_seq = s; }
void host_test_raw_cons(const int32_t c[4]) { for (int i = 0; i < 4; i++) cons[i] = c[i]; }
#endif

void get_cons(int32_t c[4]) {
    for (int k = 0; k < 1000; k++) {
        uint32_t s1 = cons_seq;
        __compiler_memory_barrier();
        c[0] = cons[0]; c[1] = cons[1]; c[2] = cons[2]; c[3] = cons[3];
        __compiler_memory_barrier();
        uint32_t s2 = cons_seq;
        if (s1 == s2 && !(s1 & 1)) return;
    }
#ifdef HOST_TEST
    host_seq_exhausted++;   // repli borne atteint (teste uniquement en build host)
#endif
}

void motors_hw_init(void) {
    mutex_init(&mx_i2c0);
    i2c_init(I2C_MOT, 100000);   // 100 kHz (exemples Yahboom)
    gpio_set_function(PIN_SDA_MOT, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL_MOT, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA_MOT);
    gpio_pull_up(PIN_SCL_MOT);
}

// Ecrit la consigne vitesse : reg 0x07 + 4 x int16 big-endian (doc Yahboom).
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
    if (r < 0) r = i2c_write_timeout_us(I2C_MOT, ADR_MOT, t, 9, false, 20000);  // 1 retry
    mutex_exit(&mx_i2c0);
    return r < 0 ? -1 : 0;
}

static volatile bool stop_now = false;   // stop immediat : core1 remet cur[] a 0

void moteurs_stop(void) {
    set_cons(0, 0, 0, 0);
    stop_now = true;   // sinon core1 reecrit cur[] (rampe) 10 ms plus tard
    moteurs_write((const int16_t[]){0, 0, 0, 0});
}

// move mecanum, base derivee des exemples Yahboom :
//   avancer (vx>0)        -> (-vx,-vx,-vx,-vx)
//   translation droite    -> (-vy,+vy,+vy,-vy)
//   rotation droite (w>0) -> (-w,-w,+w,+w)
// donc c = (-vx-vy-w, -vx+vy-w, -vx+vy+w, -vx-vy+w), vx/vy/w en [-100..100]
// mis a l'echelle x36 puis par speed_pct.
void move_set(int vx, int vy, int w) {
    if (vx > 100) vx = 100; if (vx < -100) vx = -100;
    if (vy > 100) vy = 100; if (vy < -100) vy = -100;
    if (w > 100) w = 100;   if (w < -100) w = -100;
    vy = -vy;   // INVERSION constatÃ©e sur le rover reel : le pattern Yahboom
                // "droite" (-v,+v,+v,-v) partait a GAUCHE -> on inverse vy pour que
                // vy > 0 = translation droite physique.
    int sp = speed_pct; if (sp < 0) sp = 0; if (sp > 100) sp = 100;
    int32_t s = 36 * sp / 100;   // 100 -> 3600 a 100 %
    if (sp > 0 && s == 0) s = 1; // speed 1..2 doit encore bouger (unite minimale)
    int32_t c[4] = {(-vx - vy - w) * s, (-vx + vy - w) * s,
                    (-vx + vy + w) * s, (-vx - vy + w) * s};
    // normalisation si le mix depasse MOT_MAX (sinon clamp canal par canal = direction faussee)
    int32_t m = 0;
    for (int i = 0; i < 4; i++) { int32_t a = c[i] < 0 ? -c[i] : c[i]; if (a > m) m = a; }
    if (m > MOT_MAX) for (int i = 0; i < 4; i++) c[i] = (int32_t)((int64_t)c[i] * MOT_MAX / m);
    set_cons(c[0], c[1], c[2], c[3]);
}

float lire_batterie_v(void) {
    uint8_t b[2] = {0, 0};
    if (motors_i2c_read(ADR_MOT, REG_BAT, b, 2) < 0) return -1.0f;
    return ((b[0] << 8) | b[1]) / 10.0f;   // doc Yahboom : /10 = volts
}

void motors_i2c_lock(void) { mutex_enter_blocking(&mx_i2c0); }
void motors_i2c_unlock(void) { mutex_exit(&mx_i2c0); }

// Lecture registre quelconque sur I2C0 (sonde "i2cr", encodeurs odo) ; -1 si bus KO.
int motors_i2c_read(uint8_t adr, uint8_t reg, uint8_t *b, int len) {
    mutex_enter_blocking(&mx_i2c0);
    int r = i2c_write_timeout_us(I2C_MOT, adr, &reg, 1, true, 5000);
    if (r >= 0) r = i2c_read_timeout_us(I2C_MOT, adr, b, len, false, 8000);
    mutex_exit(&mx_i2c0);
    return r < 0 ? -1 : 0;
}

// Park core1 EN RAM pendant les ecritures flash (OTA/cfg/blackbox/macros) :
// ne retourne en flash que quand core1_pause retombe a 0 (pose par core0 avec __sev()).
void __no_inline_not_in_flash_func(core1_spin)(void) {
    core1_parked = 1;
    __compiler_memory_barrier();
    while (core1_pause) __wfe();
    core1_parked = 0;
}

// Boucle core1 100 Hz : applique la consigne avec une rampe (anti demarrage a fond).
void core1_moteurs(void) {
    int32_t cur[4] = {0, 0, 0, 0};
    int pat[4] = {0, 0, 0, 0};                  // roue i detectee en patinage
    static int32_t prev_enc[4] = {0, 0, 0, 0};
    static uint32_t last_anti = 0;
    while (true) {
        if (core1_pause) {
            // park : par defaut (OTA) on zero cur[] ET on ecrit 0 sur le bus
            // AVANT de dormir, sinon la carte Yahboom garde la derniere
            // consigne pendant toute l'OTA (rover qui roule tout seul).
            // park_zero_motors=0 (black box / macros) : on garde la consigne,
            // le park est court (page 256 o / erase secteur) -> pas de coupure moteur.
            if (park_zero_motors) {
                for (int i = 0; i < 4; i++) cur[i] = 0;
                moteurs_write((const int16_t[]){0, 0, 0, 0});
            }
            core1_spin();   // dort en RAM pendant l'operation flash
        }
        if (stop_now) { stop_now = false; for (int i = 0; i < 4; i++) cur[i] = 0; }
        // watchdog : core1 ne nourrit que si core0 est vivant (heartbeat < 6 s)
        {
            static uint32_t dernier_hb = 0, hb_maj = 0;
            uint32_t hb = core0_heartbeat;
            if (hb != dernier_hb) { dernier_hb = hb; hb_maj = time_us_32(); }
            if ((int32_t)(time_us_32() - hb_maj) < 6000000) watchdog_update();
        }
        // ---- anti-patinage (CALIBRAGE 5g, p-odo) : toutes les 100 ms, lire les 4
        // encodeurs et calculer la vitesse de chaque roue ; si une roue depasse
        // la mediane de +SEUIL_PATINAGE % dans le meme sens, sa consigne est
        // reduite a FACTEUR_CORRECTION %. Actif selon cfg.anti_patinage (p-conf).
        if (cfg.anti_patinage) {
            uint32_t now = time_us_32();
            if ((int32_t)(now - last_anti) >= (int32_t)PATINAGE_PERIODE_US) {
                last_anti = now;
                odo_update();
                int32_t enc[4];
                odo_get(enc);
                float v[4], s[4];
                for (int i = 0; i < 4; i++) {
                    v[i] = (float)(enc[i] - prev_enc[i]);
                    prev_enc[i] = enc[i];
                    s[i] = v[i];
                }
                for (int a = 0; a < 4; a++)       // tri croissant (4 elements)
                    for (int b = a + 1; b < 4; b++)
                        if (s[b] < s[a]) { float t = s[a]; s[a] = s[b]; s[b] = t; }
                float med = (s[1] + s[2]) / 2.0f;   // mediane des 4 vitesses
                for (int i = 0; i < 4; i++) {
                    pat[i] = 0;
                    if (med != 0.0f && fabsf(med) >= PATINAGE_MIN_IMP &&
                        ((v[i] > 0.0f) == (med > 0.0f)) &&          // meme sens
                        fabsf(v[i]) > fabsf(med) * (1.0f + SEUIL_PATINAGE / 100.0f))
                        pat[i] = 1;
                }
            }
        }
        int32_t c[4];
        get_cons(c);
        for (int i = 0; i < 4; i++) {
            int32_t t = c[i];
            if (pat[i]) t = (int32_t)((int64_t)t * FACTEUR_CORRECTION / 100);
            if (cur[i] < t) { cur[i] += RAMPE_STEP; if (cur[i] > t) cur[i] = t; }
            else if (cur[i] > t) { cur[i] -= RAMPE_STEP; if (cur[i] < t) cur[i] = t; }
        }
        moteurs_write((const int16_t[]){(int16_t)cur[0], (int16_t)cur[1],
                                        (int16_t)cur[2], (int16_t)cur[3]});
        sleep_us(10000);   // 100 Hz
    }
}

// Dead-man, appele depuis la boucle core0 : > 3 s sans commande mouvement -> stop.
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
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
