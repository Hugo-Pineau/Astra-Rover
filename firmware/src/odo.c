// odo.c — odometrie encodeurs Yahboom 4CH (cf. odo.h pour le contrat).
#include "config.h"
#include "odo.h"
#include "motors.h"              // motors_i2c_read (mutex I2C0 partage)

#include "pico/stdlib.h"         // time_us_32

#if ODO_ENABLE

// Seqlock : core1 ecrit (odo_update), core0 lit (commande 'odo', telemetrie 'tl').
static int32_t raw_last[4] = {0, 0, 0, 0};        // core1 seul
static volatile int32_t cumul[4] = {0, 0, 0, 0};  // cumules depuis le boot
static volatile uint32_t cumul_seq = 0;
static int started = 0;                           // core1 seul : baseline faite
static int log_done = 0;                          // core1 seul : log deja demande
static volatile int log_pending = 0;              // pose par core1, consomme par core0
static volatile int bus_err = 0;
static volatile float v_filt = 0.0f;              // m/s, ecrit core1 / lu core0
static float dist_prev = 0.0f;                    // core1 seul
static uint32_t t_prev = 0;                       // core1 seul

// Lecture brute des 4 compteurs : 0 = OK, -1 = bus KO, 1 = les 4 lisent 0.
static int odo_read_raw(int32_t raw[4]) {
    uint8_t b[4];
    int zeros = 0;
    for (int i = 0; i < 4; i++) {
        if (motors_i2c_read(ADR_MOT, (uint8_t)(ODO_REG_ENC + i), b, 4) < 0) return -1;
        raw[i] = (int32_t)(((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
                           ((uint32_t)b[2] << 8) | (uint32_t)b[3]);
        if (raw[i] == 0) zeros++;
    }
    return (zeros == 4) ? 1 : 0;
}

void odo_update(void) {
    int32_t raw[4];
    int r = odo_read_raw(raw);
    // Correctif review P2.2 : au boot, rover immobile, les 4 compteurs lisent
    // legitiment 0 -> c'est une baseline VALIDE, pas une panne. On ne traite
    // "4 zeros" comme suspect que si le rover a deja bouge (started == 1).
    if (r == 1 && !started) r = 0;
    if (r != 0) {
        // Lecture inexploitable : on ne touche PAS aux compteurs (dist figee,
        // 0 si jamais lu) et on ne logue qu'une fois, via core0.
        if (r < 0) bus_err++;
        if (!log_done) { log_done = 1; log_pending = (r < 0) ? 1 : 2; }
        return;
    }
    uint32_t now = time_us_32();
    if (!started) {                 // 1re lecture valide : baseline, delta nul
        for (int i = 0; i < 4; i++) raw_last[i] = raw[i];
        started = 1;
        t_prev = now;
        dist_prev = 0.0f;
        return;
    }
    cumul_seq++;
    __compiler_memory_barrier();
    for (int i = 0; i < 4; i++) {
        // delta signe en arithmetique NON signee : wrap int32 du driver gere
        // sans debordement signe (UB) ; cumul wrappera de la meme facon.
        cumul[i] = (int32_t)((uint32_t)cumul[i] +
                             ((uint32_t)raw[i] - (uint32_t)raw_last[i]));
        raw_last[i] = raw[i];
    }
    __compiler_memory_barrier();
    cumul_seq++;
    // vitesse : derivee de la distance sur la periode, filtre passe-bas simple
    float d = odo_dist_m();
    float dt = (float)(int32_t)(now - t_prev) / 1000000.0f;
    if (dt > 0.001f) v_filt = 0.6f * v_filt + 0.4f * ((d - dist_prev) / dt);
    t_prev = now;
    dist_prev = d;
}

void odo_get(int32_t c[4]) {
    for (int k = 0; k < 1000; k++) {
        uint32_t s1 = cumul_seq;
        __compiler_memory_barrier();
        for (int i = 0; i < 4; i++) c[i] = cumul[i];
        __compiler_memory_barrier();
        uint32_t s2 = cumul_seq;
        if (s1 == s2 && !(s1 & 1)) return;
    }
    for (int i = 0; i < 4; i++) c[i] = cumul[i];   // repli : lecture peut etre en cours
}

int32_t odo_ticks(int i) {
    if (i < 0 || i > 3) return 0;
    int32_t c[4];
    odo_get(c);
    return c[i];
}

float odo_dist_m(void) {
    int32_t c[4];
    odo_get(c);
    double s = 0.0;
    for (int i = 0; i < 4; i++) s += (c[i] < 0) ? -(double)c[i] : (double)c[i];
    return (float)(s / 4.0 * ODO_M_PAR_TICK);   // moyenne des |compteurs| * m/tick
}

float odo_vitesse_m_s(void) { return v_filt; }
int   odo_erreurs(void)     { return bus_err; }

int odo_take_log(void) {
    int v = log_pending;
    log_pending = 0;
    return v;
}

#else   // ODO_ENABLE == 0 : stubs, aucune lecture I2C

void    odo_update(void) {}
void    odo_get(int32_t c[4]) { for (int i = 0; i < 4; i++) c[i] = 0; }
int32_t odo_ticks(int i) { (void)i; return 0; }
float   odo_dist_m(void) { return 0.0f; }
float   odo_vitesse_m_s(void) { return 0.0f; }
int     odo_erreurs(void) { return 0; }
int     odo_take_log(void) { return 0; }

#endif
