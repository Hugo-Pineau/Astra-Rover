<<<<<<< HEAD
// ed25519.c â€” Ed25519 (RFC 8032) verify-only + SHA-512, C11 pur, standalone
// (aucune dependance pico/lwIP : compilable directement en test host).
//
// Choix d'implementation : champ GF(p) en "gros entiers" 8 limbs de 32 bits
// (uint64 en intermediaire), reduction mod p = 2^255-19 par pliage (2^256 == 38 mod p).
// Lent mais simple et sur ; sur Cortex-M0+ une verification complete coute de
// l'ordre de 10-30 ms (2 multiplications scalaires), appelee UNE SEULE fois par
// OTA, dans la boucle principale (jamais dans un callback lwIP).
//
// Points en coordonnees etendues (X:Y:Z:T), a = -1 : pour ed25519 (a carre mod p,
// d non carre) les formules d'addition tordues sont COMPLETES -> doubling = add(P,P)
// et l'identite (0:1:1:0) fonctionnent sans cas particulier.
//
// Constantes (SHA512_IV/K, ED_D/L/SQRTM1/BY) generees par tools/gen_consts.py.
#include "ed25519.h"
#include "ed25519_consts.h"
#include <string.h>

// ============================== SHA-512 ==============================

static uint64_t ror64(uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }

static void sha512_block(sha512_ctx *c, const uint8_t *p) {
    uint64_t w[80];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint64_t)p[8*i] << 56) | ((uint64_t)p[8*i+1] << 48) | ((uint64_t)p[8*i+2] << 40) |
               ((uint64_t)p[8*i+3] << 32) | ((uint64_t)p[8*i+4] << 24) | ((uint64_t)p[8*i+5] << 16) |
               ((uint64_t)p[8*i+6] << 8) | (uint64_t)p[8*i+7];
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = ror64(w[i-15], 1) ^ ror64(w[i-15], 8) ^ (w[i-15] >> 7);
        uint64_t s1 = ror64(w[i-2], 19) ^ ror64(w[i-2], 61) ^ (w[i-2] >> 6);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint64_t a = c->h[0], b = c->h[1], cc = c->h[2], d = c->h[3];
    uint64_t e = c->h[4], f = c->h[5], g = c->h[6], h = c->h[7];
    for (int i = 0; i < 80; i++) {
        uint64_t S1 = ror64(e, 14) ^ ror64(e, 18) ^ ror64(e, 41);
        uint64_t ch = (e & f) ^ (~e & g);
        uint64_t t1 = h + S1 + ch + SHA512_K[i] + w[i];
        uint64_t S0 = ror64(a, 28) ^ ror64(a, 34) ^ ror64(a, 39);
        uint64_t mj = (a & b) ^ (a & cc) ^ (b & cc);
        uint64_t t2 = S0 + mj;
        h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d;
    c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}

void sha512_init(sha512_ctx *c) {
    memcpy(c->h, SHA512_IV, sizeof c->h);
    c->buflen = 0; c->len_lo = 0; c->len_hi = 0;
}

void sha512_update(sha512_ctx *c, const uint8_t *d, size_t n) {
    uint64_t add = (uint64_t)n * 8;
    c->len_lo += add;
    if (c->len_lo < add) c->len_hi++;
    while (n > 0) {
        size_t take = 128 - c->buflen; if (take > n) take = n;
        memcpy(c->buf + c->buflen, d, take);
        c->buflen += take; d += take; n -= take;
        if (c->buflen == 128) { sha512_block(c, c->buf); c->buflen = 0; }
    }
}

void sha512_final(sha512_ctx *c, uint8_t out[64]) {
    uint64_t lo = c->len_lo, hi = c->len_hi;
    c->buf[c->buflen++] = 0x80;
    if (c->buflen > 112) {
        memset(c->buf + c->buflen, 0, 128 - c->buflen);
        sha512_block(c, c->buf);
        c->buflen = 0;
    }
    memset(c->buf + c->buflen, 0, 112 - c->buflen);
    for (int i = 0; i < 8; i++) c->buf[112 + i] = (uint8_t)(hi >> (56 - 8 * i));
    for (int i = 0; i < 8; i++) c->buf[120 + i] = (uint8_t)(lo >> (56 - 8 * i));
    sha512_block(c, c->buf);
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++)
            out[8*i + j] = (uint8_t)(c->h[i] >> (56 - 8 * j));
}

void sha512(const uint8_t *d, size_t n, uint8_t out[64]) {
    sha512_ctx c; sha512_init(&c); sha512_update(&c, d, n); sha512_final(&c, out);
}

// ====================== champ GF(p), p = 2^255-19 ======================
// fe = 8 limbs uint32_t little-endian ; invariant : valeur < p en sortie d'op.

typedef uint32_t fe[8];

static const fe P_LE = {   // p little-endian
    0xffffffedu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0x7fffffffu
};
static const fe FE_ONE = { 1, 0, 0, 0, 0, 0, 0, 0 };
static const fe FE_ZERO = { 0, 0, 0, 0, 0, 0, 0, 0 };

static int fe_geq_p(const fe a) {
    for (int i = 7; i >= 0; i--)
        if (a[i] != P_LE[i]) return a[i] > P_LE[i];
    return 1;
}

static void fe_sub_p(fe a) {
    uint64_t borrow = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] - P_LE[i] - borrow;
        a[i] = (uint32_t)v;
        borrow = (v >> 63) & 1u;
    }
}

static void fe_add(fe out, const fe a, const fe b) {
    uint64_t c = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] + b[i] + c;
        out[i] = (uint32_t)v; c = v >> 32;
    }
    // a,b < p => a+b < 2p < 2^256 : pas de retenue ; reduit si >= p
    if (c || fe_geq_p(out)) fe_sub_p(out);
}

static void fe_sub(fe out, const fe a, const fe b) {
    uint64_t borrow = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] - b[i] - borrow;
        out[i] = (uint32_t)v;
        borrow = (v >> 63) & 1u;
    }
    if (borrow) {   // a-b < 0 => +p (a,b < p : une fois suffit)
        uint64_t c = 0;
        for (int i = 0; i < 8; i++) {
            uint64_t v = (uint64_t)out[i] + P_LE[i] + c;
            out[i] = (uint32_t)v; c = v >> 32;
        }
    }
}

static void fe_copy(fe out, const fe a) { memcpy(out, a, sizeof(fe)); }

static int fe_iszero(const fe a) {
    uint32_t o = 0;
    for (int i = 0; i < 8; i++) o |= a[i];
    return o == 0;
}

// reduction d'un produit 512 bits (16 limbs) mod p : 2^256 == 38 (mod p)
static void fe_reduce512(fe out, const uint32_t a[16]) {
    uint32_t r[8];
    uint64_t c = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] + 38ULL * a[i + 8] + c;
        r[i] = (uint32_t)v; c = v >> 32;
    }
    for (int rep = 0; rep < 2 && c; rep++) {   // replie la retenue (2^256 == 38)
        uint64_t v = (uint64_t)r[0] + 38ULL * c;
        r[0] = (uint32_t)v; c = v >> 32;
        for (int i = 1; c && i < 8; i++) {
            v = (uint64_t)r[i] + c; r[i] = (uint32_t)v; c = v >> 32;
        }
    }
    while (fe_geq_p(r)) fe_sub_p(r);   // r < 2^256 < 2p + 38 : au plus 2 soustractions
    memcpy(out, r, sizeof(fe));
}

static void fe_mul(fe out, const fe a, const fe b) {
    uint32_t r[16] = {0};
    for (int i = 0; i < 8; i++) {
        uint64_t carry = 0;
        for (int j = 0; j < 8; j++) {
            uint64_t cur = (uint64_t)a[i] * b[j] + r[i + j] + carry;   // <= 2^64-1 : tient
            r[i + j] = (uint32_t)cur;
            carry = cur >> 32;
        }
        int k = i + 8;
        while (carry) {
            uint64_t cur = (uint64_t)r[k] + carry;
            r[k] = (uint32_t)cur;
            carry = cur >> 32;
            k++;
        }
    }
    fe_reduce512(out, r);
}

static void fe_sq(fe out, const fe a) { fe_mul(out, a, a); }

static void fe_frombytes(fe out, const uint8_t s[32]) {
    for (int i = 0; i < 8; i++)
        out[i] = (uint32_t)s[4*i] | ((uint32_t)s[4*i+1] << 8) |
                 ((uint32_t)s[4*i+2] << 16) | ((uint32_t)s[4*i+3] << 24);
    out[7] &= 0x7fffffffu;   // bit de signe masque (traite a part)
    if (fe_geq_p(out)) fe_sub_p(out);
}

static void fe_tobytes(uint8_t s[32], const fe a) {
    for (int i = 0; i < 8; i++) {
        s[4*i]   = (uint8_t)a[i];
        s[4*i+1] = (uint8_t)(a[i] >> 8);
        s[4*i+2] = (uint8_t)(a[i] >> 16);
        s[4*i+3] = (uint8_t)(a[i] >> 24);
    }
}

static int fe_eq(const fe a, const fe b) {
    uint8_t x[32], y[32];
    fe_tobytes(x, a); fe_tobytes(y, b);
    return memcmp(x, y, 32) == 0;
}

static void fe_neg(fe out, const fe a) { fe_sub(out, FE_ZERO, a); }

// out = base^exp mod p, exp en 32 octets little-endian
static void fe_pow(fe out, const fe base, const uint8_t exp[32]) {
    fe result;
    fe_copy(result, FE_ONE);
    for (int i = 255; i >= 0; i--) {
        fe_sq(result, result);
        if ((exp[i / 8] >> (i % 8)) & 1) fe_mul(result, result, base);
    }
    fe_copy(out, result);
}

static void fe_inv(fe out, const fe a) {
    static const uint8_t PM2[32] = {   // p-2, LE
        0xeb, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f };
    fe_pow(out, a, PM2);
}

// ====================== groupe ed25519 (coordonnees etendues) ======================

typedef struct { fe X, Y, Z, T; } ge;

static const uint8_t EXP_PM5D8[32] = {   // (p-5)/8, LE
    0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x0f };

// addition tordue complete (a = -1) : marche aussi pour doubling et identite
static void ge_add(ge *out, const ge *p, const ge *q) {
    fe d_;
    fe_frombytes(d_, ED_D);
    fe t1, t2, a, b, c, dd, e, f, g, h;
    fe_sub(t1, p->Y, p->X); fe_sub(t2, q->Y, q->X); fe_mul(a, t1, t2);   // A = (Y1-X1)(Y2-X2)
    fe_add(t1, p->Y, p->X); fe_add(t2, q->Y, q->X); fe_mul(b, t1, t2);   // B = (Y1+X1)(Y2+X2)
    fe_mul(t1, p->T, q->T); fe_mul(t1, t1, d_); fe_add(c, t1, t1);       // C = 2 d T1 T2
    fe_mul(t1, p->Z, q->Z); fe_add(dd, t1, t1);                          // D = 2 Z1 Z2
    fe_sub(e, b, a);                                                     // E = B-A
    fe_sub(f, dd, c);                                                    // F = D-C
    fe_add(g, dd, c);                                                    // G = D+C
    fe_add(h, b, a);                                                     // H = B+A
    fe_mul(out->X, e, f);
    fe_mul(out->Y, g, h);
    fe_mul(out->T, e, h);
    fe_mul(out->Z, f, g);
}

static void ge_identity(ge *p) {
    fe_copy(p->X, FE_ZERO);
    fe_copy(p->Y, FE_ONE);
    fe_copy(p->Z, FE_ONE);
    fe_copy(p->T, FE_ZERO);
}

// decompression d'un point compresse ; retourne 1 si OK
static int ge_decompress(ge *out, const uint8_t s[32]) {
    uint8_t sign = s[31] >> 7;
    uint8_t yb[32];
    memcpy(yb, s, 32);
    yb[31] &= 0x7f;
    fe y, d_, u, v, x, t1, t2;
    fe_frombytes(y, yb);
    fe_frombytes(d_, ED_D);
    fe_sq(u, y); fe_sub(u, u, FE_ONE);                // u = y^2 - 1
    fe_sq(v, y); fe_mul(v, v, d_); fe_add(v, v, FE_ONE); // v = d y^2 + 1
    // x = u v^3 (u v^7)^((p-5)/8)
    fe_sq(t1, v);                    // v^2
    fe_mul(t2, t1, v);               // v^3
    fe_mul(x, u, t2);                // u v^3
    fe_mul(t1, t1, t2);              // v^5
    fe_mul(t2, t1, v); fe_mul(t2, t2, v);   // v^7
    fe_mul(t2, u, t2);               // u v^7
    fe_pow(t2, t2, EXP_PM5D8);
    fe_mul(x, x, t2);
    // check : v x^2 == u, sinon == -u (alors x *= sqrt(-1))
    fe_sq(t1, x); fe_mul(t1, t1, v); // v x^2
    if (!fe_eq(t1, u)) {
        fe nu; fe_neg(nu, u);
        if (!fe_eq(t1, nu)) return 0;
        fe sqm; fe_frombytes(sqm, ED_SQRTM1);
        fe_mul(x, x, sqm);
        fe_sq(t1, x); fe_mul(t1, t1, v);
        if (!fe_eq(t1, u)) return 0;
    }
    if (fe_iszero(x) && sign) return 0;
    uint8_t xb[32];
    fe_tobytes(xb, x);
    if ((xb[0] & 1) != sign) fe_neg(x, x);
    fe_copy(out->X, x);
    fe_copy(out->Y, y);
    fe_copy(out->Z, FE_ONE);
    fe_mul(out->T, x, y);
    return 1;
}

static void ge_tobytes(uint8_t s[32], const ge *p) {
    fe zi, x, y;
    fe_inv(zi, p->Z);
    fe_mul(x, p->X, zi);
    fe_mul(y, p->Y, zi);
    uint8_t yb[32], xb[32];
    fe_tobytes(yb, y);
    fe_tobytes(xb, x);
    memcpy(s, yb, 32);
    s[31] |= (uint8_t)((xb[0] & 1) << 7);
}

// multiplication scalaire (double-and-add MSB first) â€” verify only, aucun secret cote device
static void ge_scalarmult(ge *out, const ge *p, const uint8_t scalar[32]) {
    ge r;
    ge_identity(&r);
    for (int i = 255; i >= 0; i--) {
        ge_add(&r, &r, &r);
        if ((scalar[i / 8] >> (i % 8)) & 1) ge_add(&r, &r, p);
    }
    *out = r;
}

// ====================== reduction mod L (ordre du groupe) ======================
// 512-bit (big-endian digest) -> 256-bit mod L, division binaire bit a bit.
// L < 2^253 donc le reste tient dans 9 limbs de 32 bits.
static void mod_l(uint8_t out[32], const uint8_t digest[64]) {
    uint32_t L8[8];
    for (int i = 0; i < 8; i++)
        L8[i] = (uint32_t)ED_L[4*i] | ((uint32_t)ED_L[4*i+1] << 8) |
                ((uint32_t)ED_L[4*i+2] << 16) | ((uint32_t)ED_L[4*i+3] << 24);
    uint32_t r[9] = {0};
    // RFC 8032 : le digest est un entier LITTLE-ENDIAN (octet 0 = poids faible) :
    // on balaie du bit 511 (bit 7 de l'octet 63) au bit 0.
    for (int b = 63; b >= 0; b--) {
        for (int bit = 7; bit >= 0; bit--) {
            uint32_t carry = (uint32_t)((digest[b] >> bit) & 1);
            for (int i = 0; i < 9; i++) {
                uint32_t nc = r[i] >> 31;
                r[i] = (r[i] << 1) | carry;
                carry = nc;
            }
            int geq;
            if (r[8] != 0) geq = 1;
            else {
                geq = 1;
                for (int i = 7; i >= 0; i--)
                    if (r[i] != L8[i]) { geq = r[i] > L8[i]; break; }
            }
            if (geq) {   // invariant r < 2L avant, une soustraction suffit
                uint64_t borrow = 0;
                for (int i = 0; i < 8; i++) {
                    uint64_t v = (uint64_t)r[i] - L8[i] - borrow;
                    r[i] = (uint32_t)v;
                    borrow = (v >> 63) & 1u;
                }
                r[8] = (uint32_t)(r[8] - borrow);
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        out[4*i]   = (uint8_t)r[i];
        out[4*i+1] = (uint8_t)(r[i] >> 8);
        out[4*i+2] = (uint8_t)(r[i] >> 16);
        out[4*i+3] = (uint8_t)(r[i] >> 24);
    }
}

// ====================== verify Ed25519 ======================

int ed25519_verify(const uint8_t pub[32], const uint8_t *msg, size_t msglen, const uint8_t sig[64]) {
    // 1. S < L (sinon signature invalide)
    {
        int geq = 1;
        for (int i = 31; i >= 0; i--)
            if (sig[32 + i] != ED_L[i]) { geq = sig[32 + i] > ED_L[i]; break; }
        if (geq) return 0;
    }
    // 2. decompresse A (cle publique) et R (depuis la signature)
    ge A, R, kA, SB, sum;
    if (!ge_decompress(&A, pub)) return 0;
    if (!ge_decompress(&R, sig)) return 0;
    // 3. k = SHA-512(R || A || msg) mod L
    sha512_ctx c;
    uint8_t digest[64], k[32];
    sha512_init(&c);
    sha512_update(&c, sig, 32);
    sha512_update(&c, pub, 32);
    sha512_update(&c, msg, msglen);
    sha512_final(&c, digest);
    mod_l(k, digest);
    // 4. point de base B (y = 4/5, signe 0) puis check [S]B == R + [k]A
    ge B;
    if (!ge_decompress(&B, ED_BY)) return 0;
    ge_scalarmult(&kA, &A, k);
    ge_scalarmult(&SB, &B, sig + 32);
    ge_add(&sum, &R, &kA);
    uint8_t b1[32], b2[32];
    ge_tobytes(b1, &SB);
    ge_tobytes(b2, &sum);
    return memcmp(b1, b2, 32) == 0;
}
=======
// ed25519.c â€” Ed25519 (RFC 8032) verify-only + SHA-512, C11 pur, standalone
// (aucune dependance pico/lwIP : compilable directement en test host).
//
// Choix d'implementation : champ GF(p) en "gros entiers" 8 limbs de 32 bits
// (uint64 en intermediaire), reduction mod p = 2^255-19 par pliage (2^256 == 38 mod p).
// Lent mais simple et sur ; sur Cortex-M0+ une verification complete coute de
// l'ordre de 10-30 ms (2 multiplications scalaires), appelee UNE SEULE fois par
// OTA, dans la boucle principale (jamais dans un callback lwIP).
//
// Points en coordonnees etendues (X:Y:Z:T), a = -1 : pour ed25519 (a carre mod p,
// d non carre) les formules d'addition tordues sont COMPLETES -> doubling = add(P,P)
// et l'identite (0:1:1:0) fonctionnent sans cas particulier.
//
// Constantes (SHA512_IV/K, ED_D/L/SQRTM1/BY) generees par tools/gen_consts.py.
#include "ed25519.h"
#include "ed25519_consts.h"
#include <string.h>

// ============================== SHA-512 ==============================

static uint64_t ror64(uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }

static void sha512_block(sha512_ctx *c, const uint8_t *p) {
    uint64_t w[80];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint64_t)p[8*i] << 56) | ((uint64_t)p[8*i+1] << 48) | ((uint64_t)p[8*i+2] << 40) |
               ((uint64_t)p[8*i+3] << 32) | ((uint64_t)p[8*i+4] << 24) | ((uint64_t)p[8*i+5] << 16) |
               ((uint64_t)p[8*i+6] << 8) | (uint64_t)p[8*i+7];
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = ror64(w[i-15], 1) ^ ror64(w[i-15], 8) ^ (w[i-15] >> 7);
        uint64_t s1 = ror64(w[i-2], 19) ^ ror64(w[i-2], 61) ^ (w[i-2] >> 6);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint64_t a = c->h[0], b = c->h[1], cc = c->h[2], d = c->h[3];
    uint64_t e = c->h[4], f = c->h[5], g = c->h[6], h = c->h[7];
    for (int i = 0; i < 80; i++) {
        uint64_t S1 = ror64(e, 14) ^ ror64(e, 18) ^ ror64(e, 41);
        uint64_t ch = (e & f) ^ (~e & g);
        uint64_t t1 = h + S1 + ch + SHA512_K[i] + w[i];
        uint64_t S0 = ror64(a, 28) ^ ror64(a, 34) ^ ror64(a, 39);
        uint64_t mj = (a & b) ^ (a & cc) ^ (b & cc);
        uint64_t t2 = S0 + mj;
        h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d;
    c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}

void sha512_init(sha512_ctx *c) {
    memcpy(c->h, SHA512_IV, sizeof c->h);
    c->buflen = 0; c->len_lo = 0; c->len_hi = 0;
}

void sha512_update(sha512_ctx *c, const uint8_t *d, size_t n) {
    uint64_t add = (uint64_t)n * 8;
    c->len_lo += add;
    if (c->len_lo < add) c->len_hi++;
    while (n > 0) {
        size_t take = 128 - c->buflen; if (take > n) take = n;
        memcpy(c->buf + c->buflen, d, take);
        c->buflen += take; d += take; n -= take;
        if (c->buflen == 128) { sha512_block(c, c->buf); c->buflen = 0; }
    }
}

void sha512_final(sha512_ctx *c, uint8_t out[64]) {
    uint64_t lo = c->len_lo, hi = c->len_hi;
    c->buf[c->buflen++] = 0x80;
    if (c->buflen > 112) {
        memset(c->buf + c->buflen, 0, 128 - c->buflen);
        sha512_block(c, c->buf);
        c->buflen = 0;
    }
    memset(c->buf + c->buflen, 0, 112 - c->buflen);
    for (int i = 0; i < 8; i++) c->buf[112 + i] = (uint8_t)(hi >> (56 - 8 * i));
    for (int i = 0; i < 8; i++) c->buf[120 + i] = (uint8_t)(lo >> (56 - 8 * i));
    sha512_block(c, c->buf);
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++)
            out[8*i + j] = (uint8_t)(c->h[i] >> (56 - 8 * j));
}

void sha512(const uint8_t *d, size_t n, uint8_t out[64]) {
    sha512_ctx c; sha512_init(&c); sha512_update(&c, d, n); sha512_final(&c, out);
}

// ====================== champ GF(p), p = 2^255-19 ======================
// fe = 8 limbs uint32_t little-endian ; invariant : valeur < p en sortie d'op.

typedef uint32_t fe[8];

static const fe P_LE = {   // p little-endian
    0xffffffedu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0x7fffffffu
};
static const fe FE_ONE = { 1, 0, 0, 0, 0, 0, 0, 0 };
static const fe FE_ZERO = { 0, 0, 0, 0, 0, 0, 0, 0 };

static int fe_geq_p(const fe a) {
    for (int i = 7; i >= 0; i--)
        if (a[i] != P_LE[i]) return a[i] > P_LE[i];
    return 1;
}

static void fe_sub_p(fe a) {
    uint64_t borrow = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] - P_LE[i] - borrow;
        a[i] = (uint32_t)v;
        borrow = (v >> 63) & 1u;
    }
}

static void fe_add(fe out, const fe a, const fe b) {
    uint64_t c = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] + b[i] + c;
        out[i] = (uint32_t)v; c = v >> 32;
    }
    // a,b < p => a+b < 2p < 2^256 : pas de retenue ; reduit si >= p
    if (c || fe_geq_p(out)) fe_sub_p(out);
}

static void fe_sub(fe out, const fe a, const fe b) {
    uint64_t borrow = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] - b[i] - borrow;
        out[i] = (uint32_t)v;
        borrow = (v >> 63) & 1u;
    }
    if (borrow) {   // a-b < 0 => +p (a,b < p : une fois suffit)
        uint64_t c = 0;
        for (int i = 0; i < 8; i++) {
            uint64_t v = (uint64_t)out[i] + P_LE[i] + c;
            out[i] = (uint32_t)v; c = v >> 32;
        }
    }
}

static void fe_copy(fe out, const fe a) { memcpy(out, a, sizeof(fe)); }

static int fe_iszero(const fe a) {
    uint32_t o = 0;
    for (int i = 0; i < 8; i++) o |= a[i];
    return o == 0;
}

// reduction d'un produit 512 bits (16 limbs) mod p : 2^256 == 38 (mod p)
static void fe_reduce512(fe out, const uint32_t a[16]) {
    uint32_t r[8];
    uint64_t c = 0;
    for (int i = 0; i < 8; i++) {
        uint64_t v = (uint64_t)a[i] + 38ULL * a[i + 8] + c;
        r[i] = (uint32_t)v; c = v >> 32;
    }
    for (int rep = 0; rep < 2 && c; rep++) {   // replie la retenue (2^256 == 38)
        uint64_t v = (uint64_t)r[0] + 38ULL * c;
        r[0] = (uint32_t)v; c = v >> 32;
        for (int i = 1; c && i < 8; i++) {
            v = (uint64_t)r[i] + c; r[i] = (uint32_t)v; c = v >> 32;
        }
    }
    while (fe_geq_p(r)) fe_sub_p(r);   // r < 2^256 < 2p + 38 : au plus 2 soustractions
    memcpy(out, r, sizeof(fe));
}

static void fe_mul(fe out, const fe a, const fe b) {
    uint32_t r[16] = {0};
    for (int i = 0; i < 8; i++) {
        uint64_t carry = 0;
        for (int j = 0; j < 8; j++) {
            uint64_t cur = (uint64_t)a[i] * b[j] + r[i + j] + carry;   // <= 2^64-1 : tient
            r[i + j] = (uint32_t)cur;
            carry = cur >> 32;
        }
        int k = i + 8;
        while (carry) {
            uint64_t cur = (uint64_t)r[k] + carry;
            r[k] = (uint32_t)cur;
            carry = cur >> 32;
            k++;
        }
    }
    fe_reduce512(out, r);
}

static void fe_sq(fe out, const fe a) { fe_mul(out, a, a); }

static void fe_frombytes(fe out, const uint8_t s[32]) {
    for (int i = 0; i < 8; i++)
        out[i] = (uint32_t)s[4*i] | ((uint32_t)s[4*i+1] << 8) |
                 ((uint32_t)s[4*i+2] << 16) | ((uint32_t)s[4*i+3] << 24);
    out[7] &= 0x7fffffffu;   // bit de signe masque (traite a part)
    if (fe_geq_p(out)) fe_sub_p(out);
}

static void fe_tobytes(uint8_t s[32], const fe a) {
    for (int i = 0; i < 8; i++) {
        s[4*i]   = (uint8_t)a[i];
        s[4*i+1] = (uint8_t)(a[i] >> 8);
        s[4*i+2] = (uint8_t)(a[i] >> 16);
        s[4*i+3] = (uint8_t)(a[i] >> 24);
    }
}

static int fe_eq(const fe a, const fe b) {
    uint8_t x[32], y[32];
    fe_tobytes(x, a); fe_tobytes(y, b);
    return memcmp(x, y, 32) == 0;
}

static void fe_neg(fe out, const fe a) { fe_sub(out, FE_ZERO, a); }

// out = base^exp mod p, exp en 32 octets little-endian
static void fe_pow(fe out, const fe base, const uint8_t exp[32]) {
    fe result;
    fe_copy(result, FE_ONE);
    for (int i = 255; i >= 0; i--) {
        fe_sq(result, result);
        if ((exp[i / 8] >> (i % 8)) & 1) fe_mul(result, result, base);
    }
    fe_copy(out, result);
}

static void fe_inv(fe out, const fe a) {
    static const uint8_t PM2[32] = {   // p-2, LE
        0xeb, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f };
    fe_pow(out, a, PM2);
}

// ====================== groupe ed25519 (coordonnees etendues) ======================

typedef struct { fe X, Y, Z, T; } ge;

static const uint8_t EXP_PM5D8[32] = {   // (p-5)/8, LE
    0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x0f };

// addition tordue complete (a = -1) : marche aussi pour doubling et identite
static void ge_add(ge *out, const ge *p, const ge *q) {
    fe d_;
    fe_frombytes(d_, ED_D);
    fe t1, t2, a, b, c, dd, e, f, g, h;
    fe_sub(t1, p->Y, p->X); fe_sub(t2, q->Y, q->X); fe_mul(a, t1, t2);   // A = (Y1-X1)(Y2-X2)
    fe_add(t1, p->Y, p->X); fe_add(t2, q->Y, q->X); fe_mul(b, t1, t2);   // B = (Y1+X1)(Y2+X2)
    fe_mul(t1, p->T, q->T); fe_mul(t1, t1, d_); fe_add(c, t1, t1);       // C = 2 d T1 T2
    fe_mul(t1, p->Z, q->Z); fe_add(dd, t1, t1);                          // D = 2 Z1 Z2
    fe_sub(e, b, a);                                                     // E = B-A
    fe_sub(f, dd, c);                                                    // F = D-C
    fe_add(g, dd, c);                                                    // G = D+C
    fe_add(h, b, a);                                                     // H = B+A
    fe_mul(out->X, e, f);
    fe_mul(out->Y, g, h);
    fe_mul(out->T, e, h);
    fe_mul(out->Z, f, g);
}

static void ge_identity(ge *p) {
    fe_copy(p->X, FE_ZERO);
    fe_copy(p->Y, FE_ONE);
    fe_copy(p->Z, FE_ONE);
    fe_copy(p->T, FE_ZERO);
}

// decompression d'un point compresse ; retourne 1 si OK
static int ge_decompress(ge *out, const uint8_t s[32]) {
    uint8_t sign = s[31] >> 7;
    uint8_t yb[32];
    memcpy(yb, s, 32);
    yb[31] &= 0x7f;
    fe y, d_, u, v, x, t1, t2;
    fe_frombytes(y, yb);
    fe_frombytes(d_, ED_D);
    fe_sq(u, y); fe_sub(u, u, FE_ONE);                // u = y^2 - 1
    fe_sq(v, y); fe_mul(v, v, d_); fe_add(v, v, FE_ONE); // v = d y^2 + 1
    // x = u v^3 (u v^7)^((p-5)/8)
    fe_sq(t1, v);                    // v^2
    fe_mul(t2, t1, v);               // v^3
    fe_mul(x, u, t2);                // u v^3
    fe_mul(t1, t1, t2);              // v^5
    fe_mul(t2, t1, v); fe_mul(t2, t2, v);   // v^7
    fe_mul(t2, u, t2);               // u v^7
    fe_pow(t2, t2, EXP_PM5D8);
    fe_mul(x, x, t2);
    // check : v x^2 == u, sinon == -u (alors x *= sqrt(-1))
    fe_sq(t1, x); fe_mul(t1, t1, v); // v x^2
    if (!fe_eq(t1, u)) {
        fe nu; fe_neg(nu, u);
        if (!fe_eq(t1, nu)) return 0;
        fe sqm; fe_frombytes(sqm, ED_SQRTM1);
        fe_mul(x, x, sqm);
        fe_sq(t1, x); fe_mul(t1, t1, v);
        if (!fe_eq(t1, u)) return 0;
    }
    if (fe_iszero(x) && sign) return 0;
    uint8_t xb[32];
    fe_tobytes(xb, x);
    if ((xb[0] & 1) != sign) fe_neg(x, x);
    fe_copy(out->X, x);
    fe_copy(out->Y, y);
    fe_copy(out->Z, FE_ONE);
    fe_mul(out->T, x, y);
    return 1;
}

static void ge_tobytes(uint8_t s[32], const ge *p) {
    fe zi, x, y;
    fe_inv(zi, p->Z);
    fe_mul(x, p->X, zi);
    fe_mul(y, p->Y, zi);
    uint8_t yb[32], xb[32];
    fe_tobytes(yb, y);
    fe_tobytes(xb, x);
    memcpy(s, yb, 32);
    s[31] |= (uint8_t)((xb[0] & 1) << 7);
}

// multiplication scalaire (double-and-add MSB first) â€” verify only, aucun secret cote device
static void ge_scalarmult(ge *out, const ge *p, const uint8_t scalar[32]) {
    ge r;
    ge_identity(&r);
    for (int i = 255; i >= 0; i--) {
        ge_add(&r, &r, &r);
        if ((scalar[i / 8] >> (i % 8)) & 1) ge_add(&r, &r, p);
    }
    *out = r;
}

// ====================== reduction mod L (ordre du groupe) ======================
// 512-bit (big-endian digest) -> 256-bit mod L, division binaire bit a bit.
// L < 2^253 donc le reste tient dans 9 limbs de 32 bits.
static void mod_l(uint8_t out[32], const uint8_t digest[64]) {
    uint32_t L8[8];
    for (int i = 0; i < 8; i++)
        L8[i] = (uint32_t)ED_L[4*i] | ((uint32_t)ED_L[4*i+1] << 8) |
                ((uint32_t)ED_L[4*i+2] << 16) | ((uint32_t)ED_L[4*i+3] << 24);
    uint32_t r[9] = {0};
    // RFC 8032 : le digest est un entier LITTLE-ENDIAN (octet 0 = poids faible) :
    // on balaie du bit 511 (bit 7 de l'octet 63) au bit 0.
    for (int b = 63; b >= 0; b--) {
        for (int bit = 7; bit >= 0; bit--) {
            uint32_t carry = (uint32_t)((digest[b] >> bit) & 1);
            for (int i = 0; i < 9; i++) {
                uint32_t nc = r[i] >> 31;
                r[i] = (r[i] << 1) | carry;
                carry = nc;
            }
            int geq;
            if (r[8] != 0) geq = 1;
            else {
                geq = 1;
                for (int i = 7; i >= 0; i--)
                    if (r[i] != L8[i]) { geq = r[i] > L8[i]; break; }
            }
            if (geq) {   // invariant r < 2L avant, une soustraction suffit
                uint64_t borrow = 0;
                for (int i = 0; i < 8; i++) {
                    uint64_t v = (uint64_t)r[i] - L8[i] - borrow;
                    r[i] = (uint32_t)v;
                    borrow = (v >> 63) & 1u;
                }
                r[8] = (uint32_t)(r[8] - borrow);
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        out[4*i]   = (uint8_t)r[i];
        out[4*i+1] = (uint8_t)(r[i] >> 8);
        out[4*i+2] = (uint8_t)(r[i] >> 16);
        out[4*i+3] = (uint8_t)(r[i] >> 24);
    }
}

// ====================== verify Ed25519 ======================

int ed25519_verify(const uint8_t pub[32], const uint8_t *msg, size_t msglen, const uint8_t sig[64]) {
    // 1. S < L (sinon signature invalide)
    {
        int geq = 1;
        for (int i = 31; i >= 0; i--)
            if (sig[32 + i] != ED_L[i]) { geq = sig[32 + i] > ED_L[i]; break; }
        if (geq) return 0;
    }
    // 2. decompresse A (cle publique) et R (depuis la signature)
    ge A, R, kA, SB, sum;
    if (!ge_decompress(&A, pub)) return 0;
    if (!ge_decompress(&R, sig)) return 0;
    // 3. k = SHA-512(R || A || msg) mod L
    sha512_ctx c;
    uint8_t digest[64], k[32];
    sha512_init(&c);
    sha512_update(&c, sig, 32);
    sha512_update(&c, pub, 32);
    sha512_update(&c, msg, msglen);
    sha512_final(&c, digest);
    mod_l(k, digest);
    // 4. point de base B (y = 4/5, signe 0) puis check [S]B == R + [k]A
    ge B;
    if (!ge_decompress(&B, ED_BY)) return 0;
    ge_scalarmult(&kA, &A, k);
    ge_scalarmult(&SB, &B, sig + 32);
    ge_add(&sum, &R, &kA);
    uint8_t b1[32], b2[32];
    ge_tobytes(b1, &SB);
    ge_tobytes(b2, &sum);
    return memcmp(b1, b2, 32) == 0;
}
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
