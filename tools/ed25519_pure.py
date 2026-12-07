<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ed25519_pure.py â€” Ed25519 (RFC 8032) en Python 3.12 STDIB UNIQUEMENT.

Aucun paquet externe : hashlib (stdlib) fournit SHA-512 ; toute la geometrie
de la courbe (arithmetique de champ mod p = 2^255-19, additions de points,
multiplication scalaire) est ecrite ici en entiers Python natifs.

Usage comme module :
    from ed25519_pure import keypair, sign, verify, sha512
    sk, pk = keypair()                 # sk: 32 octets (seed), pk: 32 octets
    sig = sign(sk, msg)                # 64 octets
    assert verify(pk, msg, sig)

En ligne de commande, delegue a sign_ota.py.
"""

import hashlib
import os

# ---- constantes RFC 8032 ----
p = 2**255 - 19                                            # champ premier
L = 2**252 + 27742317777372353535851937790883648493        # ordre du groupe
d = (-121665 * pow(121666, p - 2, p)) % p                  # courbe : -x^2+y^2 = 1 + d x^2 y^2


def sha512(m: bytes) -> bytes:
    return hashlib.sha512(m).digest()


def _inv(x: int) -> int:
    return pow(x, p - 2, p)


# point = (x, y) tuple ; identite = (0, 1)
def _edwards_add(P, Q):
    x1, y1 = P
    x2, y2 = Q
    # formules d'addition tordues (a = -1), completes pour ed25519 :
    # x3 = (x1 y2 + x2 y1) / (1 + d x1 x2 y1 y2)
    # y3 = (y1 y2 + x1 x2) / (1 - d x1 x2 y1 y2)
    x3 = (x1 * y2 + x2 * y1) * _inv(1 + d * x1 * x2 * y1 * y2) % p
    y3 = (y1 * y2 + x1 * x2) * _inv(1 - d * x1 * x2 * y1 * y2) % p
    return (x3, y3)


def _edwards_double(P):
    return _edwards_add(P, P)


def _scalarmult(P, e: int):
    if e % L == 0 or P == (0, 1):
        return (0, 1)
    Q = (0, 1)
    R = P
    while e > 0:
        if e & 1:
            Q = _edwards_add(Q, R)
        R = _edwards_double(R)
        e >>= 1
    return Q


def _recover_x(y: int, sign: int):
    if y >= p:
        return None
    x2 = (y * y - 1) * _inv(d * y * y + 1) % p
    if x2 == 0:
        if sign:
            return None
        return 0
    # p % 8 == 5 : racine via x = (x2)^((p+3)/8), ajuste avec sqrt(-1)
    x = pow(x2, (p + 3) // 8, p)
    if (x * x - x2) % p != 0:
        x = x * pow(2, (p - 1) // 4, p) % p
    if (x * x - x2) % p != 0:
        return None
    if (x & 1) != sign:
        x = p - x
    return x


# point de base : y = 4/5, x pair
_By = 4 * _inv(5) % p
_Bx = _recover_x(_By, 0)
B = (_Bx, _By)


def _point_compress(P) -> bytes:
    x, y = P
    return (y | ((x & 1) << 255)).to_bytes(32, "little")


def _point_decompress(s: bytes):
    if len(s) != 32:
        return None
    y = int.from_bytes(s, "little")
    sign = y >> 255
    y &= (1 << 255) - 1
    x = _recover_x(y, sign)
    if x is None:
        return None
    return (x, y)


def _hint(m: bytes) -> int:
    return int.from_bytes(sha512(m), "little")


def keypair(seed: bytes = None):
    """Retourne (sk, pk) : sk = seed 32 octets (aleatoire si None)."""
    if seed is None:
        seed = os.urandom(32)
    if len(seed) != 32:
        raise ValueError("seed = 32 octets")
    h = sha512(seed)
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    pk = _point_compress(_scalarmult(B, a))
    return seed, pk


def pubkey(sk: bytes) -> bytes:
    h = sha512(sk)
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    return _point_compress(_scalarmult(B, a))


def sign(sk: bytes, msg: bytes) -> bytes:
    """Signature Ed25519 (64 octets) de msg avec la cle secrete sk (seed 32 o)."""
    h = sha512(sk)
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    prefix = h[32:]
    pk = _point_compress(_scalarmult(B, a))
    r = _hint(prefix + msg) % L
    R = _point_compress(_scalarmult(B, r))
    k = _hint(R + pk + msg) % L
    S = (r + k * a) % L
    return R + S.to_bytes(32, "little")


def verify(pk: bytes, msg: bytes, sig: bytes) -> bool:
    """Verification Ed25519 : True si sig est une signature valide de msg par pk."""
    if len(pk) != 32 or len(sig) != 64:
        return False
    R = sig[:32]
    S = int.from_bytes(sig[32:], "little")
    if S >= L:
        return False
    A = _point_decompress(pk)
    if A is None:
        return False
    k = _hint(R + pk + msg) % L
    # [S]B == R + [k]A  ?
    left = _scalarmult(B, S)
    right = _edwards_add(_point_decompress(R), _scalarmult(A, k))
    if _point_decompress(R) is None:
        return False
    return _point_compress(left) == _point_compress(right)


# ---- auto-test RFC 8032 (vecteur de test 1, message vide) ----
def _selftest():
    sk = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    pk = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
    msg = b""
    sig = bytes.fromhex(
        "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
        "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b")
    assert pubkey(sk) == pk, "pubkey KO"
    assert sign(sk, msg) == sig, "sign KO"
    assert verify(pk, msg, sig), "verify KO"
    assert not verify(pk, b"x", sig), "verify altere KO"
    # vecteur 2 (message 0x72)
    sk2 = bytes.fromhex("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb")
    pk2 = bytes.fromhex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c")
    msg2 = bytes([0x72])
    sig2 = bytes.fromhex(
        "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
        "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00")
    assert pubkey(sk2) == pk2 and sign(sk2, msg2) == sig2 and verify(pk2, msg2, sig2)
    print("ed25519_pure: auto-test RFC 8032 OK (vecteurs 1 et 2, sign+verify)")


if __name__ == "__main__":
    _selftest()
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ed25519_pure.py â€” Ed25519 (RFC 8032) en Python 3.12 STDIB UNIQUEMENT.

Aucun paquet externe : hashlib (stdlib) fournit SHA-512 ; toute la geometrie
de la courbe (arithmetique de champ mod p = 2^255-19, additions de points,
multiplication scalaire) est ecrite ici en entiers Python natifs.

Usage comme module :
    from ed25519_pure import keypair, sign, verify, sha512
    sk, pk = keypair()                 # sk: 32 octets (seed), pk: 32 octets
    sig = sign(sk, msg)                # 64 octets
    assert verify(pk, msg, sig)

En ligne de commande, delegue a sign_ota.py.
"""

import hashlib
import os

# ---- constantes RFC 8032 ----
p = 2**255 - 19                                            # champ premier
L = 2**252 + 27742317777372353535851937790883648493        # ordre du groupe
d = (-121665 * pow(121666, p - 2, p)) % p                  # courbe : -x^2+y^2 = 1 + d x^2 y^2


def sha512(m: bytes) -> bytes:
    return hashlib.sha512(m).digest()


def _inv(x: int) -> int:
    return pow(x, p - 2, p)


# point = (x, y) tuple ; identite = (0, 1)
def _edwards_add(P, Q):
    x1, y1 = P
    x2, y2 = Q
    # formules d'addition tordues (a = -1), completes pour ed25519 :
    # x3 = (x1 y2 + x2 y1) / (1 + d x1 x2 y1 y2)
    # y3 = (y1 y2 + x1 x2) / (1 - d x1 x2 y1 y2)
    x3 = (x1 * y2 + x2 * y1) * _inv(1 + d * x1 * x2 * y1 * y2) % p
    y3 = (y1 * y2 + x1 * x2) * _inv(1 - d * x1 * x2 * y1 * y2) % p
    return (x3, y3)


def _edwards_double(P):
    return _edwards_add(P, P)


def _scalarmult(P, e: int):
    if e % L == 0 or P == (0, 1):
        return (0, 1)
    Q = (0, 1)
    R = P
    while e > 0:
        if e & 1:
            Q = _edwards_add(Q, R)
        R = _edwards_double(R)
        e >>= 1
    return Q


def _recover_x(y: int, sign: int):
    if y >= p:
        return None
    x2 = (y * y - 1) * _inv(d * y * y + 1) % p
    if x2 == 0:
        if sign:
            return None
        return 0
    # p % 8 == 5 : racine via x = (x2)^((p+3)/8), ajuste avec sqrt(-1)
    x = pow(x2, (p + 3) // 8, p)
    if (x * x - x2) % p != 0:
        x = x * pow(2, (p - 1) // 4, p) % p
    if (x * x - x2) % p != 0:
        return None
    if (x & 1) != sign:
        x = p - x
    return x


# point de base : y = 4/5, x pair
_By = 4 * _inv(5) % p
_Bx = _recover_x(_By, 0)
B = (_Bx, _By)


def _point_compress(P) -> bytes:
    x, y = P
    return (y | ((x & 1) << 255)).to_bytes(32, "little")


def _point_decompress(s: bytes):
    if len(s) != 32:
        return None
    y = int.from_bytes(s, "little")
    sign = y >> 255
    y &= (1 << 255) - 1
    x = _recover_x(y, sign)
    if x is None:
        return None
    return (x, y)


def _hint(m: bytes) -> int:
    return int.from_bytes(sha512(m), "little")


def keypair(seed: bytes = None):
    """Retourne (sk, pk) : sk = seed 32 octets (aleatoire si None)."""
    if seed is None:
        seed = os.urandom(32)
    if len(seed) != 32:
        raise ValueError("seed = 32 octets")
    h = sha512(seed)
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    pk = _point_compress(_scalarmult(B, a))
    return seed, pk


def pubkey(sk: bytes) -> bytes:
    h = sha512(sk)
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    return _point_compress(_scalarmult(B, a))


def sign(sk: bytes, msg: bytes) -> bytes:
    """Signature Ed25519 (64 octets) de msg avec la cle secrete sk (seed 32 o)."""
    h = sha512(sk)
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    prefix = h[32:]
    pk = _point_compress(_scalarmult(B, a))
    r = _hint(prefix + msg) % L
    R = _point_compress(_scalarmult(B, r))
    k = _hint(R + pk + msg) % L
    S = (r + k * a) % L
    return R + S.to_bytes(32, "little")


def verify(pk: bytes, msg: bytes, sig: bytes) -> bool:
    """Verification Ed25519 : True si sig est une signature valide de msg par pk."""
    if len(pk) != 32 or len(sig) != 64:
        return False
    R = sig[:32]
    S = int.from_bytes(sig[32:], "little")
    if S >= L:
        return False
    A = _point_decompress(pk)
    if A is None:
        return False
    k = _hint(R + pk + msg) % L
    # [S]B == R + [k]A  ?
    left = _scalarmult(B, S)
    right = _edwards_add(_point_decompress(R), _scalarmult(A, k))
    if _point_decompress(R) is None:
        return False
    return _point_compress(left) == _point_compress(right)


# ---- auto-test RFC 8032 (vecteur de test 1, message vide) ----
def _selftest():
    sk = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    pk = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
    msg = b""
    sig = bytes.fromhex(
        "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
        "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b")
    assert pubkey(sk) == pk, "pubkey KO"
    assert sign(sk, msg) == sig, "sign KO"
    assert verify(pk, msg, sig), "verify KO"
    assert not verify(pk, b"x", sig), "verify altere KO"
    # vecteur 2 (message 0x72)
    sk2 = bytes.fromhex("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb")
    pk2 = bytes.fromhex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c")
    msg2 = bytes([0x72])
    sig2 = bytes.fromhex(
        "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
        "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00")
    assert pubkey(sk2) == pk2 and sign(sk2, msg2) == sig2 and verify(pk2, msg2, sig2)
    print("ed25519_pure: auto-test RFC 8032 OK (vecteurs 1 et 2, sign+verify)")


if __name__ == "__main__":
    _selftest()
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
