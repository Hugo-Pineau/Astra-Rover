// ble_frag.h — decoupage d'une ligne en notifications BLE selon le MTU negocie.
//
// Pourquoi un fichier a part : c'est la SEULE logique critique du debit BLE
// (244 octets utiles par notification a MTU 247, 20 a MTU 23). Elle n'a AUCUNE
// dependance btstack ni materielle -> elle est compilee telle quelle par le test
// host tests/test_ble_frag.c (gcc mingw), qui verifie les bornes.
// ble.c utilise la meme implementation (une seule verite).
//
// Rappel ATT : une notification "Handle Value Notification" = opcode (1 o)
// + handle (2 o) + valeur -> la valeur utile maximale est MTU - 3.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"   // BLE_ATT_MTU_MAX

#define BLE_ATT_HEADER_SIZE   3u    // opcode (1) + handle (2)
// Valeur utile max d'une notification quand le MTU cible est negocie : 244.
#define BLE_NOTIFY_PAYLOAD_MAX ((size_t)(BLE_ATT_MTU_MAX - BLE_ATT_HEADER_SIZE))

// Taille d'un morceau pour un MTU donne :
//   mtu <= 23 (MTU par defaut, non negocie)  -> 20
//   23 < mtu < 247                          -> mtu - 3
//   mtu >= 247                              -> 244 (borne haute : on ne depasse
//                                              jamais BLE_ATT_MTU_MAX, meme si un
//                                              central negociait 517)
// Retourne 0 si mtu est absurde (<= 3) : l'appelant ne doit rien envoyer.
size_t ble_frag_chunk(size_t mtu);

// Iterateur de fragmentation d'une chaine (sans '\0' : la longueur est explicite).
typedef struct {
    const char *s;     // chaine source
    size_t      len;   // longueur utile
    size_t      off;   // offset du prochain morceau
    size_t      chunk; // taille max d'un morceau (calculee une fois)
} ble_frag_t;

// Initialise l'iterateur pour envoyer s[0..len[ avec un MTU donne.
void ble_frag_begin(ble_frag_t *f, const char *s, size_t len, size_t mtu);

// Renvoie le morceau suivant : 1 = *out/*n valides, 0 = plus rien a envoyer.
int ble_frag_next(ble_frag_t *f, const char **out, size_t *n);

// Nombre de notifications necessaires pour envoyer s[0..len[ a ce MTU (0 si len
// est nul ou si le MTU est inutilisable). Utile aux tests et aux diagnostics.
size_t ble_frag_count(size_t len, size_t mtu);
