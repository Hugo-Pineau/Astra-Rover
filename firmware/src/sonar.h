// sonar.h — capteur ultrason SRF05 (TRIG GP16 / ECHO GP17) + servo SG90 (GP22).
// Porté depuis firmware_c/src/sensors.c, adapté au contexte threadsafe_background
// (aucun cyw43_arch_poll : le contexte async du SDK tourne en IRQ).
#pragma once

void  sonar_hw_init(void);        // GPIO TRIG/ECHO + PWM servo 50 Hz, servo à 90°
float lire_distance_cm(void);    // SRF05 ; -1 si timeout/absent (bloquant ~40 ms max)
void  servo_angle(float a);      // 0..180°

void  scan_start_oneshot(void); // démarre un balayage 0..180°, envoie "scan_begin"
void  scan_stop_all(void);       // stoppe, servo 90°, envoie "scan_end"
void  scan_step(void);           // machine à états NON bloquante, à appeler dans la boucle principale
                                 // émet "pt <angle> <cm|None>" par pas de 10° puis "scan_end"

void  sonar_pinscan(void);
// ---- surveillance obstacle (anti-collision) ----
void  sonar_poll(void);          // a appeler dans la boucle principale (~toutes les 120 ms)
                                 // mesure le SRF05, stoppe les moteurs si < 10 cm (hysteresis 15 cm)
int   sonar_obstacle_actif(void);// 1 = obstacle detecte, les "move" avant sont bloques (cmd.c)
float sonar_derniere_dist(void); // derniere distance mesuree en cm (-1 = capteur KO/timeout)
