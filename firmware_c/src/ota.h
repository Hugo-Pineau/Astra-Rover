<<<<<<< HEAD
// ota.h â€” OTA par WiFi (slot B + meta) et application au boot (slot A/BK).
// Toute la sequence flash s'execute en RAM (__no_inline_not_in_flash_func) :
// on ne retourne JAMAIS en flash apres avoir efface le slot A.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// A appeler au boot, watchdog arme et nourri : applique l'OTA en attente ou
// restaure le backup si A est corrompu. Ne retourne pas si elle reprogramme.
void ota_boot_check(void);

// Reception : ota_rx_begin valide la taille et arme l'effacement du slot B ;
// ota_rx_pump (boucle principale) efface secteur par secteur avec poll+watchdog,
// puis passe ota_mode=1 et envoie "ready". Jamais d'erase depuis un callback lwIP.
// Retourne 0 si ok, -1 si len invalide/trop grand.
int  ota_rx_begin(uint32_t len);
void ota_rx_pump(void);
void ota_abort(void);            // annule erase/reception en cours (client perdu)
int  ota_erasing_now(void);      // 1 si l'erase du slot B est en cours (pas encore "ready")

// Ingere n octets du flux binaire. Retourne 1 si l'image est finalisee
// (meta ecrite + "ok <crc>" envoye), 0 sinon.
int  ota_feed(const uint8_t *d, size_t n);

extern volatile int ota_mode;   // 1 = le flux TCP entrant est binaire (image OTA)

// Ligne "diag ..." (watchdog cause, ota_code scratch[1], meta OTA courante)
void ota_diag_line(char *buf, size_t n);

// ---- OTA signÃ©e Ed25519 (chantier q-otasign) ----
// "flashs <len> <sig_hex>" : pass 1 = l'image recue est SEULEMENT hashee
// (SHA-512, ota_hash_mode) â€” AUCUNE erase/ecriture flash tant que la signature
// n'est pas verifiee. A la fin de la pass 1, ota_hash_done=1 : la boucle
// principale appelle ota_verify_sig() ; si OK -> le flow OTA normal reprend
// (ota_rx_begin/erase slot B/"ready"/pass 2) ; si KO -> "ko badsig", slot B
// intact. Si OTA_ED25519_PUB est vide (desactive) : ota_sig_enabled()==0.
extern volatile int ota_hash_mode;   // 1 = pass 1 : flux binaire hashe seulement
extern volatile int ota_hash_done;   // 1 = pass 1 terminee, a verifier (boucle principale)

int  ota_sig_enabled(void);                          // 1 si OTA_ED25519_PUB defini (64 hex)
int  ota_rx_begin_sig(uint32_t len, const uint8_t sig[64]); // 0 ok, -1 len invalide, -2 sig desactivee
int  ota_feed_hash(const uint8_t *d, size_t n);      // hashe n octets ; 1 si pass 1 terminee
int  ota_verify_sig(void);                           // Ed25519 verify (boucle principale UNIQUEMENT) ; 1 ok
uint32_t ota_sig_pending_len(void);                  // len de la pass 1 en attente
=======
// ota.h â€” OTA par WiFi (slot B + meta) et application au boot (slot A/BK).
// Toute la sequence flash s'execute en RAM (__no_inline_not_in_flash_func) :
// on ne retourne JAMAIS en flash apres avoir efface le slot A.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// A appeler au boot, watchdog arme et nourri : applique l'OTA en attente ou
// restaure le backup si A est corrompu. Ne retourne pas si elle reprogramme.
void ota_boot_check(void);

// Reception : ota_rx_begin valide la taille et arme l'effacement du slot B ;
// ota_rx_pump (boucle principale) efface secteur par secteur avec poll+watchdog,
// puis passe ota_mode=1 et envoie "ready". Jamais d'erase depuis un callback lwIP.
// Retourne 0 si ok, -1 si len invalide/trop grand.
int  ota_rx_begin(uint32_t len);
void ota_rx_pump(void);
void ota_abort(void);            // annule erase/reception en cours (client perdu)
int  ota_erasing_now(void);      // 1 si l'erase du slot B est en cours (pas encore "ready")

// Ingere n octets du flux binaire. Retourne 1 si l'image est finalisee
// (meta ecrite + "ok <crc>" envoye), 0 sinon.
int  ota_feed(const uint8_t *d, size_t n);

extern volatile int ota_mode;   // 1 = le flux TCP entrant est binaire (image OTA)

// Ligne "diag ..." (watchdog cause, ota_code scratch[1], meta OTA courante)
void ota_diag_line(char *buf, size_t n);

// ---- OTA signÃ©e Ed25519 (chantier q-otasign) ----
// "flashs <len> <sig_hex>" : pass 1 = l'image recue est SEULEMENT hashee
// (SHA-512, ota_hash_mode) â€” AUCUNE erase/ecriture flash tant que la signature
// n'est pas verifiee. A la fin de la pass 1, ota_hash_done=1 : la boucle
// principale appelle ota_verify_sig() ; si OK -> le flow OTA normal reprend
// (ota_rx_begin/erase slot B/"ready"/pass 2) ; si KO -> "ko badsig", slot B
// intact. Si OTA_ED25519_PUB est vide (desactive) : ota_sig_enabled()==0.
extern volatile int ota_hash_mode;   // 1 = pass 1 : flux binaire hashe seulement
extern volatile int ota_hash_done;   // 1 = pass 1 terminee, a verifier (boucle principale)

int  ota_sig_enabled(void);                          // 1 si OTA_ED25519_PUB defini (64 hex)
int  ota_rx_begin_sig(uint32_t len, const uint8_t sig[64]); // 0 ok, -1 len invalide, -2 sig desactivee
int  ota_feed_hash(const uint8_t *d, size_t n);      // hashe n octets ; 1 si pass 1 terminee
int  ota_verify_sig(void);                           // Ed25519 verify (boucle principale UNIQUEMENT) ; 1 ok
uint32_t ota_sig_pending_len(void);                  // len de la pass 1 en attente
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
