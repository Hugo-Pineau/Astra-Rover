<<<<<<< HEAD
// clock.c â€” RTC RP2040 + SNTP (lwIP poll) + fallback uptime.
//
// REGLES :
//  - le callback SNTP (clock_sntp_cb, via SNTP_SET_SYSTEM_TIME_US dans lwipopts.h)
//    tourne dans cyw43_arch_poll() : il ne fait QUE poser req_clock_set.
//    rtc_set_datetime() busy-wait en interne -> toujours appele depuis clock_poll()
//    (boucle principale core0), jamais depuis un callback lwIP.
//  - sntp_init() est appele apres le WiFi up ; en mode poll ses sys_timeout sont
//    servis par sys_check_timeouts() (lwip_nosys.c via cyw43_arch_poll). SNTP
//    re-essaie tout seul (retry exponentiel) et re-sync toutes les SNTP_UPDATE_DELAY.
//  - apres un hard recover CYW43 (lwIP re-init), clock_poll() re-arme SNTP si le
//    lien STA est up et sntp_enabled() == 0.
#include "config.h"
#include "clock.h"
#include "hardware/rtc.h"
#include "lwip/apps/sntp.h"
#include "lwip/dns.h"
#include "lwip/ip_addr.h"

static volatile int clock_synced = 0;    // 1 = RTC cale sur SNTP
static volatile uint32_t sntp_sec = 0;   // heure recue (possee par le callback SNTP)
static volatile uint32_t sntp_us = 0;
volatile int req_clock_set = 0;

// Hook SNTP (contexte poll lwIP) : volatile only, pas de rtc_set_datetime ici.
void clock_sntp_cb(unsigned long sec_unix, unsigned long us) {
    sntp_sec = (uint32_t)sec_unix;
    sntp_us = (uint32_t)us;
    req_clock_set = 1;
}

// ---- conversion unix <-> civil (Howard Hinnant, domaine public) ----
static int64_t days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153u * (m + (m > 2 ? -3u : 9u)) + 2u) / 5u + d - 1u;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

static void civil_from_days(int64_t z, int *y, unsigned *m, unsigned *d) {
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t yy = (int64_t)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp + (mp < 10 ? 3u : -9u);
    *y = (int)(yy + (*m <= 2));
}

void clock_init(void) {
    rtc_init();   // clk_rtc + diviseur 1 Hz (ne bloque pas)
    datetime_t t;
    if (!rtc_get_datetime(&t) || t.year < 2024) {
        // RTC vierge (1er boot / alim coupee) : heure bidon, clock_ts_ms() reste
        // en fallback uptime tant que SNTP n'a pas cale le RTC.
        datetime_t d = { .year = 2025, .month = 1, .day = 1, .dotw = 3,
                         .hour = 0, .min = 0, .sec = 0 };
        rtc_set_datetime(&d);
        printf("RTC: heure invalide -> 2025-01-01 00:00:00 (fallback uptime, synced=0)\n");
    } else {
        printf("RTC: %04d-%02d-%02d %02d:%02d:%02d (synced=%d)\n",
               (int)t.year, (int)t.month, (int)t.day, (int)t.hour, (int)t.min, (int)t.sec,
               clock_synced);
    }
}

void clock_sntp_start(void) {
    if (!sntp_enabled()) {
        sntp_setoperatingmode(SNTP_OPMODE_POLL);
        sntp_setservername(0, "pool.ntp.org");
        sntp_setservername(1, "time.google.com");
        sntp_init();
        printf("SNTP: client demarre (pool.ntp.org, time.google.com)\n");
    }
    // DNS fallback si le DHCP n'en a pas fourni (sinon la resolution echoue)
    const ip_addr_t *d0 = dns_getserver(0);
    if (!d0 || ip_addr_isany(d0)) {
        ip_addr_t a;
        ipaddr_aton("1.1.1.1", &a);
        dns_setserver(0, &a);
    }
}

// Boucle principale core0 : applique l'heure SNTP recue (hors callback lwIP).
void clock_poll(void) {
    if (req_clock_set) {
        req_clock_set = 0;
        uint32_t sec = sntp_sec;
        int64_t days = (int64_t)sec / 86400;
        int rem = (int)(sec % 86400);
        if (rem < 0) { rem += 86400; days -= 1; }
        int y; unsigned m, d;
        civil_from_days(days, &y, &m, &d);
        datetime_t dt = {
            .year = (int16_t)y, .month = (int8_t)m, .day = (int8_t)d,
            .dotw = (int8_t)(((days % 7) + 7 + 4) % 7),   // 1970-01-01 = jeudi (4)
            .hour = (int8_t)(rem / 3600), .min = (int8_t)((rem / 60) % 60),
            .sec = (int8_t)(rem % 60)
        };
        if (rtc_set_datetime(&dt)) {
            clock_synced = 1;
            printf("SNTP: RTC cale %04d-%02d-%02d %02d:%02d:%02d UTC\n",
                   y, (int)m, (int)d, dt.hour, dt.min, dt.sec);
        }
    }
    // re-arm SNTP si lwIP a ete re-initialise (hard recover CYW43) et lien up
    static uint32_t last_check = 0;
    uint32_t now = time_us_32();
    if ((int32_t)(now - last_check) > 5000000) {
        last_check = now;
        if (cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP &&
            !sntp_enabled())
            clock_sntp_start();
    }
}

int clock_is_synced(void) { return clock_synced; }

int64_t clock_ts_ms(void) {
    if (clock_synced) {
        datetime_t t;
        if (rtc_get_datetime(&t)) {
            int64_t days = days_from_civil(t.year, (unsigned)t.month, (unsigned)t.day);
            int64_t sec = days * 86400 + t.hour * 3600 + t.min * 60 + t.sec;
            return sec * 1000;
        }
    }
    return (int64_t)time_us_32() / 1000;   // fallback uptime ms
}

void clock_format(char *buf, size_t n) {
    if (clock_synced) {
        datetime_t t;
        if (rtc_get_datetime(&t)) {
            snprintf(buf, n, "%04d-%02d-%02dT%02d:%02d:%02dZ",
                     (int)t.year, (int)t.month, (int)t.day,
                     (int)t.hour, (int)t.min, (int)t.sec);
            return;
        }
    }
    snprintf(buf, n, "uptime+%lus", (unsigned long)(time_us_32() / 1000000));
}
=======
// clock.c â€” RTC RP2040 + SNTP (lwIP poll) + fallback uptime.
//
// REGLES :
//  - le callback SNTP (clock_sntp_cb, via SNTP_SET_SYSTEM_TIME_US dans lwipopts.h)
//    tourne dans cyw43_arch_poll() : il ne fait QUE poser req_clock_set.
//    rtc_set_datetime() busy-wait en interne -> toujours appele depuis clock_poll()
//    (boucle principale core0), jamais depuis un callback lwIP.
//  - sntp_init() est appele apres le WiFi up ; en mode poll ses sys_timeout sont
//    servis par sys_check_timeouts() (lwip_nosys.c via cyw43_arch_poll). SNTP
//    re-essaie tout seul (retry exponentiel) et re-sync toutes les SNTP_UPDATE_DELAY.
//  - apres un hard recover CYW43 (lwIP re-init), clock_poll() re-arme SNTP si le
//    lien STA est up et sntp_enabled() == 0.
#include "config.h"
#include "clock.h"
#include "hardware/rtc.h"
#include "lwip/apps/sntp.h"
#include "lwip/dns.h"
#include "lwip/ip_addr.h"

static volatile int clock_synced = 0;    // 1 = RTC cale sur SNTP
static volatile uint32_t sntp_sec = 0;   // heure recue (possee par le callback SNTP)
static volatile uint32_t sntp_us = 0;
volatile int req_clock_set = 0;

// Hook SNTP (contexte poll lwIP) : volatile only, pas de rtc_set_datetime ici.
void clock_sntp_cb(unsigned long sec_unix, unsigned long us) {
    sntp_sec = (uint32_t)sec_unix;
    sntp_us = (uint32_t)us;
    req_clock_set = 1;
}

// ---- conversion unix <-> civil (Howard Hinnant, domaine public) ----
static int64_t days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153u * (m + (m > 2 ? -3u : 9u)) + 2u) / 5u + d - 1u;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

static void civil_from_days(int64_t z, int *y, unsigned *m, unsigned *d) {
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t yy = (int64_t)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp + (mp < 10 ? 3u : -9u);
    *y = (int)(yy + (*m <= 2));
}

void clock_init(void) {
    rtc_init();   // clk_rtc + diviseur 1 Hz (ne bloque pas)
    datetime_t t;
    if (!rtc_get_datetime(&t) || t.year < 2024) {
        // RTC vierge (1er boot / alim coupee) : heure bidon, clock_ts_ms() reste
        // en fallback uptime tant que SNTP n'a pas cale le RTC.
        datetime_t d = { .year = 2025, .month = 1, .day = 1, .dotw = 3,
                         .hour = 0, .min = 0, .sec = 0 };
        rtc_set_datetime(&d);
        printf("RTC: heure invalide -> 2025-01-01 00:00:00 (fallback uptime, synced=0)\n");
    } else {
        printf("RTC: %04d-%02d-%02d %02d:%02d:%02d (synced=%d)\n",
               (int)t.year, (int)t.month, (int)t.day, (int)t.hour, (int)t.min, (int)t.sec,
               clock_synced);
    }
}

void clock_sntp_start(void) {
    if (!sntp_enabled()) {
        sntp_setoperatingmode(SNTP_OPMODE_POLL);
        sntp_setservername(0, "pool.ntp.org");
        sntp_setservername(1, "time.google.com");
        sntp_init();
        printf("SNTP: client demarre (pool.ntp.org, time.google.com)\n");
    }
    // DNS fallback si le DHCP n'en a pas fourni (sinon la resolution echoue)
    const ip_addr_t *d0 = dns_getserver(0);
    if (!d0 || ip_addr_isany(d0)) {
        ip_addr_t a;
        ipaddr_aton("1.1.1.1", &a);
        dns_setserver(0, &a);
    }
}

// Boucle principale core0 : applique l'heure SNTP recue (hors callback lwIP).
void clock_poll(void) {
    if (req_clock_set) {
        req_clock_set = 0;
        uint32_t sec = sntp_sec;
        int64_t days = (int64_t)sec / 86400;
        int rem = (int)(sec % 86400);
        if (rem < 0) { rem += 86400; days -= 1; }
        int y; unsigned m, d;
        civil_from_days(days, &y, &m, &d);
        datetime_t dt = {
            .year = (int16_t)y, .month = (int8_t)m, .day = (int8_t)d,
            .dotw = (int8_t)(((days % 7) + 7 + 4) % 7),   // 1970-01-01 = jeudi (4)
            .hour = (int8_t)(rem / 3600), .min = (int8_t)((rem / 60) % 60),
            .sec = (int8_t)(rem % 60)
        };
        if (rtc_set_datetime(&dt)) {
            clock_synced = 1;
            printf("SNTP: RTC cale %04d-%02d-%02d %02d:%02d:%02d UTC\n",
                   y, (int)m, (int)d, dt.hour, dt.min, dt.sec);
        }
    }
    // re-arm SNTP si lwIP a ete re-initialise (hard recover CYW43) et lien up
    static uint32_t last_check = 0;
    uint32_t now = time_us_32();
    if ((int32_t)(now - last_check) > 5000000) {
        last_check = now;
        if (cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP &&
            !sntp_enabled())
            clock_sntp_start();
    }
}

int clock_is_synced(void) { return clock_synced; }

int64_t clock_ts_ms(void) {
    if (clock_synced) {
        datetime_t t;
        if (rtc_get_datetime(&t)) {
            int64_t days = days_from_civil(t.year, (unsigned)t.month, (unsigned)t.day);
            int64_t sec = days * 86400 + t.hour * 3600 + t.min * 60 + t.sec;
            return sec * 1000;
        }
    }
    return (int64_t)time_us_32() / 1000;   // fallback uptime ms
}

void clock_format(char *buf, size_t n) {
    if (clock_synced) {
        datetime_t t;
        if (rtc_get_datetime(&t)) {
            snprintf(buf, n, "%04d-%02d-%02dT%02d:%02d:%02dZ",
                     (int)t.year, (int)t.month, (int)t.day,
                     (int)t.hour, (int)t.min, (int)t.sec);
            return;
        }
    }
    snprintf(buf, n, "uptime+%lus", (unsigned long)(time_us_32() / 1000000));
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
