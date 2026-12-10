// cmd.c — commandes du rover (firmware_ble_native).
//
// Compatible avec la chaîne existante (rover_ble_relay.py / BleRelay.kt /
// client_pc.py) : "auth <token>" -> "ok auth", "ping" -> "pong",
// "move vx vy w" -> "ok move", "stop" -> "ok stop", etc.
// Les réponses partent vers la file TX BLE (ble_send_line) ou printf (USB).
#include "config.h"
#include "cmd.h"
#include "motors.h"
#include "ble_link.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

#include "hardware/watchdog.h"
#include "pico/time.h"
#include "pico/stdlib.h"

static bool ble_authed = false;      // auth du canal BLE (retombée à la déconnexion)
static bool want_reboot = false;     // "reboot" : traité par la boucle principale

void cmd_reset_auth(void) { ble_authed = false; }

static void reply(cmd_src_t src, const char *s) {
    if (src == CMD_SRC_BLE) ble_send_line(s);
    else printf("%s", s);
}

static void replyf(cmd_src_t src, const char *fmt, ...) {
    char b[BLE_TX_LINE_MAX];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    reply(src, b);
}

static void cmd_help(cmd_src_t src) {
    reply(src, "help: auth <token> ping status stop move <vx> <vy> <w> "
               "mot <c0> <c1> <c2> <c3> speed [pct] bat reboot\n");
}

// appelé par la boucle principale après un "reboot" (flush TX fait par le timer)
bool cmd_take_reboot(void) {
    if (want_reboot) { want_reboot = false; return true; }
    return false;
}

void cmd_handle_line(const char *line, cmd_src_t src) {
    char buf[BLE_TX_LINE_MAX];
    strncpy(buf, line, sizeof buf - 1);
    buf[sizeof buf - 1] = 0;

    // découpe en mots
    char *parts[8];
    int n = 0;
    char *save = NULL;
    for (char *p = strtok_r(buf, " \t", &save); p && n < 8; p = strtok_r(NULL, " \t", &save))
        parts[n++] = p;
    if (n == 0) return;

    // auth : obligatoire en 1re ligne du canal BLE ; échec -> drop (secu)
    if (!strcmp(parts[0], "auth")) {
        if (src == CMD_SRC_USB) { reply(src, "ok auth\n"); return; }
        if (n >= 2 && !strcmp(parts[1], NATIVE_TOKEN)) {
            ble_authed = true;
            reply(src, "ok auth\n");
        } else {
            reply(src, "err auth\n");
            ble_link_request_disconnect();   // drop : canal sniffable, pas de brute force
        }
        return;
    }
    if (src == CMD_SRC_BLE && !ble_authed) {
        reply(src, "err auth\n");
        ble_link_request_disconnect();
        return;
    }

    if (!strcmp(parts[0], "ping")) {
        reply(src, "pong\n");
    } else if (!strcmp(parts[0], "help")) {
        cmd_help(src);
    } else if (!strcmp(parts[0], "stop")) {
        moteurs_stop();
        dernier_move = time_us_32();
        reply(src, "ok stop\n");
    } else if (!strcmp(parts[0], "move") && n >= 4) {
        char *e1 = NULL, *e2 = NULL, *e3 = NULL;
        long vx = strtol(parts[1], &e1, 10);
        long vy = strtol(parts[2], &e2, 10);
        long w  = strtol(parts[3], &e3, 10);
        if (e1 == parts[1] || *e1 || e2 == parts[2] || *e2 || e3 == parts[3] || *e3)
            reply(src, "err bad_args\n");
        else {
            move_set((int)vx, (int)vy, (int)w);
            dernier_move = time_us_32();
            reply(src, "ok move\n");
        }
    } else if (!strcmp(parts[0], "mot") && n >= 5) {
        int32_t c[4] = {0, 0, 0, 0};
        bool ok = true;
        for (int i = 0; i < 4; i++) {
            char *e = NULL;
            long v = strtol(parts[1 + i], &e, 10);
            if (e == parts[1 + i] || *e) { ok = false; break; }
            c[i] = (int32_t)v;
        }
        if (!ok) reply(src, "err bad_args\n");
        else {
            set_cons(c[0], c[1], c[2], c[3]);
            dernier_move = time_us_32();
            reply(src, "ok mot\n");
        }
    } else if (!strcmp(parts[0], "speed")) {
        if (n >= 2) {
            char *e = NULL;
            long p = strtol(parts[1], &e, 10);
            if (e == parts[1] || *e) reply(src, "err bad_args\n");
            else {
                if (p < 0) p = 0;
                if (p > 100) p = 100;
                speed_pct = (int)p;
            }
        }
        replyf(src, "speed %d\n", speed_pct);
    } else if (!strcmp(parts[0], "bat")) {
        float v = lire_batterie_v();
        if (v < 0) reply(src, "bat None\n");
        else replyf(src, "bat %.1f\n", v);
    } else if (!strcmp(parts[0], "status")) {
        int32_t c[4];
        get_cons(c);
        replyf(src,
               "ok status up=%lus ble=%d auth=%d speed=%d cons=%ld,%ld,%ld,%ld bat=%.1f\n",
               (unsigned long)(time_us_32() / 1000000),
               ble_link_connected() ? 1 : 0, (src == CMD_SRC_BLE) ? ble_authed : 1,
               speed_pct, (long)c[0], (long)c[1], (long)c[2], (long)c[3],
               lire_batterie_v());
    } else if (!strcmp(parts[0], "reboot")) {
        reply(src, "ok reboot\n");
        want_reboot = true;
    } else {
        reply(src, "err unknown\n");
    }
}
