<<<<<<< HEAD
// ed25519.h â€” Ed25519 (RFC 8032) VERIFY uniquement + SHA-512, C11 pur, standalone
// (aucune dependance pico/lwIP : compilable en test host directement).
//
// Usage OTA : on signe cote PC le digest SHA-512 de l'image (pre-hash) :
//   sig = Ed25519_sign(sk, SHA512(image))        (tools/sign_ota.py, python pur)
//   ok  = ed25519_verify(pub, SHA512(image), 64, sig)   (firmware, ici)
//
// L'API expose aussi le SHA-512 streaming (pass 1 de "flashs" : hash de l'image
// recue SANS aucune ecriture flash).
#pragma once
#include <stdint.h>
#include <stddef.h>

// ---- SHA-512 streaming ----
typedef struct {
    uint64_t h[8];
    uint8_t  buf[128];
    size_t   buflen;
    uint64_t len_lo, len_hi;   // longueur totale en bits (128-bit)
} sha512_ctx;

void sha512_init(sha512_ctx *c);
void sha512_update(sha512_ctx *c, const uint8_t *d, size_t n);
void sha512_final(sha512_ctx *c, uint8_t out[64]);
void sha512(const uint8_t *d, size_t n, uint8_t out[64]);   // one-shot

// ---- Ed25519 verify ----
// pub : cle publique 32 o (compressee) ; sig : 64 o (R||S) ; msg/msglen : message signe.
// Retourne 1 si la signature est valide, 0 sinon (S >= L, point non decompressible, ou equation non verifiee).
int ed25519_verify(const uint8_t pub[32], const uint8_t *msg, size_t msglen, const uint8_t sig[64]);
=======
// ed25519.h â€” Ed25519 (RFC 8032) VERIFY uniquement + SHA-512, C11 pur, standalone
// (aucune dependance pico/lwIP : compilable en test host directement).
//
// Usage OTA : on signe cote PC le digest SHA-512 de l'image (pre-hash) :
//   sig = Ed25519_sign(sk, SHA512(image))        (tools/sign_ota.py, python pur)
//   ok  = ed25519_verify(pub, SHA512(image), 64, sig)   (firmware, ici)
//
// L'API expose aussi le SHA-512 streaming (pass 1 de "flashs" : hash de l'image
// recue SANS aucune ecriture flash).
#pragma once
#include <stdint.h>
#include <stddef.h>

// ---- SHA-512 streaming ----
typedef struct {
    uint64_t h[8];
    uint8_t  buf[128];
    size_t   buflen;
    uint64_t len_lo, len_hi;   // longueur totale en bits (128-bit)
} sha512_ctx;

void sha512_init(sha512_ctx *c);
void sha512_update(sha512_ctx *c, const uint8_t *d, size_t n);
void sha512_final(sha512_ctx *c, uint8_t out[64]);
void sha512(const uint8_t *d, size_t n, uint8_t out[64]);   // one-shot

// ---- Ed25519 verify ----
// pub : cle publique 32 o (compressee) ; sig : 64 o (R||S) ; msg/msglen : message signe.
// Retourne 1 si la signature est valide, 0 sinon (S >= L, point non decompressible, ou equation non verifiee).
int ed25519_verify(const uint8_t pub[32], const uint8_t *msg, size_t msglen, const uint8_t sig[64]);
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
