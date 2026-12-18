// motors.h — driver moteurs Yahboom 4CH (I2C0 GP4/GP5 @ 0x26, 100 kHz).
// Adapté de firmware_c_ble/src/motors.c (parts matérielles prouvées) :
// rampe asymétrique, dead-man 500 ms, batterie reg 0x08. L'odométrie encodeurs
// (reg 0x20+i) vit dans odo.c/odo.h et utilise motors_i2c_read() ci-dessous.
#pragma once

#include <stdint.h>

void motors_hw_init(void);              // I2C0 100 kHz + pull-ups GP4/GP5
int  moteurs_write(const int16_t m[4]); // reg 0x07, 4 x int16 BE ; -1 si bus KO
void moteurs_stop(void);                // consigne 0 + ecriture immediate
void set_cons(int32_t c0, int32_t c1, int32_t c2, int32_t c3);
void get_cons(int32_t c[4]);
void move_set(int vx, int vy, int w);   // mecanum [-100..100] -> 4 canaux
float lire_batterie_v(void);           // reg 0x08 /10 ; -1 si bus KO
float lire_batterie_cachee_v(void);    // derniere mesure core1 (1 Hz) ; -1 si KO ou pas encore lue
int  motors_i2c_read(uint8_t adr, uint8_t reg, uint8_t *b, int len); // reg quelconque ; -1 si KO
void core1_moteurs(void);              // boucle 100 Hz (multicore_launch_core1)
void motors_deadman_check(void);        // > 500 ms sans "move" -> stop

extern volatile int      speed_pct;     // % applique a move (defaut 25)
extern volatile uint32_t dernier_move;  // date du dernier ordre de mouvement
extern volatile uint32_t core0_heartbeat;
extern volatile uint32_t core1_loops;
