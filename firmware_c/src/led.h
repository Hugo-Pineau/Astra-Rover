<<<<<<< HEAD
// led.h â€” LED de statut de la Pico W (pilotee via le CYW43, core0 uniquement)
#pragma once
#include <stdint.h>
#include <stdbool.h>

extern volatile int led_state;
extern volatile uint32_t led_flash_until;   // flash court prioritaire (paquet recu)
extern volatile int led_alert;   // 0 = aucun, 1 = warn (clignotement LENT, ex bat_low),
                                 // 2 = erreur (clignotement RAPIDE, tilt/bat_crit) ;
                                 // prioritaire sur led_state dans led_update()

void led_hw(bool on);
void led_update(void);   // a appeler regulierement depuis la boucle principale (core0)
=======
// led.h â€” LED de statut de la Pico W (pilotee via le CYW43, core0 uniquement)
#pragma once
#include <stdint.h>
#include <stdbool.h>

extern volatile int led_state;
extern volatile uint32_t led_flash_until;   // flash court prioritaire (paquet recu)
extern volatile int led_alert;   // 0 = aucun, 1 = warn (clignotement LENT, ex bat_low),
                                 // 2 = erreur (clignotement RAPIDE, tilt/bat_crit) ;
                                 // prioritaire sur led_state dans led_update()

void led_hw(bool on);
void led_update(void);   // a appeler regulierement depuis la boucle principale (core0)
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
