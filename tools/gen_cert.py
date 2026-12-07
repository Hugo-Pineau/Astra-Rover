<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
gen_cert.py â€” genere le certificat + la cle prive EMBARQUES du canal TLS du rover
(option CMake ROVER_TLS, port 4243, altcp_tls + mbedTLS cote firmware).

Certificat AUTO-SIGNE, CN=astra-rover, courbe ECDSA P-256 (secp256r1),
valide 10 ans (3650 jours), encoded DER (binaire) pour mbedTLS :
  - src/tls_cert.h          : tableaux C `tls_cert_der[]` / `tls_key_der[]`
  - tools/astra-rover-cert.pem : le certificat en PEM (pour client_pc.py --cacert)
  - tools/astra-rover-key.pem  : la cle prive en PEM (reference / test local)

Deux moteurs de generation :
  1. openssl.exe si trouve (PATH ou chemins connus type anaconda) :
       openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 ...
     puis conversion DER (x509 -outform DER / ec -outform DER).
  2. sinon PYTHON PUR (stdlib uniquement) : ECDSA P-256 maison (multiplication
     de point affine + RFC6979 pour le nonce) + encodage DER/X.509 maison.
     Aucun paquet externe requis. Le resultat est strictement equivalent
     (meme structure de certificat, sha256WithECDSAEncryption).

Usage :
  python gen_cert.py                          # genere les 3 fichiers (outils par defaut)
  python gen_cert.py --force-pure-python      # force le moteur python pur (test)
  python gen_cert.py --days 3650 --cn astra-rover
  python gen_cert.py --out-header ../src/tls_cert.h --out-cert cert.pem --out-key key.pem

Verif rapide du cert genere (si openssl dispo) :
  openssl x509 -in astra-rover-cert.pem -noout -text
Test de bout en bout : lancer un serveur TLS python local avec cert/key PEM,
puis `python client_pc.py --host 127.0.0.1 --tls --cacert astra-rover-cert.pem --cmd ping`.
"""

import argparse
import base64
import datetime
import hashlib
import hmac
import os
import secrets
import shutil
import subprocess
import sys

# ---------------------------------------------------------------------------
# Courbe ECDSA P-256 (secp256r1) â€” moteur python pur
# ---------------------------------------------------------------------------
P = 0xFFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF
A = P - 3
B = 0x5AC635D8AA3A93E7B3EBBD55769886BC651D06B0CC53B0F63BCE3C3E27D2604B
GX = 0x6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296
GY = 0x4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5
N = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551


def _inv(x, m):
    return pow(x, m - 2, m) if m == P else pow(x, -1, m)


def _add(p1, p2):
    if p1 is None:
        return p2
    if p2 is None:
        return p1
    x1, y1 = p1
    x2, y2 = p2
    if x1 == x2 and (y1 + y2) % P == 0:
        return None
    if p1 == p2:
        l = (3 * x1 * x1 + A) * _inv(2 * y1, P) % P
    else:
        l = (y2 - y1) * _inv(x2 - x1, P) % P
    x3 = (l * l - x1 - x2) % P
    y3 = (l * (x1 - x3) - y1) % P
    return (x3, y3)


def _mul(k, point):
    r = None
    q = point
    while k:
        if k & 1:
            r = _add(r, q)
        q = _add(q, q)
        k >>= 1
    return r


def _rfc6979_k(priv, digest):
    """Nonce deterministe RFC6979 (HMAC-SHA256), 32 octets."""
    x = priv.to_bytes(32, "big")
    h1 = digest
    v = b"\x01" * 32
    k = b"\x00" * 32
    k = hmac.new(k, v + b"\x00" + x + h1, hashlib.sha256).digest()
    v = hmac.new(k, v, hashlib.sha256).digest()
    k = hmac.new(k, v + b"\x01" + x + h1, hashlib.sha256).digest()
    v = hmac.new(k, v, hashlib.sha256).digest()
    while True:
        v = hmac.new(k, v, hashlib.sha256).digest()
        cand = int.from_bytes(v, "big")
        if 1 <= cand < N:
            return cand
        k = hmac.new(k, v + b"\x00", hashlib.sha256).digest()
        v = hmac.new(k, v, hashlib.sha256).digest()


def ecdsa_sign(priv, msg):
    """ECDSA sur P-256, hash SHA-256 de msg. Retourne (r, s)."""
    z = int.from_bytes(hashlib.sha256(msg).digest(), "big")
    while True:
        k = _rfc6979_k(priv, hashlib.sha256(msg).digest())
        x, _ = _mul(k, (GX, GY))
        r = x % N
        if r == 0:
            continue
        s = (_inv(k, N) * (z + r * priv)) % N
        if s == 0:
            continue
        return r, s


# ---------------------------------------------------------------------------
# DER minimal
# ---------------------------------------------------------------------------
def der_len(n):
    if n < 0x80:
        return bytes([n])
    b = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return bytes([0x80 | len(b)]) + b


def tlv(tag, content):
    return bytes([tag]) + der_len(len(content)) + content


def der_seq(*items):
    return tlv(0x30, b"".join(items))


def der_set(*items):
    return tlv(0x31, b"".join(items))


def der_int(v):
    if v == 0:
        b = b"\x00"
    else:
        b = v.to_bytes((v.bit_length() + 7) // 8, "big")
        if b[0] & 0x80:
            b = b"\x00" + b
    return tlv(0x02, b)


def der_oid(dotted):
    parts = [int(x) for x in dotted.split(".")]
    out = bytes([parts[0] * 40 + parts[1]])
    for p in parts[2:]:
        chunk = [p & 0x7F]
        p >>= 7
        while p:
            chunk.append(0x80 | (p & 0x7F))
            p >>= 7
        out += bytes(reversed(chunk))
    return tlv(0x06, out)


def der_utf8(s):
    return tlv(0x0C, s.encode("utf-8"))


def der_utctime(dt):
    return tlv(0x17, dt.strftime("%y%m%d%H%M%SZ").encode("ascii"))


def der_bitstring(b):
    return tlv(0x03, b"\x00" + b)


def der_octetstring(b):
    return tlv(0x04, b)


def der_bool(v):
    return tlv(0x01, b"\xff" if v else b"\x00")


def der_explicit(n, content):
    return tlv(0xA0 + n, content)


OID_CN = "2.5.4.3"
OID_EC_PUBKEY = "1.2.840.10045.2.1"
OID_PRIME256V1 = "1.2.840.10045.3.1.7"
OID_SHA256_ECDSA = "1.2.840.10045.4.3.2"
OID_BASIC_CONSTRAINTS = "2.5.29.19"
OID_SAN = "2.5.29.17"
OID_EKU = "2.5.29.37"
OID_SERVER_AUTH = "1.3.6.1.5.5.7.3.1"


def _name_cn(cn):
    return der_seq(der_set(der_seq(der_oid(OID_CN), der_utf8(cn))))


def build_cert_der(priv, cn, days):
    """Certificat X.509 v3 auto-signe, ECDSA P-256 / sha256WithECDSAEncryption."""
    pub = _mul(priv, (GX, GY))
    pub_bytes = b"\x04" + pub[0].to_bytes(32, "big") + pub[1].to_bytes(32, "big")

    now = datetime.datetime.now(datetime.timezone.utc)
    not_before = now - datetime.timedelta(days=1)
    not_after = now + datetime.timedelta(days=days)
    serial = int.from_bytes(secrets.token_bytes(8), "big") & 0x7FFFFFFFFFFFFFFF or 1

    sig_alg = der_seq(der_oid(OID_SHA256_ECDSA), tlv(0x05, b""))  # NULL
    spki = der_seq(
        der_seq(der_oid(OID_EC_PUBKEY), der_oid(OID_PRIME256V1)),
        der_bitstring(pub_bytes),
    )
    # Extension ::= SEQUENCE { extnID OID, critical BOOLEAN DEFAULT FALSE, extnValue OCTET STRING }
    # extensions : basicConstraints CA:TRUE (critique), SAN dNSName=cn, EKU serverAuth
    ext_bc = der_seq(der_oid(OID_BASIC_CONSTRAINTS), der_bool(True),
                     der_octetstring(der_seq(der_bool(True))))
    ext_san = der_seq(der_oid(OID_SAN), der_octetstring(der_seq(tlv(0x82, cn.encode("ascii")))))
    ext_eku = der_seq(der_oid(OID_EKU), der_octetstring(der_seq(der_oid(OID_SERVER_AUTH))))
    extensions = der_explicit(3, der_seq(ext_bc, ext_san, ext_eku))

    tbs = der_seq(
        der_explicit(0, der_int(2)),                 # version v3
        der_int(serial),
        sig_alg,
        _name_cn(cn),                                 # issuer
        der_seq(der_utctime(not_before), der_utctime(not_after)),
        _name_cn(cn),                                 # subject
        spki,
        extensions,
    )
    r, s = ecdsa_sign(priv, tbs)
    sig = der_bitstring(der_seq(der_int(r), der_int(s)))
    return der_seq(tbs, sig_alg, sig), pub_bytes


def build_key_der(priv):
    """ECPrivateKey SEC1 (RFC 5915) en DER : mbedtls_pk_parse_key le comprend."""
    pub = _mul(priv, (GX, GY))
    pub_bytes = b"\x04" + pub[0].to_bytes(32, "big") + pub[1].to_bytes(32, "big")
    inner = der_seq(
        der_int(1),                                   # version
        der_octetstring(priv.to_bytes(32, "big")),    # privateKey
        der_explicit(0, der_oid(OID_PRIME256V1)),     # parameters [0]
        der_explicit(1, der_bitstring(pub_bytes)),    # publicKey [1]
    )
    return inner


def pem_wrap(der, label):
    b64 = base64.encodebytes(der).decode("ascii").replace("\n", "")
    lines = [b64[i:i + 64] for i in range(0, len(b64), 64)]
    return "-----BEGIN %s-----\n%s\n-----END %s-----\n" % (label, "\n".join(lines), label)


# ---------------------------------------------------------------------------
# Moteur openssl (prefere si disponible)
# ---------------------------------------------------------------------------
OPENSSL_CANDIDATES = [
    "openssl", "openssl.exe",
    r"C:\ALL\Cours\AERO 1\python\anaconda\Library\bin\openssl.exe",
    r"C:\Program Files\Git\usr\bin\openssl.exe",
    r"C:\Program Files\OpenSSL-Win64\bin\openssl.exe",
]


def find_openssl():
    w = shutil.which("openssl")
    if w:
        return w
    for c in OPENSSL_CANDIDATES:
        if os.path.isfile(c):
            return c
    # anaconda : paquet openssl-* sous pkgs
    base = r"C:\ALL\Cours\AERO 1\python\anaconda\pkgs"
    if os.path.isdir(base):
        for d in sorted(os.listdir(base), reverse=True):
            if d.startswith("openssl-"):
                p = os.path.join(base, d, "Library", "bin", "openssl.exe")
                if os.path.isfile(p):
                    return p
    return None


def gen_with_openssl(openssl, cn, days, tmpdir):
    key_pem = os.path.join(tmpdir, "key.pem")
    cert_pem = os.path.join(tmpdir, "cert.pem")
    cert_der = os.path.join(tmpdir, "cert.der")
    key_der = os.path.join(tmpdir, "key.der")
    # openssl.exe "anaconda" cherche son openssl.cnf via OPENSSL_CONF ou un
    # chemin Windows par defaut (C:\Program Files\Common Files\ssl) qui
    # n'existe pas -> on pointe OPENSSL_CONF sur le .cnf livre avec l'exe.
    env = dict(os.environ)
    cand = os.path.join(os.path.dirname(os.path.dirname(openssl)), "ssl", "openssl.cnf")
    if os.path.isfile(cand):
        env["OPENSSL_CONF"] = cand
    subprocess.run([
        openssl, "req", "-x509", "-newkey", "ec",
        "-pkeyopt", "ec_paramgen_curve:P-256",
        "-pkeyopt", "ec_param_enc:named_curve",
        "-keyout", key_pem, "-out", cert_pem,
        "-days", str(days), "-nodes", "-sha256",
        "-subj", "/CN=%s" % cn,
        "-addext", "subjectAltName=DNS:%s" % cn,
    ], check=True, capture_output=True, env=env)
    subprocess.run([openssl, "x509", "-in", cert_pem, "-outform", "DER", "-out", cert_der],
                   check=True, capture_output=True)
    subprocess.run([openssl, "ec", "-in", key_pem, "-outform", "DER", "-out", key_der],
                   check=True, capture_output=True)
    with open(cert_pem, "rb") as f:
        cert_pem_data = f.read()
    with open(key_pem, "rb") as f:
        key_pem_data = f.read()
    with open(cert_der, "rb") as f:
        cert_der_data = f.read()
    with open(key_der, "rb") as f:
        key_der_data = f.read()
    return cert_pem_data, key_pem_data, cert_der_data, key_der_data


def gen_pure_python(cn, days):
    priv = secrets.randbelow(N - 1) + 1
    cert_der, _pub = build_cert_der(priv, cn, days)
    key_der = build_key_der(priv)
    return pem_wrap(cert_der, "CERTIFICATE"), pem_wrap(key_der, "EC PRIVATE KEY"), cert_der, key_der


# ---------------------------------------------------------------------------
def c_array(name, data):
    lines = []
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join("0x%02x" % b for b in data[i:i + 16]) + ",")
    body = "\n".join(lines)
    return "static const unsigned char %s[%d] = {\n%s\n};\n" % (name, len(data), body)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-header", default=os.path.join(here, "..", "src", "tls_cert.h"))
    ap.add_argument("--out-cert", default=os.path.join(here, "astra-rover-cert.pem"))
    ap.add_argument("--out-key", default=os.path.join(here, "astra-rover-key.pem"))
    ap.add_argument("--cn", default="astra-rover")
    ap.add_argument("--days", type=int, default=3650)
    ap.add_argument("--force-pure-python", action="store_true",
                    help="ne pas utiliser openssl meme si present")
    args = ap.parse_args()

    openssl = None if args.force_pure_python else find_openssl()
    if openssl:
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            cert_pem, key_pem, cert_der, key_der = gen_with_openssl(openssl, args.cn, args.days, td)
        engine = "openssl (%s)" % openssl
    else:
        cert_pem, key_pem, cert_der, key_der = gen_pure_python(args.cn, args.days)
        engine = "python pur (ECDSA P-256 + DER/X.509 maison, stdlib)"

    header = (
        "// tls_cert.h â€” GENERE par tools/gen_cert.py, ne pas editer a la main.\n"
        "// Certificat auto-signe CN=%s, ECDSA P-256, sha256WithECDSAEncryption,\n"
        "// valide %d jours, embarque en DER (mbedtls_x509_crt_parse / mbedtls_pk_parse_key\n"
        "// comprennent le DER sans PEM/base64 -> flash economisee).\n"
        "// Moteur de generation : %s\n"
        "// Regenerer : python tools/gen_cert.py   (voir --force-pure-python)\n"
        "// Cert PEM pour client_pc.py --cacert : tools/astra-rover-cert.pem\n"
        "// ATTENTION : la cle prive est embarquee dans le firmware (necessaire pour un\n"
        "// serveur TLS) ; le certificat est auto-signe -> les clients doivent desactiver\n"
        "// la verification ou utiliser --cacert (voir client_pc.py --tls).\n"
        "#pragma once\n\n" % (args.cn, args.days, engine)
    ) + c_array("tls_cert_der", cert_der) + "\n" + c_array("tls_key_der", key_der)

    os.makedirs(os.path.dirname(os.path.abspath(args.out_header)), exist_ok=True)
    with open(args.out_header, "w") as f:
        f.write(header)
    with open(args.out_cert, "wb") as f:
        f.write(cert_pem if isinstance(cert_pem, bytes) else cert_pem.encode("ascii"))
    with open(args.out_key, "wb") as f:
        f.write(key_pem if isinstance(key_pem, bytes) else key_pem.encode("ascii"))

    print("moteur            : %s" % engine)
    print("certificat DER    : %d octets  -> %s" % (len(cert_der), args.out_header))
    print("cle privee DER    : %d octets" % len(key_der))
    print("certificat PEM    : %s" % args.out_cert)
    print("cle privee PEM    : %s" % args.out_key)
    print("CN=%s  validite=%d j  (sha256WithECDSAEncryption, P-256)" % (args.cn, args.days))


if __name__ == "__main__":
    main()
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
gen_cert.py â€” genere le certificat + la cle prive EMBARQUES du canal TLS du rover
(option CMake ROVER_TLS, port 4243, altcp_tls + mbedTLS cote firmware).

Certificat AUTO-SIGNE, CN=astra-rover, courbe ECDSA P-256 (secp256r1),
valide 10 ans (3650 jours), encoded DER (binaire) pour mbedTLS :
  - src/tls_cert.h          : tableaux C `tls_cert_der[]` / `tls_key_der[]`
  - tools/astra-rover-cert.pem : le certificat en PEM (pour client_pc.py --cacert)
  - tools/astra-rover-key.pem  : la cle prive en PEM (reference / test local)

Deux moteurs de generation :
  1. openssl.exe si trouve (PATH ou chemins connus type anaconda) :
       openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 ...
     puis conversion DER (x509 -outform DER / ec -outform DER).
  2. sinon PYTHON PUR (stdlib uniquement) : ECDSA P-256 maison (multiplication
     de point affine + RFC6979 pour le nonce) + encodage DER/X.509 maison.
     Aucun paquet externe requis. Le resultat est strictement equivalent
     (meme structure de certificat, sha256WithECDSAEncryption).

Usage :
  python gen_cert.py                          # genere les 3 fichiers (outils par defaut)
  python gen_cert.py --force-pure-python      # force le moteur python pur (test)
  python gen_cert.py --days 3650 --cn astra-rover
  python gen_cert.py --out-header ../src/tls_cert.h --out-cert cert.pem --out-key key.pem

Verif rapide du cert genere (si openssl dispo) :
  openssl x509 -in astra-rover-cert.pem -noout -text
Test de bout en bout : lancer un serveur TLS python local avec cert/key PEM,
puis `python client_pc.py --host 127.0.0.1 --tls --cacert astra-rover-cert.pem --cmd ping`.
"""

import argparse
import base64
import datetime
import hashlib
import hmac
import os
import secrets
import shutil
import subprocess
import sys

# ---------------------------------------------------------------------------
# Courbe ECDSA P-256 (secp256r1) â€” moteur python pur
# ---------------------------------------------------------------------------
P = 0xFFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF
A = P - 3
B = 0x5AC635D8AA3A93E7B3EBBD55769886BC651D06B0CC53B0F63BCE3C3E27D2604B
GX = 0x6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296
GY = 0x4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5
N = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551


def _inv(x, m):
    return pow(x, m - 2, m) if m == P else pow(x, -1, m)


def _add(p1, p2):
    if p1 is None:
        return p2
    if p2 is None:
        return p1
    x1, y1 = p1
    x2, y2 = p2
    if x1 == x2 and (y1 + y2) % P == 0:
        return None
    if p1 == p2:
        l = (3 * x1 * x1 + A) * _inv(2 * y1, P) % P
    else:
        l = (y2 - y1) * _inv(x2 - x1, P) % P
    x3 = (l * l - x1 - x2) % P
    y3 = (l * (x1 - x3) - y1) % P
    return (x3, y3)


def _mul(k, point):
    r = None
    q = point
    while k:
        if k & 1:
            r = _add(r, q)
        q = _add(q, q)
        k >>= 1
    return r


def _rfc6979_k(priv, digest):
    """Nonce deterministe RFC6979 (HMAC-SHA256), 32 octets."""
    x = priv.to_bytes(32, "big")
    h1 = digest
    v = b"\x01" * 32
    k = b"\x00" * 32
    k = hmac.new(k, v + b"\x00" + x + h1, hashlib.sha256).digest()
    v = hmac.new(k, v, hashlib.sha256).digest()
    k = hmac.new(k, v + b"\x01" + x + h1, hashlib.sha256).digest()
    v = hmac.new(k, v, hashlib.sha256).digest()
    while True:
        v = hmac.new(k, v, hashlib.sha256).digest()
        cand = int.from_bytes(v, "big")
        if 1 <= cand < N:
            return cand
        k = hmac.new(k, v + b"\x00", hashlib.sha256).digest()
        v = hmac.new(k, v, hashlib.sha256).digest()


def ecdsa_sign(priv, msg):
    """ECDSA sur P-256, hash SHA-256 de msg. Retourne (r, s)."""
    z = int.from_bytes(hashlib.sha256(msg).digest(), "big")
    while True:
        k = _rfc6979_k(priv, hashlib.sha256(msg).digest())
        x, _ = _mul(k, (GX, GY))
        r = x % N
        if r == 0:
            continue
        s = (_inv(k, N) * (z + r * priv)) % N
        if s == 0:
            continue
        return r, s


# ---------------------------------------------------------------------------
# DER minimal
# ---------------------------------------------------------------------------
def der_len(n):
    if n < 0x80:
        return bytes([n])
    b = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return bytes([0x80 | len(b)]) + b


def tlv(tag, content):
    return bytes([tag]) + der_len(len(content)) + content


def der_seq(*items):
    return tlv(0x30, b"".join(items))


def der_set(*items):
    return tlv(0x31, b"".join(items))


def der_int(v):
    if v == 0:
        b = b"\x00"
    else:
        b = v.to_bytes((v.bit_length() + 7) // 8, "big")
        if b[0] & 0x80:
            b = b"\x00" + b
    return tlv(0x02, b)


def der_oid(dotted):
    parts = [int(x) for x in dotted.split(".")]
    out = bytes([parts[0] * 40 + parts[1]])
    for p in parts[2:]:
        chunk = [p & 0x7F]
        p >>= 7
        while p:
            chunk.append(0x80 | (p & 0x7F))
            p >>= 7
        out += bytes(reversed(chunk))
    return tlv(0x06, out)


def der_utf8(s):
    return tlv(0x0C, s.encode("utf-8"))


def der_utctime(dt):
    return tlv(0x17, dt.strftime("%y%m%d%H%M%SZ").encode("ascii"))


def der_bitstring(b):
    return tlv(0x03, b"\x00" + b)


def der_octetstring(b):
    return tlv(0x04, b)


def der_bool(v):
    return tlv(0x01, b"\xff" if v else b"\x00")


def der_explicit(n, content):
    return tlv(0xA0 + n, content)


OID_CN = "2.5.4.3"
OID_EC_PUBKEY = "1.2.840.10045.2.1"
OID_PRIME256V1 = "1.2.840.10045.3.1.7"
OID_SHA256_ECDSA = "1.2.840.10045.4.3.2"
OID_BASIC_CONSTRAINTS = "2.5.29.19"
OID_SAN = "2.5.29.17"
OID_EKU = "2.5.29.37"
OID_SERVER_AUTH = "1.3.6.1.5.5.7.3.1"


def _name_cn(cn):
    return der_seq(der_set(der_seq(der_oid(OID_CN), der_utf8(cn))))


def build_cert_der(priv, cn, days):
    """Certificat X.509 v3 auto-signe, ECDSA P-256 / sha256WithECDSAEncryption."""
    pub = _mul(priv, (GX, GY))
    pub_bytes = b"\x04" + pub[0].to_bytes(32, "big") + pub[1].to_bytes(32, "big")

    now = datetime.datetime.now(datetime.timezone.utc)
    not_before = now - datetime.timedelta(days=1)
    not_after = now + datetime.timedelta(days=days)
    serial = int.from_bytes(secrets.token_bytes(8), "big") & 0x7FFFFFFFFFFFFFFF or 1

    sig_alg = der_seq(der_oid(OID_SHA256_ECDSA), tlv(0x05, b""))  # NULL
    spki = der_seq(
        der_seq(der_oid(OID_EC_PUBKEY), der_oid(OID_PRIME256V1)),
        der_bitstring(pub_bytes),
    )
    # Extension ::= SEQUENCE { extnID OID, critical BOOLEAN DEFAULT FALSE, extnValue OCTET STRING }
    # extensions : basicConstraints CA:TRUE (critique), SAN dNSName=cn, EKU serverAuth
    ext_bc = der_seq(der_oid(OID_BASIC_CONSTRAINTS), der_bool(True),
                     der_octetstring(der_seq(der_bool(True))))
    ext_san = der_seq(der_oid(OID_SAN), der_octetstring(der_seq(tlv(0x82, cn.encode("ascii")))))
    ext_eku = der_seq(der_oid(OID_EKU), der_octetstring(der_seq(der_oid(OID_SERVER_AUTH))))
    extensions = der_explicit(3, der_seq(ext_bc, ext_san, ext_eku))

    tbs = der_seq(
        der_explicit(0, der_int(2)),                 # version v3
        der_int(serial),
        sig_alg,
        _name_cn(cn),                                 # issuer
        der_seq(der_utctime(not_before), der_utctime(not_after)),
        _name_cn(cn),                                 # subject
        spki,
        extensions,
    )
    r, s = ecdsa_sign(priv, tbs)
    sig = der_bitstring(der_seq(der_int(r), der_int(s)))
    return der_seq(tbs, sig_alg, sig), pub_bytes


def build_key_der(priv):
    """ECPrivateKey SEC1 (RFC 5915) en DER : mbedtls_pk_parse_key le comprend."""
    pub = _mul(priv, (GX, GY))
    pub_bytes = b"\x04" + pub[0].to_bytes(32, "big") + pub[1].to_bytes(32, "big")
    inner = der_seq(
        der_int(1),                                   # version
        der_octetstring(priv.to_bytes(32, "big")),    # privateKey
        der_explicit(0, der_oid(OID_PRIME256V1)),     # parameters [0]
        der_explicit(1, der_bitstring(pub_bytes)),    # publicKey [1]
    )
    return inner


def pem_wrap(der, label):
    b64 = base64.encodebytes(der).decode("ascii").replace("\n", "")
    lines = [b64[i:i + 64] for i in range(0, len(b64), 64)]
    return "-----BEGIN %s-----\n%s\n-----END %s-----\n" % (label, "\n".join(lines), label)


# ---------------------------------------------------------------------------
# Moteur openssl (prefere si disponible)
# ---------------------------------------------------------------------------
OPENSSL_CANDIDATES = [
    "openssl", "openssl.exe",
    r"C:\ALL\Cours\AERO 1\python\anaconda\Library\bin\openssl.exe",
    r"C:\Program Files\Git\usr\bin\openssl.exe",
    r"C:\Program Files\OpenSSL-Win64\bin\openssl.exe",
]


def find_openssl():
    w = shutil.which("openssl")
    if w:
        return w
    for c in OPENSSL_CANDIDATES:
        if os.path.isfile(c):
            return c
    # anaconda : paquet openssl-* sous pkgs
    base = r"C:\ALL\Cours\AERO 1\python\anaconda\pkgs"
    if os.path.isdir(base):
        for d in sorted(os.listdir(base), reverse=True):
            if d.startswith("openssl-"):
                p = os.path.join(base, d, "Library", "bin", "openssl.exe")
                if os.path.isfile(p):
                    return p
    return None


def gen_with_openssl(openssl, cn, days, tmpdir):
    key_pem = os.path.join(tmpdir, "key.pem")
    cert_pem = os.path.join(tmpdir, "cert.pem")
    cert_der = os.path.join(tmpdir, "cert.der")
    key_der = os.path.join(tmpdir, "key.der")
    # openssl.exe "anaconda" cherche son openssl.cnf via OPENSSL_CONF ou un
    # chemin Windows par defaut (C:\Program Files\Common Files\ssl) qui
    # n'existe pas -> on pointe OPENSSL_CONF sur le .cnf livre avec l'exe.
    env = dict(os.environ)
    cand = os.path.join(os.path.dirname(os.path.dirname(openssl)), "ssl", "openssl.cnf")
    if os.path.isfile(cand):
        env["OPENSSL_CONF"] = cand
    subprocess.run([
        openssl, "req", "-x509", "-newkey", "ec",
        "-pkeyopt", "ec_paramgen_curve:P-256",
        "-pkeyopt", "ec_param_enc:named_curve",
        "-keyout", key_pem, "-out", cert_pem,
        "-days", str(days), "-nodes", "-sha256",
        "-subj", "/CN=%s" % cn,
        "-addext", "subjectAltName=DNS:%s" % cn,
    ], check=True, capture_output=True, env=env)
    subprocess.run([openssl, "x509", "-in", cert_pem, "-outform", "DER", "-out", cert_der],
                   check=True, capture_output=True)
    subprocess.run([openssl, "ec", "-in", key_pem, "-outform", "DER", "-out", key_der],
                   check=True, capture_output=True)
    with open(cert_pem, "rb") as f:
        cert_pem_data = f.read()
    with open(key_pem, "rb") as f:
        key_pem_data = f.read()
    with open(cert_der, "rb") as f:
        cert_der_data = f.read()
    with open(key_der, "rb") as f:
        key_der_data = f.read()
    return cert_pem_data, key_pem_data, cert_der_data, key_der_data


def gen_pure_python(cn, days):
    priv = secrets.randbelow(N - 1) + 1
    cert_der, _pub = build_cert_der(priv, cn, days)
    key_der = build_key_der(priv)
    return pem_wrap(cert_der, "CERTIFICATE"), pem_wrap(key_der, "EC PRIVATE KEY"), cert_der, key_der


# ---------------------------------------------------------------------------
def c_array(name, data):
    lines = []
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join("0x%02x" % b for b in data[i:i + 16]) + ",")
    body = "\n".join(lines)
    return "static const unsigned char %s[%d] = {\n%s\n};\n" % (name, len(data), body)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-header", default=os.path.join(here, "..", "src", "tls_cert.h"))
    ap.add_argument("--out-cert", default=os.path.join(here, "astra-rover-cert.pem"))
    ap.add_argument("--out-key", default=os.path.join(here, "astra-rover-key.pem"))
    ap.add_argument("--cn", default="astra-rover")
    ap.add_argument("--days", type=int, default=3650)
    ap.add_argument("--force-pure-python", action="store_true",
                    help="ne pas utiliser openssl meme si present")
    args = ap.parse_args()

    openssl = None if args.force_pure_python else find_openssl()
    if openssl:
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            cert_pem, key_pem, cert_der, key_der = gen_with_openssl(openssl, args.cn, args.days, td)
        engine = "openssl (%s)" % openssl
    else:
        cert_pem, key_pem, cert_der, key_der = gen_pure_python(args.cn, args.days)
        engine = "python pur (ECDSA P-256 + DER/X.509 maison, stdlib)"

    header = (
        "// tls_cert.h â€” GENERE par tools/gen_cert.py, ne pas editer a la main.\n"
        "// Certificat auto-signe CN=%s, ECDSA P-256, sha256WithECDSAEncryption,\n"
        "// valide %d jours, embarque en DER (mbedtls_x509_crt_parse / mbedtls_pk_parse_key\n"
        "// comprennent le DER sans PEM/base64 -> flash economisee).\n"
        "// Moteur de generation : %s\n"
        "// Regenerer : python tools/gen_cert.py   (voir --force-pure-python)\n"
        "// Cert PEM pour client_pc.py --cacert : tools/astra-rover-cert.pem\n"
        "// ATTENTION : la cle prive est embarquee dans le firmware (necessaire pour un\n"
        "// serveur TLS) ; le certificat est auto-signe -> les clients doivent desactiver\n"
        "// la verification ou utiliser --cacert (voir client_pc.py --tls).\n"
        "#pragma once\n\n" % (args.cn, args.days, engine)
    ) + c_array("tls_cert_der", cert_der) + "\n" + c_array("tls_key_der", key_der)

    os.makedirs(os.path.dirname(os.path.abspath(args.out_header)), exist_ok=True)
    with open(args.out_header, "w") as f:
        f.write(header)
    with open(args.out_cert, "wb") as f:
        f.write(cert_pem if isinstance(cert_pem, bytes) else cert_pem.encode("ascii"))
    with open(args.out_key, "wb") as f:
        f.write(key_pem if isinstance(key_pem, bytes) else key_pem.encode("ascii"))

    print("moteur            : %s" % engine)
    print("certificat DER    : %d octets  -> %s" % (len(cert_der), args.out_header))
    print("cle privee DER    : %d octets" % len(key_der))
    print("certificat PEM    : %s" % args.out_cert)
    print("cle privee PEM    : %s" % args.out_key)
    print("CN=%s  validite=%d j  (sha256WithECDSAEncryption, P-256)" % (args.cn, args.days))


if __name__ == "__main__":
    main()
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
