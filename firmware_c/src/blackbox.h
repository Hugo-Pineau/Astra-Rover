<<<<<<< HEAD
// blackbox.h â€” black box en flash : ring buffer dans 0x1E0000..0x1EFFFF (64 Ko).
//
// Layout (ne touche PAS aux meta OTA 0x1FE000/0x1FF000 ni au secteur config 0x1F0000) :
//   0x1E0000..0x1EEFFF  ring : 15 secteurs de 4 Ko
//     - page 0 de chaque secteur = header (magic 'BBH1', seq, crc16)
//     - pages 1..15 = 15 x 4 records de 64 o  (60 records / secteur)
//   0x1EF000..0x1EFFFF  secteur reserve aux macros (voir macro.c)
//
// Enregistrement toutes les 100 ms dans la boucle principale (bb_tick, JAMAIS
// dans un callback lwIP). Ecriture par pages de 256 o ; erase du secteur suivant
// quand le courant est plein (ring). Pendant erase/program : core1 parque EN RAM
// (bb_flash_lock/unlock) + watchdog nourri + cyw43_arch_poll() pompe.
//
// Commandes TCP (voir net.c) : log start / log stop / log dump / log erase / log status.
#pragma once
#include <stdint.h>
#include <stddef.h>

#define BB_PERIOD_US   100000u   // periode d'enregistrement : 100 ms
#define BB_NSECT       15        // secteurs du ring (0x1E0000..0x1EEFFF)
#define BB_BASE        0x1E0000u // debut du bloc black box
#define BB_MACRO_OFF   0x1EF000u // secteur macros (dernier secteur du bloc 64 Ko)

void bb_init(void);                 // scan flash au boot (lecture XIP), trouve la tete d'ecriture
void bb_tick(void);                 // boucle principale : 1 record / 100 ms si actif
int  bb_start(void);                // active l'enregistrement ; 0 ok, -1 deja actif
int  bb_stop(void);                 // desactive ; retourne nb records de la session
void bb_status_line(char *buf, size_t n);
int  bb_erase_all(void);            // boucle principale ONLY (park core1 + erase 15 secteurs) ; retourne nb secteurs effaces
void bb_dump_start(void);           // demarre le dump (etat interne)
void bb_dump_tick(void);            // boucle principale : envoie "log ..." par paquets puis "log_end"
void bb_dump_stop(void);            // annule un dump en cours (client perdu)
int  bb_is_active(void);
int  bb_is_dumping(void);

// park core1 EN RAM pour une operation flash (partage avec macro.c) :
// park_zero_motors=0 -> la consigne moteur est conservee (programmation courte).
// bb_flash_lock retourne 1 si core1 est parque (OK pour la flash), 0 sinon
// (ne PAS toucher a la flash dans ce cas).
int  bb_flash_lock(void);
void bb_flash_unlock(void);

// flags poses dans le callback TCP, traites dans la boucle principale (serveur_tcp)
extern volatile int req_log_erase;
extern volatile int req_log_dump;

// CRC16-CCITT (init 0xFFFF, poly 0x1021) â€” partage blackbox / macro
static inline uint16_t bb_crc16(const uint8_t *d, size_t n) {
    uint16_t c = 0xFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= (uint16_t)((uint16_t)d[i] << 8);
        for (int k = 0; k < 8; k++)
            c = (c & 0x8000u) ? (uint16_t)((c << 1) ^ 0x1021u) : (uint16_t)(c << 1);
    }
    return c;
}
=======
// blackbox.h â€” black box en flash : ring buffer dans 0x1E0000..0x1EFFFF (64 Ko).
//
// Layout (ne touche PAS aux meta OTA 0x1FE000/0x1FF000 ni au secteur config 0x1F0000) :
//   0x1E0000..0x1EEFFF  ring : 15 secteurs de 4 Ko
//     - page 0 de chaque secteur = header (magic 'BBH1', seq, crc16)
//     - pages 1..15 = 15 x 4 records de 64 o  (60 records / secteur)
//   0x1EF000..0x1EFFFF  secteur reserve aux macros (voir macro.c)
//
// Enregistrement toutes les 100 ms dans la boucle principale (bb_tick, JAMAIS
// dans un callback lwIP). Ecriture par pages de 256 o ; erase du secteur suivant
// quand le courant est plein (ring). Pendant erase/program : core1 parque EN RAM
// (bb_flash_lock/unlock) + watchdog nourri + cyw43_arch_poll() pompe.
//
// Commandes TCP (voir net.c) : log start / log stop / log dump / log erase / log status.
#pragma once
#include <stdint.h>
#include <stddef.h>

#define BB_PERIOD_US   100000u   // periode d'enregistrement : 100 ms
#define BB_NSECT       15        // secteurs du ring (0x1E0000..0x1EEFFF)
#define BB_BASE        0x1E0000u // debut du bloc black box
#define BB_MACRO_OFF   0x1EF000u // secteur macros (dernier secteur du bloc 64 Ko)

void bb_init(void);                 // scan flash au boot (lecture XIP), trouve la tete d'ecriture
void bb_tick(void);                 // boucle principale : 1 record / 100 ms si actif
int  bb_start(void);                // active l'enregistrement ; 0 ok, -1 deja actif
int  bb_stop(void);                 // desactive ; retourne nb records de la session
void bb_status_line(char *buf, size_t n);
int  bb_erase_all(void);            // boucle principale ONLY (park core1 + erase 15 secteurs) ; retourne nb secteurs effaces
void bb_dump_start(void);           // demarre le dump (etat interne)
void bb_dump_tick(void);            // boucle principale : envoie "log ..." par paquets puis "log_end"
void bb_dump_stop(void);            // annule un dump en cours (client perdu)
int  bb_is_active(void);
int  bb_is_dumping(void);

// park core1 EN RAM pour une operation flash (partage avec macro.c) :
// park_zero_motors=0 -> la consigne moteur est conservee (programmation courte).
// bb_flash_lock retourne 1 si core1 est parque (OK pour la flash), 0 sinon
// (ne PAS toucher a la flash dans ce cas).
int  bb_flash_lock(void);
void bb_flash_unlock(void);

// flags poses dans le callback TCP, traites dans la boucle principale (serveur_tcp)
extern volatile int req_log_erase;
extern volatile int req_log_dump;

// CRC16-CCITT (init 0xFFFF, poly 0x1021) â€” partage blackbox / macro
static inline uint16_t bb_crc16(const uint8_t *d, size_t n) {
    uint16_t c = 0xFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= (uint16_t)((uint16_t)d[i] << 8);
        for (int k = 0; k < 8; k++)
            c = (c & 0x8000u) ? (uint16_t)((c << 1) ^ 0x1021u) : (uint16_t)(c << 1);
    }
    return c;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
