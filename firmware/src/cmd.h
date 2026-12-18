// cmd.h — parseur de lignes (auth/ping/status/stop/move/mot/speed/bat/dist/odo/reboot).
// Protocole identique au firmware_c_ble côté client : "auth <token>" en 1re
// ligne, réponses "ok ..."/"err ...", une ligne par commande, '\n' final.
#pragma once

#include <stdbool.h>

typedef enum {
    CMD_SRC_BLE = 0,    // canal BLE NUS : auth OBLIGATOIRE
    CMD_SRC_USB,        // console USB locale : confiance physique, pas d'auth
} cmd_src_t;

void cmd_reset_auth(void);              // appelé à chaque déconnexion BLE
void cmd_handle_line(const char *line, cmd_src_t src);
bool cmd_take_reboot(void);             // true une fois après un "reboot" demandé
