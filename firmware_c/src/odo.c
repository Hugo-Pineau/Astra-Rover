<<<<<<< HEAD
// odo.c â€” odometrie par encodeurs + deplacements en boucle fermee + stall.
//
// Encodeurs : driver Yahboom @0x26 (I2C0 GP4/GP5), registres 0x20+i (i=0..3),
// 4 octets int32 big-endian par roue, lus via motors_i2c_read(0x26, 0x20+i, b, 4).
// CALIBRAGE.md 5e : 45x13 = 585 impulsions/tour, roue 68 mm.
//
// Les compteurs internes (int32 signes) sont CUMULES depuis le boot par delta
// signe contre la lecture brute precedente (robuste au wrap int32 du STM32) ;
// odo_reset() les remet a zero.
//
// Deplacements en boucle fermee (TCP "go <m>" / "turn <deg>") : traites dans la
// boucle principale core0 via req_go/req_turn (comme req_dist/req_bias_cal) :
// AUCUN traitement long dans un callback lwIP ; watchdog + cyw43_arch_poll()
// nourris a chaque iteration de la boucle fermee.
//
// Securite : "go" vers l'avant est refuse si obstacle_cm() < OBSTACLE_STOP_CM
// (LECTURE SEULE de obstacle_cm() ; le code anti-collision n'est pas modifie).
#include "config.h"
#include "odo.h"
#include "motors.h"
#include "sensors.h"
#include "net.h"
#include "pico/mutex.h"

#define STALL_PERIOD_US  100000u     // periode de la detection de stall (100 ms)
#define STALL_DELAI_US   2000000u    // consigne non nulle depuis > 2 s
#define STALL_SEUIL_IMP  2           // |delta| < 2 imp / 100 ms = roues immobiles
#define GO_TIMEOUT_US    30000000u   // duree max d'un go (30 s, securite)
#define TURN_TIMEOUT_US  30000000u   // duree max d'un turn (30 s, securite)
#define MOVE_LOOP_MS     20          // periode de la boucle fermee (50 Hz)

static mutex_t mx_odo;
static int32_t raw_last[ODO_NB] = {0, 0, 0, 0};
static int32_t cumul[ODO_NB] = {0, 0, 0, 0};
static volatile uint32_t cumul_seq = 0;
static int started = 0;

volatile int odo_stall_count = 0;
volatile int odo_abort = 0;
volatile int odo_bus_err = 0;

void odo_init(void) {
    mutex_init(&mx_odo);
    for (int i = 0; i < ODO_NB; i++) { cumul[i] = 0; raw_last[i] = 0; }
    started = 0;
    cumul_seq = 0;
}

// Lecture brute des 4 compteurs du driver : reg 0x20+i, int32 big-endian signe.
int odo_read(int32_t raw[ODO_NB]) {
    uint8_t b[4];
    for (int i = 0; i < ODO_NB; i++) {
        if (motors_i2c_read(ODO_ADR, (uint8_t)(ODO_REG_BASE + i), b, 4) < 0) return -1;
        raw[i] = (int32_t)(((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
                           ((uint32_t)b[2] << 8) | (uint32_t)b[3]);
    }
    return 0;
}

// Lit les encodeurs et cumule les deltas signes dans les compteurs internes.
// Appelable depuis core0 (boucle principale) ET core1 (anti-patinage 100 Hz) :
// mutex dedie, ordre de locks toujours mx_odo -> mx_i2c0 (pas d'inversion).
void odo_update(void) {
    int32_t raw[ODO_NB];
    if (odo_read(raw) < 0) { odo_bus_err++; return; }
    mutex_enter_blocking(&mx_odo);
    if (!started) {
        for (int i = 0; i < ODO_NB; i++) raw_last[i] = raw[i];
        started = 1;
    } else {
        cumul_seq++;
        __compiler_memory_barrier();
        for (int i = 0; i < ODO_NB; i++) {
            cumul[i] += raw[i] - raw_last[i];   // delta signe : le wrap int32 est gere
            raw_last[i] = raw[i];
        }
        __compiler_memory_barrier();
        cumul_seq++;
    }
    mutex_exit(&mx_odo);
}

// Copie coherente des compteurs cumules (seqlock, comme la consigne moteurs).
void odo_get(int32_t c[ODO_NB]) {
    for (int k = 0; k < 1000; k++) {
        uint32_t s1 = cumul_seq;
        __compiler_memory_barrier();
        for (int i = 0; i < ODO_NB; i++) c[i] = cumul[i];
        __compiler_memory_barrier();
        uint32_t s2 = cumul_seq;
        if (s1 == s2 && !(s1 & 1)) return;
    }
    for (int i = 0; i < ODO_NB; i++) c[i] = cumul[i];
}

void odo_reset(void) {
    mutex_enter_blocking(&mx_odo);
    cumul_seq++;
    __compiler_memory_barrier();
    for (int i = 0; i < ODO_NB; i++) cumul[i] = 0;
    __compiler_memory_barrier();
    cumul_seq++;
    started = 0;   // le prochain odo_update re-synchronise la baseline sans delta
    mutex_exit(&mx_odo);
}

double odo_moy_imp(void) {
    int32_t c[ODO_NB];
    odo_get(c);
    return (c[0] + c[1] + c[2] + c[3]) / 4.0;
}

// moyenne des 4 roues convertie en metres : impulsions/(45*13) * 2*pi*0.034
double odo_dist_m(void) {
    return odo_moy_imp() * ODO_M_PAR_IMP;
}

// "go <m>" : avance/recule de m metres en boucle fernee sur les encodeurs.
// Arret auto quand le parcours atteint -> "go_end <m_atteint>".
// Boucle principale core0 UNIQUEMENT : watchdog + poll nourris a chaque tour.
void odo_do_go(double m) {
    odo_abort = 0;
    odo_update();
    int32_t c0[ODO_NB];
    odo_get(c0);
    double imp0 = (c0[0] + c0[1] + c0[2] + c0[3]) / 4.0;
    int dir = (m >= 0.0) ? 1 : -1;          // m > 0 = avant (move_set vx > 0)
    move_set(dir * 100, 0, 0);
    dernier_move = time_us_32();
    uint32_t t0 = time_us_32();
    double dist = 0.0;
    while (true) {
        watchdog_update();
        cyw43_arch_poll();
        core0_heartbeat++;
        if (odo_abort || !net_any_client()) break;   // "stop" recu ou client perdu (TCP ou BLE)
        odo_update();
        int32_t c[ODO_NB];
        odo_get(c);
        double imp = (c[0] + c[1] + c[2] + c[3]) / 4.0;
        dist = (imp - imp0) * ODO_M_PAR_IMP * ODO_SENS_ENC;
        if (dir > 0 && dist >= m) break;
        if (dir < 0 && dist <= m) break;
        if (dir > 0) {
            // securite mid-move : obstacle devant -> abandon (lecture seule)
            anti_collision_poll();
            if (obstacle_cm() < OBSTACLE_STOP_CM) {
                moteurs_stop();
                dernier_move = time_us_32();
                send_line("err obstacle\n");
                printf("go %.4f : obstacle %.0f cm -> abandon\n", m, obstacle_cm());
                return;
            }
        }
        if ((int32_t)(time_us_32() - t0) > (int32_t)GO_TIMEOUT_US) {
            printf("go %.4f : timeout 30 s (atteint %.4f)\n", m, dist);
            break;
        }
        dernier_move = time_us_32();        // dead-man : un go actif n'est pas un silence
        sleep_ms(MOVE_LOOP_MS);
    }
    moteurs_stop();
    dernier_move = time_us_32();
    char b[64];
    snprintf(b, sizeof b, "go_end %.4f\n", dist);
    send_line(b);
    printf("go %.4f -> go_end %.4f\n", m, dist);
}

// "turn <deg>" : rotation sur place. Arret auto sur la difference de parcours
// roues gauche (0,1) vs droite (2,3) : angle = (dG - dD) / voie (0.16 m) ;
// gyro Z de l'IMU en secours si les encodeurs ne bougent pas.
// -> "turn_end <deg_atteint>"
void odo_do_turn(double deg) {
    odo_abort = 0;
    odo_update();
    int32_t c0[ODO_NB];
    odo_get(c0);
    double g0 = (c0[0] + c0[1]) / 2.0;      // impulsions moyennes cote gauche
    double d0 = (c0[2] + c0[3]) / 2.0;      // cote droit
    int dir = (deg >= 0.0) ? 1 : -1;        // deg > 0 = rotation droite (w > 0)
    move_set(0, 0, dir * 100);
    dernier_move = time_us_32();
    uint32_t t0 = time_us_32(), tprev = t0;
    double ang = 0.0, ang_gyro = 0.0;
    int16_t bias[7]; float sg[7];
    imu_get_bias(bias, sg);
    while (true) {
        watchdog_update();
        cyw43_arch_poll();
        core0_heartbeat++;
        if (odo_abort || !net_any_client()) break;
        uint32_t now = time_us_32();
        float dt = (float)(now - tprev) / 1000000.0f;
        tprev = now;
        odo_update();
        int32_t c[ODO_NB];
        odo_get(c);
        double g = (c[0] + c[1]) / 2.0 - g0;
        double d = (c[2] + c[3]) / 2.0 - d0;
        ang = (g - d) * ODO_M_PAR_IMP * ODO_SENS_ENC / ODO_VOIE_M * (180.0 / M_PI);
        int16_t v[7];
        if (lire_imu(v) == 0) {
            float gz_dps = ((float)v[6] - (float)bias[6]) / 131.0f;   // +-250 dps
            ang_gyro += gz_dps * dt;
        }
        if (fabs(ang) >= fabs(deg) || fabs(ang_gyro) >= fabs(deg)) break;
        if ((int32_t)(now - t0) > (int32_t)TURN_TIMEOUT_US) {
            printf("turn %.1f : timeout 30 s (atteint %.1f)\n", deg, ang);
            break;
        }
        dernier_move = now;
        sleep_ms(MOVE_LOOP_MS);
    }
    moteurs_stop();
    dernier_move = time_us_32();
    double rep = (fabs(ang) > 1e-3) ? ang : ang_gyro;   // gyro Z en secours
    char b[64];
    snprintf(b, sizeof b, "turn_end %.2f\n", rep);
    send_line(b);
    printf("turn %.1f -> turn_end %.2f (gyro %.2f)\n", deg, rep, ang_gyro);
}

// Detection de blocage (stall) : consigne non nulle depuis > 2 s mais encodeurs
// quasi immobiles (|delta| < STALL_SEUIL_IMP par fenetre de 100 ms)
// -> moteurs_stop() + printf + "warn stall\n".
// A appeler dans la boucle principale core0 (throttle interne 100 ms) ; cette
// lecture periodique tient aussi a jour les compteurs pour la commande "odo".
void odo_stall_check(void) {
    static uint32_t last = 0, since = 0;
    static int32_t prev[ODO_NB] = {0, 0, 0, 0};
    uint32_t now = time_us_32();
    if ((int32_t)(now - last) < (int32_t)STALL_PERIOD_US) return;
    last = now;
    int32_t c[ODO_NB];
    get_cons(c);
    odo_update();
    int32_t o[ODO_NB];
    odo_get(o);
    int moved = 0;
    for (int i = 0; i < ODO_NB; i++) {
        int32_t d = o[i] - prev[i];
        if (d < 0) d = -d;
        if (d >= STALL_SEUIL_IMP) moved = 1;
        prev[i] = o[i];
    }
    int cons_on = c[0] || c[1] || c[2] || c[3];
    if (cons_on) {
        if (moved) since = now;             // ca roule -> on repart a zero
        else {
            if (!since) since = now;
            if ((int32_t)(now - since) > (int32_t)STALL_DELAI_US) {
                since = 0;
                odo_stall_count++;
                moteurs_stop();
                printf("STALL: consigne non nulle depuis >2 s, encodeurs immobiles -> STOP\n");
                send_line("warn stall\n");
            }
        }
    } else since = 0;
}
=======
// odo.c â€” odometrie par encodeurs + deplacements en boucle fermee + stall.
//
// Encodeurs : driver Yahboom @0x26 (I2C0 GP4/GP5), registres 0x20+i (i=0..3),
// 4 octets int32 big-endian par roue, lus via motors_i2c_read(0x26, 0x20+i, b, 4).
// CALIBRAGE.md 5e : 45x13 = 585 impulsions/tour, roue 68 mm.
//
// Les compteurs internes (int32 signes) sont CUMULES depuis le boot par delta
// signe contre la lecture brute precedente (robuste au wrap int32 du STM32) ;
// odo_reset() les remet a zero.
//
// Deplacements en boucle fermee (TCP "go <m>" / "turn <deg>") : traites dans la
// boucle principale core0 via req_go/req_turn (comme req_dist/req_bias_cal) :
// AUCUN traitement long dans un callback lwIP ; watchdog + cyw43_arch_poll()
// nourris a chaque iteration de la boucle fermee.
//
// Securite : "go" vers l'avant est refuse si obstacle_cm() < OBSTACLE_STOP_CM
// (LECTURE SEULE de obstacle_cm() ; le code anti-collision n'est pas modifie).
#include "config.h"
#include "odo.h"
#include "motors.h"
#include "sensors.h"
#include "net.h"
#include "pico/mutex.h"

#define STALL_PERIOD_US  100000u     // periode de la detection de stall (100 ms)
#define STALL_DELAI_US   2000000u    // consigne non nulle depuis > 2 s
#define STALL_SEUIL_IMP  2           // |delta| < 2 imp / 100 ms = roues immobiles
#define GO_TIMEOUT_US    30000000u   // duree max d'un go (30 s, securite)
#define TURN_TIMEOUT_US  30000000u   // duree max d'un turn (30 s, securite)
#define MOVE_LOOP_MS     20          // periode de la boucle fermee (50 Hz)

static mutex_t mx_odo;
static int32_t raw_last[ODO_NB] = {0, 0, 0, 0};
static int32_t cumul[ODO_NB] = {0, 0, 0, 0};
static volatile uint32_t cumul_seq = 0;
static int started = 0;

volatile int odo_stall_count = 0;
volatile int odo_abort = 0;
volatile int odo_bus_err = 0;

void odo_init(void) {
    mutex_init(&mx_odo);
    for (int i = 0; i < ODO_NB; i++) { cumul[i] = 0; raw_last[i] = 0; }
    started = 0;
    cumul_seq = 0;
}

// Lecture brute des 4 compteurs du driver : reg 0x20+i, int32 big-endian signe.
int odo_read(int32_t raw[ODO_NB]) {
    uint8_t b[4];
    for (int i = 0; i < ODO_NB; i++) {
        if (motors_i2c_read(ODO_ADR, (uint8_t)(ODO_REG_BASE + i), b, 4) < 0) return -1;
        raw[i] = (int32_t)(((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
                           ((uint32_t)b[2] << 8) | (uint32_t)b[3]);
    }
    return 0;
}

// Lit les encodeurs et cumule les deltas signes dans les compteurs internes.
// Appelable depuis core0 (boucle principale) ET core1 (anti-patinage 100 Hz) :
// mutex dedie, ordre de locks toujours mx_odo -> mx_i2c0 (pas d'inversion).
void odo_update(void) {
    int32_t raw[ODO_NB];
    if (odo_read(raw) < 0) { odo_bus_err++; return; }
    mutex_enter_blocking(&mx_odo);
    if (!started) {
        for (int i = 0; i < ODO_NB; i++) raw_last[i] = raw[i];
        started = 1;
    } else {
        cumul_seq++;
        __compiler_memory_barrier();
        for (int i = 0; i < ODO_NB; i++) {
            cumul[i] += raw[i] - raw_last[i];   // delta signe : le wrap int32 est gere
            raw_last[i] = raw[i];
        }
        __compiler_memory_barrier();
        cumul_seq++;
    }
    mutex_exit(&mx_odo);
}

// Copie coherente des compteurs cumules (seqlock, comme la consigne moteurs).
void odo_get(int32_t c[ODO_NB]) {
    for (int k = 0; k < 1000; k++) {
        uint32_t s1 = cumul_seq;
        __compiler_memory_barrier();
        for (int i = 0; i < ODO_NB; i++) c[i] = cumul[i];
        __compiler_memory_barrier();
        uint32_t s2 = cumul_seq;
        if (s1 == s2 && !(s1 & 1)) return;
    }
    for (int i = 0; i < ODO_NB; i++) c[i] = cumul[i];
}

void odo_reset(void) {
    mutex_enter_blocking(&mx_odo);
    cumul_seq++;
    __compiler_memory_barrier();
    for (int i = 0; i < ODO_NB; i++) cumul[i] = 0;
    __compiler_memory_barrier();
    cumul_seq++;
    started = 0;   // le prochain odo_update re-synchronise la baseline sans delta
    mutex_exit(&mx_odo);
}

double odo_moy_imp(void) {
    int32_t c[ODO_NB];
    odo_get(c);
    return (c[0] + c[1] + c[2] + c[3]) / 4.0;
}

// moyenne des 4 roues convertie en metres : impulsions/(45*13) * 2*pi*0.034
double odo_dist_m(void) {
    return odo_moy_imp() * ODO_M_PAR_IMP;
}

// "go <m>" : avance/recule de m metres en boucle fernee sur les encodeurs.
// Arret auto quand le parcours atteint -> "go_end <m_atteint>".
// Boucle principale core0 UNIQUEMENT : watchdog + poll nourris a chaque tour.
void odo_do_go(double m) {
    odo_abort = 0;
    odo_update();
    int32_t c0[ODO_NB];
    odo_get(c0);
    double imp0 = (c0[0] + c0[1] + c0[2] + c0[3]) / 4.0;
    int dir = (m >= 0.0) ? 1 : -1;          // m > 0 = avant (move_set vx > 0)
    move_set(dir * 100, 0, 0);
    dernier_move = time_us_32();
    uint32_t t0 = time_us_32();
    double dist = 0.0;
    while (true) {
        watchdog_update();
        cyw43_arch_poll();
        core0_heartbeat++;
        if (odo_abort || !net_any_client()) break;   // "stop" recu ou client perdu (TCP ou BLE)
        odo_update();
        int32_t c[ODO_NB];
        odo_get(c);
        double imp = (c[0] + c[1] + c[2] + c[3]) / 4.0;
        dist = (imp - imp0) * ODO_M_PAR_IMP * ODO_SENS_ENC;
        if (dir > 0 && dist >= m) break;
        if (dir < 0 && dist <= m) break;
        if (dir > 0) {
            // securite mid-move : obstacle devant -> abandon (lecture seule)
            anti_collision_poll();
            if (obstacle_cm() < OBSTACLE_STOP_CM) {
                moteurs_stop();
                dernier_move = time_us_32();
                send_line("err obstacle\n");
                printf("go %.4f : obstacle %.0f cm -> abandon\n", m, obstacle_cm());
                return;
            }
        }
        if ((int32_t)(time_us_32() - t0) > (int32_t)GO_TIMEOUT_US) {
            printf("go %.4f : timeout 30 s (atteint %.4f)\n", m, dist);
            break;
        }
        dernier_move = time_us_32();        // dead-man : un go actif n'est pas un silence
        sleep_ms(MOVE_LOOP_MS);
    }
    moteurs_stop();
    dernier_move = time_us_32();
    char b[64];
    snprintf(b, sizeof b, "go_end %.4f\n", dist);
    send_line(b);
    printf("go %.4f -> go_end %.4f\n", m, dist);
}

// "turn <deg>" : rotation sur place. Arret auto sur la difference de parcours
// roues gauche (0,1) vs droite (2,3) : angle = (dG - dD) / voie (0.16 m) ;
// gyro Z de l'IMU en secours si les encodeurs ne bougent pas.
// -> "turn_end <deg_atteint>"
void odo_do_turn(double deg) {
    odo_abort = 0;
    odo_update();
    int32_t c0[ODO_NB];
    odo_get(c0);
    double g0 = (c0[0] + c0[1]) / 2.0;      // impulsions moyennes cote gauche
    double d0 = (c0[2] + c0[3]) / 2.0;      // cote droit
    int dir = (deg >= 0.0) ? 1 : -1;        // deg > 0 = rotation droite (w > 0)
    move_set(0, 0, dir * 100);
    dernier_move = time_us_32();
    uint32_t t0 = time_us_32(), tprev = t0;
    double ang = 0.0, ang_gyro = 0.0;
    int16_t bias[7]; float sg[7];
    imu_get_bias(bias, sg);
    while (true) {
        watchdog_update();
        cyw43_arch_poll();
        core0_heartbeat++;
        if (odo_abort || !net_any_client()) break;
        uint32_t now = time_us_32();
        float dt = (float)(now - tprev) / 1000000.0f;
        tprev = now;
        odo_update();
        int32_t c[ODO_NB];
        odo_get(c);
        double g = (c[0] + c[1]) / 2.0 - g0;
        double d = (c[2] + c[3]) / 2.0 - d0;
        ang = (g - d) * ODO_M_PAR_IMP * ODO_SENS_ENC / ODO_VOIE_M * (180.0 / M_PI);
        int16_t v[7];
        if (lire_imu(v) == 0) {
            float gz_dps = ((float)v[6] - (float)bias[6]) / 131.0f;   // +-250 dps
            ang_gyro += gz_dps * dt;
        }
        if (fabs(ang) >= fabs(deg) || fabs(ang_gyro) >= fabs(deg)) break;
        if ((int32_t)(now - t0) > (int32_t)TURN_TIMEOUT_US) {
            printf("turn %.1f : timeout 30 s (atteint %.1f)\n", deg, ang);
            break;
        }
        dernier_move = now;
        sleep_ms(MOVE_LOOP_MS);
    }
    moteurs_stop();
    dernier_move = time_us_32();
    double rep = (fabs(ang) > 1e-3) ? ang : ang_gyro;   // gyro Z en secours
    char b[64];
    snprintf(b, sizeof b, "turn_end %.2f\n", rep);
    send_line(b);
    printf("turn %.1f -> turn_end %.2f (gyro %.2f)\n", deg, rep, ang_gyro);
}

// Detection de blocage (stall) : consigne non nulle depuis > 2 s mais encodeurs
// quasi immobiles (|delta| < STALL_SEUIL_IMP par fenetre de 100 ms)
// -> moteurs_stop() + printf + "warn stall\n".
// A appeler dans la boucle principale core0 (throttle interne 100 ms) ; cette
// lecture periodique tient aussi a jour les compteurs pour la commande "odo".
void odo_stall_check(void) {
    static uint32_t last = 0, since = 0;
    static int32_t prev[ODO_NB] = {0, 0, 0, 0};
    uint32_t now = time_us_32();
    if ((int32_t)(now - last) < (int32_t)STALL_PERIOD_US) return;
    last = now;
    int32_t c[ODO_NB];
    get_cons(c);
    odo_update();
    int32_t o[ODO_NB];
    odo_get(o);
    int moved = 0;
    for (int i = 0; i < ODO_NB; i++) {
        int32_t d = o[i] - prev[i];
        if (d < 0) d = -d;
        if (d >= STALL_SEUIL_IMP) moved = 1;
        prev[i] = o[i];
    }
    int cons_on = c[0] || c[1] || c[2] || c[3];
    if (cons_on) {
        if (moved) since = now;             // ca roule -> on repart a zero
        else {
            if (!since) since = now;
            if ((int32_t)(now - since) > (int32_t)STALL_DELAI_US) {
                since = 0;
                odo_stall_count++;
                moteurs_stop();
                printf("STALL: consigne non nulle depuis >2 s, encodeurs immobiles -> STOP\n");
                send_line("warn stall\n");
            }
        }
    } else since = 0;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
