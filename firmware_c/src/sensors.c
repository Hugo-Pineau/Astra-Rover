<<<<<<< HEAD
// sensors.c â€” IMU MPU-6050 (I2C1 @0x68), ultrason SRF05 (GP16/GP17), servo SG90 (GP22).
#include "config.h"
#include "sensors.h"
#include "net.h"       // send_line (reponses du scan)
#include "led.h"

// ----------------------------- ultrason SRF05 --------------------------------
float lire_distance_cm(void) {
    gpio_put(PIN_TRIG, 0);
    sleep_us(2);
    gpio_put(PIN_TRIG, 1);
    sleep_us(10);
    gpio_put(PIN_TRIG, 0);
    // PAS de cyw43_arch_poll() ici : lire_distance_cm peut etre appelee depuis
    // un callback lwIP (re-entrant = bus error 0x1ca0). En contexte boucle
    // principale (scan_step, req_dist), l'appelant pompe le poll lui-meme.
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

// ----------------------------- servo SG90 (GP22) ------------------------------
void servo_angle(float a) {
    if (a < 0) a = 0; if (a > 180) a = 180;
    // wrap=20000, clkdiv=125 -> 1 tick = 1 us, periode 20 ms.
    // SG90 : impulsion 500 us (0 deg) .. 2500 us (180 deg) -> niveau en ticks = us.
    uint16_t niveau = (uint16_t)(500.0f + (a / 180.0f) * 2000.0f);
    pwm_set_gpio_level(PIN_SERVO, niveau);
}

// ----------------------------- IMU MPU-6050 (I2C1) -----------------------------
int imu_init(void) {
    uint8_t id = 0;
    uint8_t reg = 0x75;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, &reg, 1, true, 2000) < 0) return -1;
    if (i2c_read_timeout_us(I2C_IMU, ADR_IMU, &id, 1, false, 2000) < 0) return -1;
    if (id != 0x68) { printf("IMU WHO_AM_I=0x%02x (attendu 0x68)\n", id); return -1; }
    uint8_t cfg[2];
    // PWR_MGMT_1 = 0x01 : horloge PLL gyro X (scale factor stable, vs osc interne 8 MHz)
    cfg[0] = 0x6B; cfg[1] = 0x01;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // GYRO_CONFIG = 0x00 : +-250 dps -> 131 LSB/(deg/s), explicite
    cfg[0] = 0x18; cfg[1] = 0x00;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // ACCEL_CONFIG : AFS_SEL=2 -> +-8 g, 4096 LSB/g
    cfg[0] = 0x1C; cfg[1] = 0x10;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // SMPLRT_DIV = 49 : avec DLPF actif, ODR = 1 kHz/(1+49) = 20 Hz (synchrone flux tl)
    cfg[0] = 0x19; cfg[1] = 49;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // CONFIG = 0x06 : DLPF 5 Hz. A fs=20 Hz (Nyquist 10 Hz), l'ancien 0x03 (44 Hz)
    // laissait passer les vibrations moteur 10..44 Hz, repliees en faux signal BF.
    cfg[0] = 0x1A; cfg[1] = 0x06;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // lecture de controle : un write qui echoue silencieusement est vu au boot
    uint8_t rb = 0;
    reg = 0x1A;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, &reg, 1, true, 2000) < 0) return -1;
    if (i2c_read_timeout_us(I2C_IMU, ADR_IMU, &rb, 1, false, 2000) < 0) return -1;
    if (rb != 0x06) { printf("IMU CONFIG readback=0x%02x (attendu 0x06)\n", rb); return -1; }
    return 0;
}

int lire_imu(int16_t v[7]) {
    uint8_t reg = 0x3B;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, &reg, 1, true, 1000) < 0) return -1;
    uint8_t d[14];
    if (i2c_read_timeout_us(I2C_IMU, ADR_IMU, d, 14, false, 2000) < 0) return -1;
    for (int i = 0; i < 7; i++) v[i] = (int16_t)((d[2*i] << 8) | d[2*i+1]);
    return 0;
}

// ----------------------------- biais IMU (calibration au repos) -----------------
// Le biais gyro est la cause n1 de derive de cap (ZRO usine +-20 dps, derive thermique
// 0.01..0.06 dps/C). Commande "bias" : 200 echantillons a 20 Hz (10 s), rover IMMOBILE.
static int16_t imu_bias[7] = {0, 0, 0, 0, 0, 0, 0};   // LSB ; 0 tant que non calibre
static float   imu_bias_sigma[7] = {0};
static int     bias_calibrated = 0;
volatile int   req_bias_cal = 0;   // positionne dans le callback TCP, traite dans la boucle principale

int  imu_bias_is_calibrated(void) { return bias_calibrated; }
void imu_get_bias(int16_t b[7], float s[7]) {
    for (int i = 0; i < 7; i++) { b[i] = imu_bias[i]; s[i] = imu_bias_sigma[i]; }
}

float imu_temp_c(int16_t traw) { return traw / 340.0f + 36.53f; }

// Lecture corrigee du biais gyro (utilisee par la telemetrie "tl").
// Les axes ACCEL (0,1,2) restent BRUTS : az = ~4096 LSB (1 g) au repos, la gravite
// n'est PAS un biais â€” le PC (CollisionDetector, detection |â€–aâ€–~g|) en a besoin.
int lire_imu_corrige(int16_t v[7]) {
    if (lire_imu(v) != 0) return -1;
    for (int i = 4; i < 7; i++) v[i] -= imu_bias[i];   // gx gy gz (v[3]=temp et accel 0..2 restent bruts)
    return 0;
}

// A appeler dans la boucle principale (PAS un callback lwIP) : ~10 s avec poll/watchdog.
// Remplit "out" avec la ligne "bias ...". Retourne 0 si calibre, -1 si sigma trop grand
// (rover en mouvement -> biais non fiable, on garde l'ancien).
int imu_bias_calibrate(char *out, size_t outn) {
    const int N = 200;
    double sum[7] = {0}, sum2[7] = {0};
    int n = 0;
    int16_t v[7];
    for (int k = 0; k < N + 60 && n < N; k++) {
        watchdog_update();
        for (int i = 0; i < 5; i++) { cyw43_arch_poll(); sleep_ms(10); }   // 50 ms
        if (lire_imu(v) != 0) continue;
        if (n >= 20) {   // rejet des pics EMI a > 4 sigma (apres amorcage sur 20 ech.)
            int bad = 0;
            for (int i = 0; i < 7; i++) {
                double m = sum[i] / n;
                double sd = sqrt(sum2[i] / n - m * m);
                if (sd > 1e-9 && fabs((double)v[i] - m) > 4.0 * sd) bad = 1;
            }
            if (bad) continue;
        }
        for (int i = 0; i < 7; i++) { sum[i] += v[i]; sum2[i] += (double)v[i] * v[i]; }
        n++;
    }
    for (int i = 0; i < 7; i++) {
        double m = sum[i] / n;
        imu_bias[i] = (int16_t)(m >= 0 ? m + 0.5 : m - 0.5);
        imu_bias_sigma[i] = (float)sqrt(sum2[i] / n - m * m);
    }
    // gyro > 0.5 dps RMS pendant la "calibration" = rover pas a l'arret : on garde l'ancien biais
    int ok = imu_bias_sigma[6] < 131.0f * 0.5f;
    if (ok) bias_calibrated = 1;
    int16_t vt[7];
    float tc = (lire_imu(vt) == 0) ? imu_temp_c(vt[3]) : -999.0f;
    snprintf(out, outn,
             "bias %d %d %d %d %d %d %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %s\n",
             imu_bias[3], imu_bias[4], imu_bias[5],
             imu_bias[0], imu_bias[1], imu_bias[2],
             imu_bias_sigma[3], imu_bias_sigma[4], imu_bias_sigma[5],
             imu_bias_sigma[0], imu_bias_sigma[1], imu_bias_sigma[2],
             imu_bias_sigma[6], tc, ok ? "ok" : "move");
    printf("bias cal n=%d gz=%d (%.3f dps) sg=%.1f T=%.1f %s\n", n, imu_bias[5],
           imu_bias[5] / 131.0, imu_bias_sigma[6], tc, ok ? "ok" : "MOVE");
    return ok ? 0 : -1;
}

// ----------------------------- init materiel capteurs --------------------------
void sensors_hw_init(void) {
    // I2C IMU
    i2c_init(I2C_IMU, 400000);
    gpio_set_function(PIN_SDA_IMU, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL_IMU, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA_IMU); gpio_pull_up(PIN_SCL_IMU);

    // servo PWM 50 Hz
    gpio_set_function(PIN_SERVO, GPIO_FUNC_PWM);
    uint sl = pwm_gpio_to_slice_num(PIN_SERVO);
    pwm_set_clkdiv(sl, 125.0f);            // 125 MHz / 125 = 1 MHz -> 20000 ticks = 20 ms
    pwm_set_wrap(sl, 20000);
    pwm_set_enabled(sl, true);
    servo_angle(90);

    // ultrason
    gpio_init(PIN_TRIG); gpio_set_dir(PIN_TRIG, GPIO_OUT); gpio_put(PIN_TRIG, 0);
    gpio_init(PIN_ECHO); gpio_set_dir(PIN_ECHO, GPIO_IN); gpio_pull_down(PIN_ECHO);

    // IMU wake-up (sortie sleep)
    i2c_write_timeout_us(I2C_IMU, ADR_IMU, (uint8_t[]){0x6B, 0}, 2, false, 1000);
}

// ----------------------------- scan (servo + ultrason) -------------------------
static int scan_on = 0;
static int scan_oneshot = 0;
static int scan_angle = 0, scan_dir = 1;
static uint32_t scan_dernier = 0;

void scan_start_oneshot(void)  { scan_on = 1; scan_oneshot = 1; scan_angle = 0; scan_dir = 1; scan_dernier = 0; send_line("scan_begin\n"); }
void scan_start_continu(void)  { scan_on = 1; scan_oneshot = 0; scan_angle = 0; scan_dir = 1; scan_dernier = 0; send_line("scan_begin\n"); }
void scan_stop_all(void)       { scan_on = 0; scan_oneshot = 0; servo_angle(90); send_line("scan_end\n"); }
void scan_stop_all_silent(void){ scan_on = 0; scan_oneshot = 0; servo_angle(90); }

// ----------------------------- scan des pins (trouver le SRF05) -----------------
// Pins reserves (ne pas toucher) : I2C0 (4,5), I2C1 (6,7), servo PWM (22),
// CYW43 (23,24,25,29). Pour chaque TRIG candidat : impulsion 10 us, scrute tous
// les autres GPIO en entree pull-down, mesure les largeurs d'impulsion echo.
void sensors_pinscan(void) {
    // seules les pins CYW43 sont exclues (23,24,25,29 : toucher = reset WiFi)
    static const int skip[] = {23, 24, 25, 29};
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
                        if (p > 150) { send_line(buf); p = snprintf(buf, sizeof buf, "pinscan:"); }
                    }
                }
            }
        }
        gpio_init(trig); gpio_set_dir(trig, GPIO_IN); gpio_pull_down(trig);
        watchdog_update();
        cyw43_arch_poll();
    }
    p += snprintf(buf + p, sizeof buf - p, "\n");
    send_line(buf);
    // restaure les broches utilisees (TRIG/ECHO/servo) apres le scan
    gpio_set_function(PIN_SERVO, GPIO_FUNC_PWM);
    gpio_init(PIN_TRIG); gpio_set_dir(PIN_TRIG, GPIO_OUT); gpio_put(PIN_TRIG, 0);
    gpio_init(PIN_ECHO); gpio_set_dir(PIN_ECHO, GPIO_IN); gpio_pull_down(PIN_ECHO);
}

// ----------------------------- anti-collision ----------------------------------
// Mesure periodique de la distance AVANT (servo 90 deg) ; ne tourne pas pendant
// un scan (le scan balaie deja). obstacle_cm() = -1 si pas de mesure (echo KO).
static float obstacle = -1.0f;
static uint32_t last_ac = 0;

void anti_collision_set_cm(float d) { obstacle = d; }
float obstacle_cm(void) { return obstacle; }

void anti_collision_poll(void) {
    if (scan_on) return;   // un scan en cours utilise deja le servo
    uint32_t now = time_us_32();
    if ((int32_t)(now - last_ac) < AC_POLL_MS * 1000) return;
    last_ac = now;
    servo_angle(90);   // ultrason face a l'avant
    for (int i = 0; i < 3; i++) { cyw43_arch_poll(); sleep_ms(10); }   // stabilisation servo
    obstacle = lire_distance_cm();
}

// Filtre une commande move selon l'obstacle :
//  - d < HARD  -> bloque tout (retourne 0)
//  - composante avant (vx > 0) et d < STOP -> annule vx (bloque si plus rien)
//  - STOP < d < SLOW et vx > 0 -> ralentissement lineaire f = (d-STOP)/(SLOW-STOP)
int collision_gate_move(int *vx, int *vy, int *w) {
    float d = obstacle_cm();
    if (d < 0) return 1;                          // pas de mesure -> autorise
    if (d < OBSTACLE_HARD_CM) return 0;           // trop proche -> bloque tout
    if (*vx > 0) {
        if (d < OBSTACLE_STOP_CM) {
            *vx = 0;
            if (*vy == 0 && *w == 0) return 0;   // plus que de l'avant -> bloque
        } else if (d < OBSTACLE_SLOW_CM) {
            float f = (d - OBSTACLE_STOP_CM) / (OBSTACLE_SLOW_CM - OBSTACLE_STOP_CM);
            *vx = (int)(*vx * f); *vy = (int)(*vy * f); *w = (int)(*w * f);
        }
    }
    return 1;
}

void scan_step(void) {
    if (!scan_on) return;
    uint32_t now = time_us_32();
    if ((int32_t)(now - scan_dernier) < 150000) return;
    scan_dernier = now;
    servo_angle((float)scan_angle);
    for (int k = 0; k < 7; k++) {       // ~70 ms : le SG90 met ~60 ms pour 10 deg,
        cyw43_arch_poll();              // mais on pompe le poll entre-temps
        sleep_ms(10);                   // (sinon ~130 ms sans poll -> bus error 0x1ca0)
    }
    float d = lire_distance_cm();
    char line[64];
    if (d < 0) snprintf(line, sizeof line, "pt %d None\n", scan_angle);
    else       snprintf(line, sizeof line, "pt %d %ld\n", scan_angle, (long)(d + 0.5f));
    send_line(line);
    scan_angle += 10 * scan_dir;
    if (scan_angle >= 180 || scan_angle <= 0) {
        send_line("scan_end\n");
        if (scan_oneshot) { scan_on = 0; scan_oneshot = 0; servo_angle(90); }
        else scan_dir = -scan_dir;      // mode continu : rebond 180 <-> 0
    }
}
=======
// sensors.c â€” IMU MPU-6050 (I2C1 @0x68), ultrason SRF05 (GP16/GP17), servo SG90 (GP22).
#include "config.h"
#include "sensors.h"
#include "net.h"       // send_line (reponses du scan)
#include "led.h"

// ----------------------------- ultrason SRF05 --------------------------------
float lire_distance_cm(void) {
    gpio_put(PIN_TRIG, 0);
    sleep_us(2);
    gpio_put(PIN_TRIG, 1);
    sleep_us(10);
    gpio_put(PIN_TRIG, 0);
    // PAS de cyw43_arch_poll() ici : lire_distance_cm peut etre appelee depuis
    // un callback lwIP (re-entrant = bus error 0x1ca0). En contexte boucle
    // principale (scan_step, req_dist), l'appelant pompe le poll lui-meme.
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

// ----------------------------- servo SG90 (GP22) ------------------------------
void servo_angle(float a) {
    if (a < 0) a = 0; if (a > 180) a = 180;
    // wrap=20000, clkdiv=125 -> 1 tick = 1 us, periode 20 ms.
    // SG90 : impulsion 500 us (0 deg) .. 2500 us (180 deg) -> niveau en ticks = us.
    uint16_t niveau = (uint16_t)(500.0f + (a / 180.0f) * 2000.0f);
    pwm_set_gpio_level(PIN_SERVO, niveau);
}

// ----------------------------- IMU MPU-6050 (I2C1) -----------------------------
int imu_init(void) {
    uint8_t id = 0;
    uint8_t reg = 0x75;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, &reg, 1, true, 2000) < 0) return -1;
    if (i2c_read_timeout_us(I2C_IMU, ADR_IMU, &id, 1, false, 2000) < 0) return -1;
    if (id != 0x68) { printf("IMU WHO_AM_I=0x%02x (attendu 0x68)\n", id); return -1; }
    uint8_t cfg[2];
    // PWR_MGMT_1 = 0x01 : horloge PLL gyro X (scale factor stable, vs osc interne 8 MHz)
    cfg[0] = 0x6B; cfg[1] = 0x01;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // GYRO_CONFIG = 0x00 : +-250 dps -> 131 LSB/(deg/s), explicite
    cfg[0] = 0x18; cfg[1] = 0x00;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // ACCEL_CONFIG : AFS_SEL=2 -> +-8 g, 4096 LSB/g
    cfg[0] = 0x1C; cfg[1] = 0x10;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // SMPLRT_DIV = 49 : avec DLPF actif, ODR = 1 kHz/(1+49) = 20 Hz (synchrone flux tl)
    cfg[0] = 0x19; cfg[1] = 49;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // CONFIG = 0x06 : DLPF 5 Hz. A fs=20 Hz (Nyquist 10 Hz), l'ancien 0x03 (44 Hz)
    // laissait passer les vibrations moteur 10..44 Hz, repliees en faux signal BF.
    cfg[0] = 0x1A; cfg[1] = 0x06;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, cfg, 2, false, 2000) < 0) return -1;
    // lecture de controle : un write qui echoue silencieusement est vu au boot
    uint8_t rb = 0;
    reg = 0x1A;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, &reg, 1, true, 2000) < 0) return -1;
    if (i2c_read_timeout_us(I2C_IMU, ADR_IMU, &rb, 1, false, 2000) < 0) return -1;
    if (rb != 0x06) { printf("IMU CONFIG readback=0x%02x (attendu 0x06)\n", rb); return -1; }
    return 0;
}

int lire_imu(int16_t v[7]) {
    uint8_t reg = 0x3B;
    if (i2c_write_timeout_us(I2C_IMU, ADR_IMU, &reg, 1, true, 1000) < 0) return -1;
    uint8_t d[14];
    if (i2c_read_timeout_us(I2C_IMU, ADR_IMU, d, 14, false, 2000) < 0) return -1;
    for (int i = 0; i < 7; i++) v[i] = (int16_t)((d[2*i] << 8) | d[2*i+1]);
    return 0;
}

// ----------------------------- biais IMU (calibration au repos) -----------------
// Le biais gyro est la cause n1 de derive de cap (ZRO usine +-20 dps, derive thermique
// 0.01..0.06 dps/C). Commande "bias" : 200 echantillons a 20 Hz (10 s), rover IMMOBILE.
static int16_t imu_bias[7] = {0, 0, 0, 0, 0, 0, 0};   // LSB ; 0 tant que non calibre
static float   imu_bias_sigma[7] = {0};
static int     bias_calibrated = 0;
volatile int   req_bias_cal = 0;   // positionne dans le callback TCP, traite dans la boucle principale

int  imu_bias_is_calibrated(void) { return bias_calibrated; }
void imu_get_bias(int16_t b[7], float s[7]) {
    for (int i = 0; i < 7; i++) { b[i] = imu_bias[i]; s[i] = imu_bias_sigma[i]; }
}

float imu_temp_c(int16_t traw) { return traw / 340.0f + 36.53f; }

// Lecture corrigee du biais gyro (utilisee par la telemetrie "tl").
// Les axes ACCEL (0,1,2) restent BRUTS : az = ~4096 LSB (1 g) au repos, la gravite
// n'est PAS un biais â€” le PC (CollisionDetector, detection |â€–aâ€–~g|) en a besoin.
int lire_imu_corrige(int16_t v[7]) {
    if (lire_imu(v) != 0) return -1;
    for (int i = 4; i < 7; i++) v[i] -= imu_bias[i];   // gx gy gz (v[3]=temp et accel 0..2 restent bruts)
    return 0;
}

// A appeler dans la boucle principale (PAS un callback lwIP) : ~10 s avec poll/watchdog.
// Remplit "out" avec la ligne "bias ...". Retourne 0 si calibre, -1 si sigma trop grand
// (rover en mouvement -> biais non fiable, on garde l'ancien).
int imu_bias_calibrate(char *out, size_t outn) {
    const int N = 200;
    double sum[7] = {0}, sum2[7] = {0};
    int n = 0;
    int16_t v[7];
    for (int k = 0; k < N + 60 && n < N; k++) {
        watchdog_update();
        for (int i = 0; i < 5; i++) { cyw43_arch_poll(); sleep_ms(10); }   // 50 ms
        if (lire_imu(v) != 0) continue;
        if (n >= 20) {   // rejet des pics EMI a > 4 sigma (apres amorcage sur 20 ech.)
            int bad = 0;
            for (int i = 0; i < 7; i++) {
                double m = sum[i] / n;
                double sd = sqrt(sum2[i] / n - m * m);
                if (sd > 1e-9 && fabs((double)v[i] - m) > 4.0 * sd) bad = 1;
            }
            if (bad) continue;
        }
        for (int i = 0; i < 7; i++) { sum[i] += v[i]; sum2[i] += (double)v[i] * v[i]; }
        n++;
    }
    for (int i = 0; i < 7; i++) {
        double m = sum[i] / n;
        imu_bias[i] = (int16_t)(m >= 0 ? m + 0.5 : m - 0.5);
        imu_bias_sigma[i] = (float)sqrt(sum2[i] / n - m * m);
    }
    // gyro > 0.5 dps RMS pendant la "calibration" = rover pas a l'arret : on garde l'ancien biais
    int ok = imu_bias_sigma[6] < 131.0f * 0.5f;
    if (ok) bias_calibrated = 1;
    int16_t vt[7];
    float tc = (lire_imu(vt) == 0) ? imu_temp_c(vt[3]) : -999.0f;
    snprintf(out, outn,
             "bias %d %d %d %d %d %d %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %s\n",
             imu_bias[3], imu_bias[4], imu_bias[5],
             imu_bias[0], imu_bias[1], imu_bias[2],
             imu_bias_sigma[3], imu_bias_sigma[4], imu_bias_sigma[5],
             imu_bias_sigma[0], imu_bias_sigma[1], imu_bias_sigma[2],
             imu_bias_sigma[6], tc, ok ? "ok" : "move");
    printf("bias cal n=%d gz=%d (%.3f dps) sg=%.1f T=%.1f %s\n", n, imu_bias[5],
           imu_bias[5] / 131.0, imu_bias_sigma[6], tc, ok ? "ok" : "MOVE");
    return ok ? 0 : -1;
}

// ----------------------------- init materiel capteurs --------------------------
void sensors_hw_init(void) {
    // I2C IMU
    i2c_init(I2C_IMU, 400000);
    gpio_set_function(PIN_SDA_IMU, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL_IMU, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA_IMU); gpio_pull_up(PIN_SCL_IMU);

    // servo PWM 50 Hz
    gpio_set_function(PIN_SERVO, GPIO_FUNC_PWM);
    uint sl = pwm_gpio_to_slice_num(PIN_SERVO);
    pwm_set_clkdiv(sl, 125.0f);            // 125 MHz / 125 = 1 MHz -> 20000 ticks = 20 ms
    pwm_set_wrap(sl, 20000);
    pwm_set_enabled(sl, true);
    servo_angle(90);

    // ultrason
    gpio_init(PIN_TRIG); gpio_set_dir(PIN_TRIG, GPIO_OUT); gpio_put(PIN_TRIG, 0);
    gpio_init(PIN_ECHO); gpio_set_dir(PIN_ECHO, GPIO_IN); gpio_pull_down(PIN_ECHO);

    // IMU wake-up (sortie sleep)
    i2c_write_timeout_us(I2C_IMU, ADR_IMU, (uint8_t[]){0x6B, 0}, 2, false, 1000);
}

// ----------------------------- scan (servo + ultrason) -------------------------
static int scan_on = 0;
static int scan_oneshot = 0;
static int scan_angle = 0, scan_dir = 1;
static uint32_t scan_dernier = 0;

void scan_start_oneshot(void)  { scan_on = 1; scan_oneshot = 1; scan_angle = 0; scan_dir = 1; scan_dernier = 0; send_line("scan_begin\n"); }
void scan_start_continu(void)  { scan_on = 1; scan_oneshot = 0; scan_angle = 0; scan_dir = 1; scan_dernier = 0; send_line("scan_begin\n"); }
void scan_stop_all(void)       { scan_on = 0; scan_oneshot = 0; servo_angle(90); send_line("scan_end\n"); }
void scan_stop_all_silent(void){ scan_on = 0; scan_oneshot = 0; servo_angle(90); }

// ----------------------------- scan des pins (trouver le SRF05) -----------------
// Pins reserves (ne pas toucher) : I2C0 (4,5), I2C1 (6,7), servo PWM (22),
// CYW43 (23,24,25,29). Pour chaque TRIG candidat : impulsion 10 us, scrute tous
// les autres GPIO en entree pull-down, mesure les largeurs d'impulsion echo.
void sensors_pinscan(void) {
    // seules les pins CYW43 sont exclues (23,24,25,29 : toucher = reset WiFi)
    static const int skip[] = {23, 24, 25, 29};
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
                        if (p > 150) { send_line(buf); p = snprintf(buf, sizeof buf, "pinscan:"); }
                    }
                }
            }
        }
        gpio_init(trig); gpio_set_dir(trig, GPIO_IN); gpio_pull_down(trig);
        watchdog_update();
        cyw43_arch_poll();
    }
    p += snprintf(buf + p, sizeof buf - p, "\n");
    send_line(buf);
    // restaure les broches utilisees (TRIG/ECHO/servo) apres le scan
    gpio_set_function(PIN_SERVO, GPIO_FUNC_PWM);
    gpio_init(PIN_TRIG); gpio_set_dir(PIN_TRIG, GPIO_OUT); gpio_put(PIN_TRIG, 0);
    gpio_init(PIN_ECHO); gpio_set_dir(PIN_ECHO, GPIO_IN); gpio_pull_down(PIN_ECHO);
}

// ----------------------------- anti-collision ----------------------------------
// Mesure periodique de la distance AVANT (servo 90 deg) ; ne tourne pas pendant
// un scan (le scan balaie deja). obstacle_cm() = -1 si pas de mesure (echo KO).
static float obstacle = -1.0f;
static uint32_t last_ac = 0;

void anti_collision_set_cm(float d) { obstacle = d; }
float obstacle_cm(void) { return obstacle; }

void anti_collision_poll(void) {
    if (scan_on) return;   // un scan en cours utilise deja le servo
    uint32_t now = time_us_32();
    if ((int32_t)(now - last_ac) < AC_POLL_MS * 1000) return;
    last_ac = now;
    servo_angle(90);   // ultrason face a l'avant
    for (int i = 0; i < 3; i++) { cyw43_arch_poll(); sleep_ms(10); }   // stabilisation servo
    obstacle = lire_distance_cm();
}

// Filtre une commande move selon l'obstacle :
//  - d < HARD  -> bloque tout (retourne 0)
//  - composante avant (vx > 0) et d < STOP -> annule vx (bloque si plus rien)
//  - STOP < d < SLOW et vx > 0 -> ralentissement lineaire f = (d-STOP)/(SLOW-STOP)
int collision_gate_move(int *vx, int *vy, int *w) {
    float d = obstacle_cm();
    if (d < 0) return 1;                          // pas de mesure -> autorise
    if (d < OBSTACLE_HARD_CM) return 0;           // trop proche -> bloque tout
    if (*vx > 0) {
        if (d < OBSTACLE_STOP_CM) {
            *vx = 0;
            if (*vy == 0 && *w == 0) return 0;   // plus que de l'avant -> bloque
        } else if (d < OBSTACLE_SLOW_CM) {
            float f = (d - OBSTACLE_STOP_CM) / (OBSTACLE_SLOW_CM - OBSTACLE_STOP_CM);
            *vx = (int)(*vx * f); *vy = (int)(*vy * f); *w = (int)(*w * f);
        }
    }
    return 1;
}

void scan_step(void) {
    if (!scan_on) return;
    uint32_t now = time_us_32();
    if ((int32_t)(now - scan_dernier) < 150000) return;
    scan_dernier = now;
    servo_angle((float)scan_angle);
    for (int k = 0; k < 7; k++) {       // ~70 ms : le SG90 met ~60 ms pour 10 deg,
        cyw43_arch_poll();              // mais on pompe le poll entre-temps
        sleep_ms(10);                   // (sinon ~130 ms sans poll -> bus error 0x1ca0)
    }
    float d = lire_distance_cm();
    char line[64];
    if (d < 0) snprintf(line, sizeof line, "pt %d None\n", scan_angle);
    else       snprintf(line, sizeof line, "pt %d %ld\n", scan_angle, (long)(d + 0.5f));
    send_line(line);
    scan_angle += 10 * scan_dir;
    if (scan_angle >= 180 || scan_angle <= 0) {
        send_line("scan_end\n");
        if (scan_oneshot) { scan_on = 0; scan_oneshot = 0; servo_angle(90); }
        else scan_dir = -scan_dir;      // mode continu : rebond 180 <-> 0
    }
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
