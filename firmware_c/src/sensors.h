<<<<<<< HEAD
// sensors.h â€” capteurs et balayage : IMU MPU-6050 (I2C1), ultrason SRF05, servo SG90.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void sensors_hw_init(void);          // I2C1 + PWM servo + GPIO ultrason + wake IMU
int  imu_init(void);                 // WHO_AM_I + +-8 g + DLPF ; -1 si absent
int  lire_imu(int16_t v[7]);         // ax ay az temp gx gy gz ; -1 si bus KO
int  lire_imu_corrige(int16_t v[7]); // idem, moins le biais calibre (telemetrie tl)
float imu_temp_c(int16_t traw);      // temperature MPU-6050 en C
int  imu_bias_is_calibrated(void);
void imu_get_bias(int16_t b[7], float s[7]);
// calibration biais au repos (~10 s, rover immobile) : remplit out ("bias ..."), 0 si ok
int  imu_bias_calibrate(char *out, size_t outn);
extern volatile int req_bias_cal;    // flag : commande "bias" recue, a traiter dans la boucle

float lire_distance_cm(void);        // SRF05 ; -1 si timeout/absent
void  servo_angle(float a);          // 0..180 deg

// scan balaye 0..180 par pas de 10 deg (servo + ultrason), reponses "pt <angle> <cm|None>"
void scan_start_oneshot(void);       // un balayage puis scan_end
void scan_start_continu(void);       // balayage continu en aller-retour
void scan_stop_all(void);            // stoppe, recentre le servo (90 deg) et envoie scan_end
void scan_stop_all_silent(void);     // idem sans envoyer scan_end (pas de client)
void scan_step(void);                // machine a etats, a appeler dans la boucle principale

// scan des pins GPIO : cherche une paire TRIG->ECHO avec impulsion plausible
// (0,3 m .. 5 m). Envoie le resultat en "pinscan: T<trig>E<echo> <cm> ...\n"
void sensors_pinscan(void);

// ---- anti-collision ----
void  anti_collision_poll(void);     // mesure ultrason (servo 90) toutes les AC_POLL_MS, hors scan
void  anti_collision_set_cm(float d);// pour tests (mock/sim)
float obstacle_cm(void);             // derniere distance mesurÃ©e ; -1 si aucune/echo KO
// filtre une commande move : met a l'echelle (ralentissement) ou bloque (retourne 0 = bloque)
int   collision_gate_move(int *vx, int *vy, int *w);
=======
// sensors.h â€” capteurs et balayage : IMU MPU-6050 (I2C1), ultrason SRF05, servo SG90.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void sensors_hw_init(void);          // I2C1 + PWM servo + GPIO ultrason + wake IMU
int  imu_init(void);                 // WHO_AM_I + +-8 g + DLPF ; -1 si absent
int  lire_imu(int16_t v[7]);         // ax ay az temp gx gy gz ; -1 si bus KO
int  lire_imu_corrige(int16_t v[7]); // idem, moins le biais calibre (telemetrie tl)
float imu_temp_c(int16_t traw);      // temperature MPU-6050 en C
int  imu_bias_is_calibrated(void);
void imu_get_bias(int16_t b[7], float s[7]);
// calibration biais au repos (~10 s, rover immobile) : remplit out ("bias ..."), 0 si ok
int  imu_bias_calibrate(char *out, size_t outn);
extern volatile int req_bias_cal;    // flag : commande "bias" recue, a traiter dans la boucle

float lire_distance_cm(void);        // SRF05 ; -1 si timeout/absent
void  servo_angle(float a);          // 0..180 deg

// scan balaye 0..180 par pas de 10 deg (servo + ultrason), reponses "pt <angle> <cm|None>"
void scan_start_oneshot(void);       // un balayage puis scan_end
void scan_start_continu(void);       // balayage continu en aller-retour
void scan_stop_all(void);            // stoppe, recentre le servo (90 deg) et envoie scan_end
void scan_stop_all_silent(void);     // idem sans envoyer scan_end (pas de client)
void scan_step(void);                // machine a etats, a appeler dans la boucle principale

// scan des pins GPIO : cherche une paire TRIG->ECHO avec impulsion plausible
// (0,3 m .. 5 m). Envoie le resultat en "pinscan: T<trig>E<echo> <cm> ...\n"
void sensors_pinscan(void);

// ---- anti-collision ----
void  anti_collision_poll(void);     // mesure ultrason (servo 90) toutes les AC_POLL_MS, hors scan
void  anti_collision_set_cm(float d);// pour tests (mock/sim)
float obstacle_cm(void);             // derniere distance mesurÃ©e ; -1 si aucune/echo KO
// filtre une commande move : met a l'echelle (ralentissement) ou bloque (retourne 0 = bloque)
int   collision_gate_move(int *vx, int *vy, int *w);
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
