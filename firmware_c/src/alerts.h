<<<<<<< HEAD
// alerts.h â€” alertes & surveillance : batterie (seuils warn/crit), detection de
// renversement via IMU (tilt), et ligne "status" pour le protocole TCP.
//
// Tout est pilote depuis la BOUCLE PRINCIPALE (serveur_tcp) via alerts_poll() :
// jamais depuis un callback lwIP (lire_imu / lire_batterie_v font de l'I2C).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void  alerts_init(void);          // reset de l'etat (boot, avant serveur_tcp)
void  alerts_poll(void);          // boucle principale : IMU toutes les IMU_POLL_MS,
                                  // batterie toutes les BAT_POLL_MS ; gere lockout + LED
int   alerts_lockout(void);       // 1 = mouvements bloques (bat_crit ou tilt)
int   alerts_tilt_active(void);   // 1 = rover incline (> TILT_G depuis > 1 s)
float alerts_bat_v(void);         // derniere tension batterie valide ; -1 si jamais lue
float alerts_temp_c(void);        // derniere temperature IMU en C ; <= -100 si IMU KO

// Construit la ligne "status uptime_s=<t> wifi=sta|ap ssid=<ssid> ip=<ip>
// bat=<V> temp_c=<T> tilt=<0|1> lockout=<0|1> ota=<etat> vbus=<0|1> pm=<mode>\n"
// (vbus/pm = q-lowpower : alimentation USB vs batterie + PM CYW43 courant)
// (passe par ota_diag_line() pour l'etat OTA ; a appeler HORS callback lwIP :
//  le CRC du slot B peut prendre ~100 ms)
void  alerts_status_line(char *buf, size_t n);

extern volatile int req_status;   // flag : commande "status" recue, traitee dans la boucle
=======
// alerts.h â€” alertes & surveillance : batterie (seuils warn/crit), detection de
// renversement via IMU (tilt), et ligne "status" pour le protocole TCP.
//
// Tout est pilote depuis la BOUCLE PRINCIPALE (serveur_tcp) via alerts_poll() :
// jamais depuis un callback lwIP (lire_imu / lire_batterie_v font de l'I2C).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void  alerts_init(void);          // reset de l'etat (boot, avant serveur_tcp)
void  alerts_poll(void);          // boucle principale : IMU toutes les IMU_POLL_MS,
                                  // batterie toutes les BAT_POLL_MS ; gere lockout + LED
int   alerts_lockout(void);       // 1 = mouvements bloques (bat_crit ou tilt)
int   alerts_tilt_active(void);   // 1 = rover incline (> TILT_G depuis > 1 s)
float alerts_bat_v(void);         // derniere tension batterie valide ; -1 si jamais lue
float alerts_temp_c(void);        // derniere temperature IMU en C ; <= -100 si IMU KO

// Construit la ligne "status uptime_s=<t> wifi=sta|ap ssid=<ssid> ip=<ip>
// bat=<V> temp_c=<T> tilt=<0|1> lockout=<0|1> ota=<etat> vbus=<0|1> pm=<mode>\n"
// (vbus/pm = q-lowpower : alimentation USB vs batterie + PM CYW43 courant)
// (passe par ota_diag_line() pour l'etat OTA ; a appeler HORS callback lwIP :
//  le CRC du slot B peut prendre ~100 ms)
void  alerts_status_line(char *buf, size_t n);

extern volatile int req_status;   // flag : commande "status" recue, traitee dans la boucle
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
