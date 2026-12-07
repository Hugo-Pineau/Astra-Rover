<<<<<<< HEAD
// led.c â€” clignotements de la LED WL_GPIO_LED (ne JAMAIS appeler depuis un callback lwIP
// ni depuis un autre core : cyw43_arch_gpio_put prend un lock du contexte async).
#include "config.h"
#include "led.h"

volatile int led_state = LED_BOOT;
volatile uint32_t led_flash_until = 0;
volatile int led_alert = 0;   // 0=normal, 1=warn lent (bat_low), 2=erreur rapide (tilt/bat_crit)

void led_hw(bool on) {
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on ? 1 : 0);
}

void led_update(void) {
    uint32_t now = time_us_32();
    bool on = false;
    // Priorite aux alertes : RAPIDE (5 Hz) = tilt/erreur, LENT (1 Hz, impulsion 100 ms) = warn bat.
    if (led_alert >= 2)      on = (now % 200000) < 100000;      // rapide 5 Hz
    else if (led_alert == 1) on = (now % 1000000) < 100000;     // lent 1 Hz
    else switch (led_state) {
        case LED_BOOT:     on = (now % 100000) < 50000; break;                                    // 10 Hz
        case LED_WIFI_TRY: on = (now % 1000000) < 500000; break;                                   // 1 Hz
        case LED_WIFI_OK:  on = true; break;                                                       // fixe
        case LED_AP:       { uint32_t p = now % 2000000;
                             on = (p < 100000) || (p >= 300000 && p < 400000); } break;        // double flash / 2 s
        case LED_OTA:      on = (now % 50000) < 25000; break;                                      // 20 Hz
        case LED_CLIENT:   on = true; break;                                                       // fixe = client OK
        case LED_ERROR:    on = (now % 200000) < 100000; break;                                    // rapide 5 Hz
        case LED_WARN_BAT: on = (now % 1000000) < 100000; break;                                   // lent 1 Hz
        default: on = false; break;
    }
    // flash court prioritaire (paquet recu depuis < 100 ms) : force allume
    if ((int32_t)(now - led_flash_until) < 0) on = true;
    led_hw(on);
}
=======
// led.c â€” clignotements de la LED WL_GPIO_LED (ne JAMAIS appeler depuis un callback lwIP
// ni depuis un autre core : cyw43_arch_gpio_put prend un lock du contexte async).
#include "config.h"
#include "led.h"

volatile int led_state = LED_BOOT;
volatile uint32_t led_flash_until = 0;
volatile int led_alert = 0;   // 0=normal, 1=warn lent (bat_low), 2=erreur rapide (tilt/bat_crit)

void led_hw(bool on) {
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on ? 1 : 0);
}

void led_update(void) {
    uint32_t now = time_us_32();
    bool on = false;
    // Priorite aux alertes : RAPIDE (5 Hz) = tilt/erreur, LENT (1 Hz, impulsion 100 ms) = warn bat.
    if (led_alert >= 2)      on = (now % 200000) < 100000;      // rapide 5 Hz
    else if (led_alert == 1) on = (now % 1000000) < 100000;     // lent 1 Hz
    else switch (led_state) {
        case LED_BOOT:     on = (now % 100000) < 50000; break;                                    // 10 Hz
        case LED_WIFI_TRY: on = (now % 1000000) < 500000; break;                                   // 1 Hz
        case LED_WIFI_OK:  on = true; break;                                                       // fixe
        case LED_AP:       { uint32_t p = now % 2000000;
                             on = (p < 100000) || (p >= 300000 && p < 400000); } break;        // double flash / 2 s
        case LED_OTA:      on = (now % 50000) < 25000; break;                                      // 20 Hz
        case LED_CLIENT:   on = true; break;                                                       // fixe = client OK
        case LED_ERROR:    on = (now % 200000) < 100000; break;                                    // rapide 5 Hz
        case LED_WARN_BAT: on = (now % 1000000) < 100000; break;                                   // lent 1 Hz
        default: on = false; break;
    }
    // flash court prioritaire (paquet recu depuis < 100 ms) : force allume
    if ((int32_t)(now - led_flash_until) < 0) on = true;
    led_hw(on);
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
