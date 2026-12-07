<<<<<<< HEAD
// motors.h â€” driver moteurs Yahboom (carte 4CH @ 0x26, I2C0 GP4/GP5 @ 100 kHz).
//
// Map registres (exemples officiels Yahboom, moteurs.py / test_moteur.py / test_batterie.py) :
//   0x07 = consigne vitesse 4 canaux : writeto_mem(0x26, 0x07, pack(">hhhh", m1,m2,m3,m4))
//          int16 big-endian, clamp [-3600..3600]
//   0x08 = batterie : readfrom_mem(0x26, 0x08, 2), (b0<<8|b1)/10 = volts
//   0x20+i = compteur encodeur roue i (4 octets int32 big-endian) â€” voir odo.h
// Sens (moteurs.py) : avancer = 4x negatif ; droite = (-v,+v,+v,-v) ;
//                      tourner_droite = (-v,-v,+v,+v).
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ADR_MOT     0x26
#define REG_PWM     0x07
#define REG_BAT     0x08
#define MOT_MAX     3600        // clamp par canal (doc Yahboom)
#define MOT_SPEED_DEF 25        // % applique a la commande move (defaut securite)

void motors_hw_init(void);              // I2C0 100 kHz + pull-ups GP4/GP5
int  moteurs_write(const int16_t m[4]); // ecrit reg 0x07 ; -1 si bus KO
void moteurs_stop(void);                // consigne 0 + ecriture 0 immediate

// consigne partagee core0 -> core1 (seqlock)
void set_cons(int32_t c0, int32_t c1, int32_t c2, int32_t c3);
void get_cons(int32_t c[4]);

// commande move mecanum : vx=avant, vy=droite, w=rotation droite, chacun [-100..100],
// mis a l'echelle x36 (3600) puis par speed_pct.
void move_set(int vx, int vy, int w);

extern volatile int speed_pct;          // commande "speed <min..max>" (clamp = cfg.speed_min/max)
extern volatile uint32_t dernier_move;  // dead-man (core0)
extern volatile int core1_pause;        // park core1 pendant les ecritures flash (OTA/cfg/blackbox/macros)
extern volatile int core1_parked;       // accuse de reception du park
extern volatile uint32_t core0_heartbeat;
// 1 = core1 zero la consigne avant de se parker (OTA, securite) ;
// 0 = consigne conservee (black box / macros : operations flash courtes)
extern volatile int park_zero_motors;

void core1_moteurs(void);               // boucle 100 Hz (lancee par multicore_launch_core1)
void core1_spin(void);                  // park RAM (OTA/flash) : __no_inline_not_in_flash_func

// batterie (reg 0x08) ; -1 si bus KO
float lire_batterie_v(void);

// sonde lecture registre I2C0 (commande i2cr) ; -1 si bus KO
int motors_i2c_read(uint8_t adr, uint8_t reg, uint8_t *b, int len);
void motors_i2c_lock(void);    // mutex I2C0 (partage avec core1) : pour i2csc hors callback
void motors_i2c_unlock(void);

// dead-man : appele depuis la boucle core0 (stop auto apres 3 s sans commande mouvement)
void motors_deadman_check(void);
=======
// motors.h â€” driver moteurs Yahboom (carte 4CH @ 0x26, I2C0 GP4/GP5 @ 100 kHz).
//
// Map registres (exemples officiels Yahboom, moteurs.py / test_moteur.py / test_batterie.py) :
//   0x07 = consigne vitesse 4 canaux : writeto_mem(0x26, 0x07, pack(">hhhh", m1,m2,m3,m4))
//          int16 big-endian, clamp [-3600..3600]
//   0x08 = batterie : readfrom_mem(0x26, 0x08, 2), (b0<<8|b1)/10 = volts
//   0x20+i = compteur encodeur roue i (4 octets int32 big-endian) â€” voir odo.h
// Sens (moteurs.py) : avancer = 4x negatif ; droite = (-v,+v,+v,-v) ;
//                      tourner_droite = (-v,-v,+v,+v).
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ADR_MOT     0x26
#define REG_PWM     0x07
#define REG_BAT     0x08
#define MOT_MAX     3600        // clamp par canal (doc Yahboom)
#define MOT_SPEED_DEF 25        // % applique a la commande move (defaut securite)

void motors_hw_init(void);              // I2C0 100 kHz + pull-ups GP4/GP5
int  moteurs_write(const int16_t m[4]); // ecrit reg 0x07 ; -1 si bus KO
void moteurs_stop(void);                // consigne 0 + ecriture 0 immediate

// consigne partagee core0 -> core1 (seqlock)
void set_cons(int32_t c0, int32_t c1, int32_t c2, int32_t c3);
void get_cons(int32_t c[4]);

// commande move mecanum : vx=avant, vy=droite, w=rotation droite, chacun [-100..100],
// mis a l'echelle x36 (3600) puis par speed_pct.
void move_set(int vx, int vy, int w);

extern volatile int speed_pct;          // commande "speed <min..max>" (clamp = cfg.speed_min/max)
extern volatile uint32_t dernier_move;  // dead-man (core0)
extern volatile int core1_pause;        // park core1 pendant les ecritures flash (OTA/cfg/blackbox/macros)
extern volatile int core1_parked;       // accuse de reception du park
extern volatile uint32_t core0_heartbeat;
// 1 = core1 zero la consigne avant de se parker (OTA, securite) ;
// 0 = consigne conservee (black box / macros : operations flash courtes)
extern volatile int park_zero_motors;

void core1_moteurs(void);               // boucle 100 Hz (lancee par multicore_launch_core1)
void core1_spin(void);                  // park RAM (OTA/flash) : __no_inline_not_in_flash_func

// batterie (reg 0x08) ; -1 si bus KO
float lire_batterie_v(void);

// sonde lecture registre I2C0 (commande i2cr) ; -1 si bus KO
int motors_i2c_read(uint8_t adr, uint8_t reg, uint8_t *b, int len);
void motors_i2c_lock(void);    // mutex I2C0 (partage avec core1) : pour i2csc hors callback
void motors_i2c_unlock(void);

// dead-man : appele depuis la boucle core0 (stop auto apres 3 s sans commande mouvement)
void motors_deadman_check(void);
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
