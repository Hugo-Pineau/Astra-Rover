// odo.h — odometrie par encodeurs du driver Yahboom 4CH (I2C0 GP4/GP5 @ 0x26).
//
// Registres 0x20+i (i=0..3) : compteur int32 big-endian par roue, lus via
// motors_i2c_read() (meme mutex I2C0 que les ecritures moteurs).
// Canaux (câblage rover) : M1=AR-G, M2=AV-G, M3=AR-D, M4=AV-D.
// Inspire de firmware_c_ble/src/odo.c (lecture 0x20+i, cumul par delta signe,
// robuste au wrap int32 du driver) SANS la boucle fermee go/turn ni l'anti-
// patinage : ici on ne fait que mesurer. Baseline au 1er lecture valide, donc
// odo_ticks() part de 0 au boot.
//
// Conversion (config.h, editable) :
//   ODO_M_PAR_TICK = pi * ODO_DIAMETRE_ROUE_M / ODO_TICKS_PAR_TOUR
//   dist_m = moyenne des 4 compteurs EN VALEUR ABSOLUE * ODO_M_PAR_TICK
// -> c'est bien la circonference de la roue (pi * DIAMETRE) par tour encodeur.
//
// Contexte d'execution : odo_update() est appele par CORE1 (boucle moteurs,
// periode ODO_PERIODE_MS) car c'est le core qui tient l'I2C ; core0 ne fait
// que relire les compteurs en memoire (seqlock, AUCUN appel bloquant).
// Securite : lecture I2C KO ou 4 compteurs a zero -> compteurs figes (0 au
// boot), un seul log (deporte sur core0 via odo_take_log, pas de printf core1).
// Si ODO_ENABLE=0 (config.h) : stubs a zero, aucune lecture I2C.
#pragma once

#include <stdint.h>
#include "config.h"

void    odo_update(void);       // lit les 4 compteurs et cumule les deltas (core1)
void    odo_get(int32_t c[4]);  // copie coherente des 4 compteurs cumules (seqlock)
int32_t odo_ticks(int i);       // compteur cumule de la roue i (0..3), 0 si hors bornes
float   odo_dist_m(void);       // distance = moyenne(|c0..c3|) * ODO_M_PAR_TICK (m)
float   odo_vitesse_m_s(void);  // vitesse estimee (m/s), derivee filtree de dist
int     odo_erreurs(void);      // nombre de lectures I2C en echec
int     odo_take_log(void);     // 0=rien, 1=bus I2C KO, 2=compteurs a zero (une seule fois)
