<<<<<<< HEAD
// clock.h â€” horloge : RTC RP2040 (hardware/rtc) synchronise par SNTP (lwIP),
// avec fallback uptime si pas de WiFi / pas de synchro.
//
// Sans WiFi le RTC tourne quand meme (drift ~ppm de clk_rtc, acceptable) ;
// clock_ts_ms() retombe sur l'uptime (time_us_32) tant que le RTC n'est pas
// cale sur SNTP (flag clock_is_synced()).
#pragma once
#include <stdint.h>
#include <stddef.h>

void    clock_init(void);          // rtc_init() + heure par defaut si RTC vierge ; tourner meme sans WiFi
void    clock_sntp_start(void);    // sntp_init() apres WiFi up (idempotent : guard sntp_enabled())
void    clock_poll(void);          // boucle principale : applique l'heure SNTP recue + re-arm SNTP si besoin
int     clock_is_synced(void);     // 1 = RTC cale sur SNTP
int64_t clock_ts_ms(void);         // ms unix (RTC) si synced, sinon uptime ms
void    clock_format(char *buf, size_t n);  // "2026-11-29T12:34:56Z" ou "uptime+123s"

// Hook lwipopts.h (SNTP_SET_SYSTEM_TIME_US) : appele dans le callback RX SNTP
// (contexte cyw43_arch_poll, core0) -> AUCUN busy-wait ici, volatile seulement.
void    clock_sntp_cb(unsigned long sec_unix, unsigned long us);
extern volatile int req_clock_set; // flag : heure SNTP recue, a appliquer dans la boucle
=======
// clock.h â€” horloge : RTC RP2040 (hardware/rtc) synchronise par SNTP (lwIP),
// avec fallback uptime si pas de WiFi / pas de synchro.
//
// Sans WiFi le RTC tourne quand meme (drift ~ppm de clk_rtc, acceptable) ;
// clock_ts_ms() retombe sur l'uptime (time_us_32) tant que le RTC n'est pas
// cale sur SNTP (flag clock_is_synced()).
#pragma once
#include <stdint.h>
#include <stddef.h>

void    clock_init(void);          // rtc_init() + heure par defaut si RTC vierge ; tourner meme sans WiFi
void    clock_sntp_start(void);    // sntp_init() apres WiFi up (idempotent : guard sntp_enabled())
void    clock_poll(void);          // boucle principale : applique l'heure SNTP recue + re-arm SNTP si besoin
int     clock_is_synced(void);     // 1 = RTC cale sur SNTP
int64_t clock_ts_ms(void);         // ms unix (RTC) si synced, sinon uptime ms
void    clock_format(char *buf, size_t n);  // "2026-11-29T12:34:56Z" ou "uptime+123s"

// Hook lwipopts.h (SNTP_SET_SYSTEM_TIME_US) : appele dans le callback RX SNTP
// (contexte cyw43_arch_poll, core0) -> AUCUN busy-wait ici, volatile seulement.
void    clock_sntp_cb(unsigned long sec_unix, unsigned long us);
extern volatile int req_clock_set; // flag : heure SNTP recue, a appliquer dans la boucle
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
