<<<<<<< HEAD
// macro.h â€” macros de commandes : "rec <nom>" enregistre les commandes
// mot/move/speed/stop avec timestamps relatifs, "play <nom>" les rejoue.
//
// Stockage RAM : tableau de MACRO_MAX macros x MACRO_CMD_MAX commandes
// (char[MACRO_CMD_LEN] + t_ms). Persistance flash OPTIONNELLE dans le secteur
// 0x1EF000 (dernier secteur du bloc black box 0x1E0000..0x1EFFFF) :
// "macro save" / "macro load" / "macro erase" ; chargement auto au boot.
//
// Commandes TCP : rec <nom> | rec stop | play <nom> | macro list |
//                 macro del <nom> | macro save | macro load | macro erase
#pragma once
#include <stdint.h>
#include <stddef.h>

#define MACRO_MAX        4       // nb max de macros simultanees (RAM)
#define MACRO_CMD_MAX    256     // nb max de commandes par macro
#define MACRO_NAME_LEN   16
#define MACRO_CMD_LEN    40      // "mot -3600 3600 -3600 3600" = 25 car.

void macro_init(void);                       // charge les macros persistees (boot, lecture XIP)
int  macro_rec_start(const char *name);      // 0 ok, -1 busy, -2 plus de slot
int  macro_rec_stop(void);                   // n (nb commandes), -1 si pas en rec
void macro_rec_hook(const char *line);       // appele par net.c pour mot/move/speed/stop
                                           // pendant un rec (ligne brute, ts relatif)
int  macro_play_start(const char *name);     // n (nb commandes), -1 busy, -2 not found
void macro_play_tick(void);                  // boucle principale : rejoue les commandes dues
void macro_play_stop_silent(void);           // client perdu
void macro_rec_stop_silent(void);
void macro_list_send(void);                  // "macro <nom> n=<n>" ... + "macro_end"
int  macro_del(const char *name);            // 0 ok, -1 not found
int  macro_flash_save(int *nm, int *nc);     // boucle principale ONLY (park core1 + flash)
int  macro_flash_load(int *nm, int *nc);     // lecture XIP, safe partout ; 0 ok, <0 vide/corrompu
int  macro_flash_erase(void);                // boucle principale ONLY (park core1 + erase secteur)

// flags poses dans le callback TCP, traites dans la boucle principale (serveur_tcp)
extern volatile int req_macro_save;
extern volatile int req_macro_erase;
=======
// macro.h â€” macros de commandes : "rec <nom>" enregistre les commandes
// mot/move/speed/stop avec timestamps relatifs, "play <nom>" les rejoue.
//
// Stockage RAM : tableau de MACRO_MAX macros x MACRO_CMD_MAX commandes
// (char[MACRO_CMD_LEN] + t_ms). Persistance flash OPTIONNELLE dans le secteur
// 0x1EF000 (dernier secteur du bloc black box 0x1E0000..0x1EFFFF) :
// "macro save" / "macro load" / "macro erase" ; chargement auto au boot.
//
// Commandes TCP : rec <nom> | rec stop | play <nom> | macro list |
//                 macro del <nom> | macro save | macro load | macro erase
#pragma once
#include <stdint.h>
#include <stddef.h>

#define MACRO_MAX        4       // nb max de macros simultanees (RAM)
#define MACRO_CMD_MAX    256     // nb max de commandes par macro
#define MACRO_NAME_LEN   16
#define MACRO_CMD_LEN    40      // "mot -3600 3600 -3600 3600" = 25 car.

void macro_init(void);                       // charge les macros persistees (boot, lecture XIP)
int  macro_rec_start(const char *name);      // 0 ok, -1 busy, -2 plus de slot
int  macro_rec_stop(void);                   // n (nb commandes), -1 si pas en rec
void macro_rec_hook(const char *line);       // appele par net.c pour mot/move/speed/stop
                                           // pendant un rec (ligne brute, ts relatif)
int  macro_play_start(const char *name);     // n (nb commandes), -1 busy, -2 not found
void macro_play_tick(void);                  // boucle principale : rejoue les commandes dues
void macro_play_stop_silent(void);           // client perdu
void macro_rec_stop_silent(void);
void macro_list_send(void);                  // "macro <nom> n=<n>" ... + "macro_end"
int  macro_del(const char *name);            // 0 ok, -1 not found
int  macro_flash_save(int *nm, int *nc);     // boucle principale ONLY (park core1 + flash)
int  macro_flash_load(int *nm, int *nc);     // lecture XIP, safe partout ; 0 ok, <0 vide/corrompu
int  macro_flash_erase(void);                // boucle principale ONLY (park core1 + erase secteur)

// flags poses dans le callback TCP, traites dans la boucle principale (serveur_tcp)
extern volatile int req_macro_save;
extern volatile int req_macro_erase;
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
