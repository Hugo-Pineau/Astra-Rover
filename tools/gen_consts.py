<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genere les constantes C pour ed25519.c (SHA-512 IV/K, ed25519 d/L/sqrtm1/By,
paire de cles dev) + un fichier de vecteurs de test pour le harness host C."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ed25519_pure import p, L, d, B, keypair, sign, sha512, pubkey

def primes(n):
    ps, x = [], 2
    while len(ps) < n:
        if all(x % q for q in ps if q * q <= x):
            ps.append(x)
        x += 1
    return ps

def frac_bits(val, bits=64):
    """floor(frac(val) * 2^bits) pour val reel positif represente par un entier/ratio."""
    # val = num/den ; frac * 2^bits = (num*2^bits // den) mod 2^bits
    num, den = val
    return (num * (1 << bits)) // den % (1 << bits)

ps = primes(80)
IV = [frac_bits((q, 1) if False else ((q ** 0) and 0) or (0, 1), 0) for q in []]  # placeholder
# IV[i] = floor(frac(sqrt(prime_i)) * 2^64) = floor(sqrt(prime_i * 2^128)) mod 2^64
def isqrt_floor(n):
    x = n
    y = (x + 1) // 2
    while y < x:
        x = y
        y = (x + n // x) // 2
    return x
IV = [isqrt_floor(q << 128) % (1 << 64) for q in ps[:8]]
def icbrt_floor(n):
    x = 1 << ((n.bit_length() + 2) // 3 + 1)
    while True:
        y = (2 * x + n // (x * x)) // 3
        if y >= x:
            return x
        x = y
K = [icbrt_floor(q << 192) % (1 << 64) for q in ps]

def le32(v):
    return ", ".join("0x%02x" % b for b in (v % (1 << 256)).to_bytes(32, "little"))

HERE = os.path.dirname(os.path.abspath(__file__))
DST_C = os.path.join(HERE, "..", "firmware_c", "src", "ed25519_consts.h")
DST_TV = os.path.join(HERE, "test_vectors.h")
with open(DST_C, "w", encoding="utf-8") as f:
    f.write("// ed25519_consts.h â€” GENERE par tools/gen_consts.py (python 3.12 stdlib) â€” ne pas editer a la main.\n")
    f.write("// SHA-512 : IV = frac(sqrt(primi)) * 2^64, K = frac(cbrt(primi)) * 2^64 (80 premiers).\n")
    f.write("// Ed25519 : d = -121665/121666 mod p, L = ordre, sqrtm1 = 2^((p-1)/4), By = 4/5 (LE).\n#pragma once\n#include <stdint.h>\n\n")
    f.write("static const uint64_t SHA512_IV[8] = {\n")
    for i in range(0, 8, 4):
        f.write("    " + ", ".join("0x%016xULL" % v for v in IV[i:i+4]) + ("," if i < 4 else "") + "\n")
    f.write("};\n\nstatic const uint64_t SHA512_K[80] = {\n")
    for i in range(0, 80, 4):
        f.write("    " + ", ".join("0x%016xULL" % v for v in K[i:i+4]) + ("," if i < 76 else "") + "\n")
    f.write("};\n\n")
    f.write("static const uint8_t ED_D[32]      = { %s };\n" % le32(d))
    f.write("static const uint8_t ED_L[32]      = { %s };\n" % le32(L))
    sqrtm1 = pow(2, (p - 1) // 4, p)
    f.write("static const uint8_t ED_SQRTM1[32] = { %s };\n" % le32(sqrtm1))
    By = 4 * pow(5, p - 2, p) % p
    f.write("static const uint8_t ED_BY[32]     = { %s };\n" % le32(By))
print("ed25519_consts.h ecrit:", DST_C)

# paire de cles dev (A REMPLACER EN PROD â€” cle publique embarquee dans config.h)
sk, pk = keypair()
with open(os.path.join(HERE, "ota_dev_key.txt"), "w", encoding="utf-8") as f:
    f.write("# Cle Ed25519 de DEVELOPPEMENT generee pour le chantier q-otasign (build de test).\n")
    f.write("# NE PAS DEPLOYER TELLE QUELLE : regenerer une paire pour la prod et ne garder\n")
    f.write("# la cle PRIVEE que sur le PC de flash (jamais dans le firmware).\n")
    f.write("SK_HEX=" + sk.hex() + "\n")
    f.write("PK_HEX=" + pk.hex() + "\n")
print("DEV_SK=" + sk.hex())
print("DEV_PK=" + pk.hex())

# vecteurs de test pour le harness C : (pk, msg, sig) â€” RFC 8032 #1 + roundtrips dev
vecs = []
sk1 = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
pk1 = pubkey(sk1)
msg1 = b""
sig1 = sign(sk1, msg1)
vecs.append((pk1, msg1, sig1))
for i, m in enumerate([b"abc", b"x" * 1000, bytes(range(256))]):
    s = sign(sk, m)
    vecs.append((pk, m, s))
with open(DST_TV, "w", encoding="utf-8") as f:
    f.write("/* genere par tools/gen_consts.py â€” vecteurs Ed25519 (pk, msg, sig) */\n#pragma once\n")
    f.write("typedef struct { const char *pk_hex, *msg_hex, *sig_hex; } tv_t;\n")
    f.write("static const tv_t TV[] = {\n")
    for pkx, m, s in vecs:
        f.write('  { "%s", "%s", "%s" },\n' % (pkx.hex(), m.hex(), s.hex()))
    f.write("};\n#define TV_N %d\n" % len(vecs))
print("test_vectors.h ecrit (%d vecteurs)" % len(vecs))
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genere les constantes C pour ed25519.c (SHA-512 IV/K, ed25519 d/L/sqrtm1/By,
paire de cles dev) + un fichier de vecteurs de test pour le harness host C."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ed25519_pure import p, L, d, B, keypair, sign, sha512, pubkey

def primes(n):
    ps, x = [], 2
    while len(ps) < n:
        if all(x % q for q in ps if q * q <= x):
            ps.append(x)
        x += 1
    return ps

def frac_bits(val, bits=64):
    """floor(frac(val) * 2^bits) pour val reel positif represente par un entier/ratio."""
    # val = num/den ; frac * 2^bits = (num*2^bits // den) mod 2^bits
    num, den = val
    return (num * (1 << bits)) // den % (1 << bits)

ps = primes(80)
IV = [frac_bits((q, 1) if False else ((q ** 0) and 0) or (0, 1), 0) for q in []]  # placeholder
# IV[i] = floor(frac(sqrt(prime_i)) * 2^64) = floor(sqrt(prime_i * 2^128)) mod 2^64
def isqrt_floor(n):
    x = n
    y = (x + 1) // 2
    while y < x:
        x = y
        y = (x + n // x) // 2
    return x
IV = [isqrt_floor(q << 128) % (1 << 64) for q in ps[:8]]
def icbrt_floor(n):
    x = 1 << ((n.bit_length() + 2) // 3 + 1)
    while True:
        y = (2 * x + n // (x * x)) // 3
        if y >= x:
            return x
        x = y
K = [icbrt_floor(q << 192) % (1 << 64) for q in ps]

def le32(v):
    return ", ".join("0x%02x" % b for b in (v % (1 << 256)).to_bytes(32, "little"))

HERE = os.path.dirname(os.path.abspath(__file__))
DST_C = os.path.join(HERE, "..", "firmware_c", "src", "ed25519_consts.h")
DST_TV = os.path.join(HERE, "test_vectors.h")
with open(DST_C, "w", encoding="utf-8") as f:
    f.write("// ed25519_consts.h â€” GENERE par tools/gen_consts.py (python 3.12 stdlib) â€” ne pas editer a la main.\n")
    f.write("// SHA-512 : IV = frac(sqrt(primi)) * 2^64, K = frac(cbrt(primi)) * 2^64 (80 premiers).\n")
    f.write("// Ed25519 : d = -121665/121666 mod p, L = ordre, sqrtm1 = 2^((p-1)/4), By = 4/5 (LE).\n#pragma once\n#include <stdint.h>\n\n")
    f.write("static const uint64_t SHA512_IV[8] = {\n")
    for i in range(0, 8, 4):
        f.write("    " + ", ".join("0x%016xULL" % v for v in IV[i:i+4]) + ("," if i < 4 else "") + "\n")
    f.write("};\n\nstatic const uint64_t SHA512_K[80] = {\n")
    for i in range(0, 80, 4):
        f.write("    " + ", ".join("0x%016xULL" % v for v in K[i:i+4]) + ("," if i < 76 else "") + "\n")
    f.write("};\n\n")
    f.write("static const uint8_t ED_D[32]      = { %s };\n" % le32(d))
    f.write("static const uint8_t ED_L[32]      = { %s };\n" % le32(L))
    sqrtm1 = pow(2, (p - 1) // 4, p)
    f.write("static const uint8_t ED_SQRTM1[32] = { %s };\n" % le32(sqrtm1))
    By = 4 * pow(5, p - 2, p) % p
    f.write("static const uint8_t ED_BY[32]     = { %s };\n" % le32(By))
print("ed25519_consts.h ecrit:", DST_C)

# paire de cles dev (A REMPLACER EN PROD â€” cle publique embarquee dans config.h)
sk, pk = keypair()
with open(os.path.join(HERE, "ota_dev_key.txt"), "w", encoding="utf-8") as f:
    f.write("# Cle Ed25519 de DEVELOPPEMENT generee pour le chantier q-otasign (build de test).\n")
    f.write("# NE PAS DEPLOYER TELLE QUELLE : regenerer une paire pour la prod et ne garder\n")
    f.write("# la cle PRIVEE que sur le PC de flash (jamais dans le firmware).\n")
    f.write("SK_HEX=" + sk.hex() + "\n")
    f.write("PK_HEX=" + pk.hex() + "\n")
print("DEV_SK=" + sk.hex())
print("DEV_PK=" + pk.hex())

# vecteurs de test pour le harness C : (pk, msg, sig) â€” RFC 8032 #1 + roundtrips dev
vecs = []
sk1 = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
pk1 = pubkey(sk1)
msg1 = b""
sig1 = sign(sk1, msg1)
vecs.append((pk1, msg1, sig1))
for i, m in enumerate([b"abc", b"x" * 1000, bytes(range(256))]):
    s = sign(sk, m)
    vecs.append((pk, m, s))
with open(DST_TV, "w", encoding="utf-8") as f:
    f.write("/* genere par tools/gen_consts.py â€” vecteurs Ed25519 (pk, msg, sig) */\n#pragma once\n")
    f.write("typedef struct { const char *pk_hex, *msg_hex, *sig_hex; } tv_t;\n")
    f.write("static const tv_t TV[] = {\n")
    for pkx, m, s in vecs:
        f.write('  { "%s", "%s", "%s" },\n' % (pkx.hex(), m.hex(), s.hex()))
    f.write("};\n#define TV_N %d\n" % len(vecs))
print("test_vectors.h ecrit (%d vecteurs)" % len(vecs))
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
