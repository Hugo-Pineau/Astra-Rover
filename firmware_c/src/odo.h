<<<<<<< HEAD
// odo.h â€” odometrie par encodeurs (driver Yahboom @0x26, I2C0 GP4/GP5) +
// deplacements en boucle fermee (go/turn) + detection de blocage (stall).
//
// Encodeurs : registres 0x20+i (i=0..3), 4 octets int32 big-endian par roue
// (meme convention que PWM reg 0x07 et batterie reg 0x08).
// CALIBRAGE.md 5e : 45x13 = 585 impulsions/tour, roue de 68 mm de diametre.
// Canaux (CALIBRAGE.md section 3) : 0=arriere gauche, 1=avant gauche,
// 2=arriere droit, 3=avant droit -> roues gauches = canaux 0,1 ; droites = 2,3.
#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define ODO_ADR          0x26
#define ODO_REG_BASE     0x20
#define ODO_NB           4
#define ODO_IMP_PAR_TOUR 585                    // 45 x 13 impulsions/tour
#define ODO_RAYON_M      0.034                  // roue 68 mm de diametre
#define ODO_M_PAR_IMP    (2.0 * M_PI * 0.034 / 585.0)   // metres par impulsion
#define ODO_VOIE_M       0.16                   // voie (distance roues G/D) : a calibrer
#define ODO_SENS_ENC     1                      // -1 si les encodeurs decrementent en avancant (a calibrer)

void   odo_init(void);                // mutex + raz compteurs (apres motors_hw_init)
int    odo_read(int32_t raw[ODO_NB]); // compteurs bruts du driver ; -1 si bus KO
void   odo_update(void);              // lit les encodeurs et cumule les deltas signes
void   odo_get(int32_t c[ODO_NB]);    // compteurs cumules depuis boot/reset (seqlock)
void   odo_reset(void);               // remet les compteurs cumules a 0
double odo_moy_imp(void);             // moyenne des 4 compteurs, en impulsions
double odo_dist_m(void);              // moyenne des 4 roues convertie en metres (signee)

// Deplacements en boucle fermee, traites DANS LA BOUCLE PRINCIPALE core0
// (jamais dans un callback lwIP) via les flags req_go/req_turn de net.c :
// watchdog + cyw43_arch_poll() nourris pendant toute l'operation.
void   odo_do_go(double m);           // avance/recule de m metres -> "go_end <m_atteint>"
void   odo_do_turn(double deg);       // rotation sur place -> "turn_end <deg_atteint>"

// Detection de blocage (stall) : consigne non nulle > 2 s, encodeurs immobiles
// -> moteurs_stop() + printf + "warn stall". A appeler dans la boucle principale
// (throttle interne 100 ms ; lit aussi les encodeurs pour la commande "odo").
void   odo_stall_check(void);
extern volatile int odo_stall_count;  // nb de stalls detectes (commande "stall")
extern volatile int odo_abort;        // 1 = abandonner le go/turn en cours (commande "stop")
extern volatile int odo_bus_err;      // nb d'erreurs de lecture I2C des encodeurs
=======
// odo.h â€” odometrie par encodeurs (driver Yahboom @0x26, I2C0 GP4/GP5) +
// deplacements en boucle fermee (go/turn) + detection de blocage (stall).
//
// Encodeurs : registres 0x20+i (i=0..3), 4 octets int32 big-endian par roue
// (meme convention que PWM reg 0x07 et batterie reg 0x08).
// CALIBRAGE.md 5e : 45x13 = 585 impulsions/tour, roue de 68 mm de diametre.
// Canaux (CALIBRAGE.md section 3) : 0=arriere gauche, 1=avant gauche,
// 2=arriere droit, 3=avant droit -> roues gauches = canaux 0,1 ; droites = 2,3.
#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define ODO_ADR          0x26
#define ODO_REG_BASE     0x20
#define ODO_NB           4
#define ODO_IMP_PAR_TOUR 585                    // 45 x 13 impulsions/tour
#define ODO_RAYON_M      0.034                  // roue 68 mm de diametre
#define ODO_M_PAR_IMP    (2.0 * M_PI * 0.034 / 585.0)   // metres par impulsion
#define ODO_VOIE_M       0.16                   // voie (distance roues G/D) : a calibrer
#define ODO_SENS_ENC     1                      // -1 si les encodeurs decrementent en avancant (a calibrer)

void   odo_init(void);                // mutex + raz compteurs (apres motors_hw_init)
int    odo_read(int32_t raw[ODO_NB]); // compteurs bruts du driver ; -1 si bus KO
void   odo_update(void);              // lit les encodeurs et cumule les deltas signes
void   odo_get(int32_t c[ODO_NB]);    // compteurs cumules depuis boot/reset (seqlock)
void   odo_reset(void);               // remet les compteurs cumules a 0
double odo_moy_imp(void);             // moyenne des 4 compteurs, en impulsions
double odo_dist_m(void);              // moyenne des 4 roues convertie en metres (signee)

// Deplacements en boucle fermee, traites DANS LA BOUCLE PRINCIPALE core0
// (jamais dans un callback lwIP) via les flags req_go/req_turn de net.c :
// watchdog + cyw43_arch_poll() nourris pendant toute l'operation.
void   odo_do_go(double m);           // avance/recule de m metres -> "go_end <m_atteint>"
void   odo_do_turn(double deg);       // rotation sur place -> "turn_end <deg_atteint>"

// Detection de blocage (stall) : consigne non nulle > 2 s, encodeurs immobiles
// -> moteurs_stop() + printf + "warn stall". A appeler dans la boucle principale
// (throttle interne 100 ms ; lit aussi les encodeurs pour la commande "odo").
void   odo_stall_check(void);
extern volatile int odo_stall_count;  // nb de stalls detectes (commande "stall")
extern volatile int odo_abort;        // 1 = abandonner le go/turn en cours (commande "stop")
extern volatile int odo_bus_err;      // nb d'erreurs de lecture I2C des encodeurs
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
