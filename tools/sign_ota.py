<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
sign_ota.py â€” signe un binaire OTA du Rover Astra (Ed25519 sur SHA-512 du binaire).

Python 3.12 STDIB UNIQUEMENT (aucune lib crypto externe ; openssl.exe absent de
la machine, vÃ©rifiÃ© avec `where.exe openssl`) :
  - SHA-512 via hashlib (stdlib),
  - Ed25519 (RFC 8032) en python pur : tools/ed25519_pure.py.

Le firmware verifie :  ed25519_verify(OTA_ED25519_PUB, SHA512(image), 64, sig)
avant TOUTE erase/ecriture du slot B (commande "flashs <len> <sig_hex>").

Usage :
  py -3.12 tools/sign_ota.py rover_fw.bin --key <sk_hex_64>
  py -3.12 tools/sign_ota.py rover_fw.bin --key-file tools/ota_dev_key.txt
      -> affiche la signature (128 car. hex) a passer a "flashs <len> <sig>"
  py -3.12 tools/sign_ota.py --keygen --out tools/ota_new_key.txt
      -> genere une paire : SK_HEX (SECRETE, PC de flash uniquement)
                             PK_HEX (a embarquer dans config.h OTA_ED25519_PUB)
  py -3.12 tools/sign_ota.py --selftest
      -> vecteurs RFC 8032 (sign + verify)
"""

import argparse
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ed25519_pure import keypair, sign, verify, pubkey, sha512, _selftest


def sign_image(sk: bytes, image: bytes) -> bytes:
    """Signature Ed25519 (64 o) de SHA-512(image) â€” c'est ce que verifie le firmware."""
    return sign(sk, sha512(image))


def load_key(args) -> bytes:
    if args.key:
        sk = bytes.fromhex(args.key)
    elif args.key_file:
        sk = None
        for line in open(args.key_file, encoding="utf-8"):
            line = line.strip()
            if line.startswith("SK_HEX="):
                sk = bytes.fromhex(line.split("=", 1)[1])
        if sk is None:
            raise SystemExit("pas de SK_HEX= dans %s" % args.key_file)
    else:
        # cle dev du chantier par defaut si presente
        here = os.path.dirname(os.path.abspath(__file__))
        kf = os.path.join(here, "ota_dev_key.txt")
        if os.path.exists(kf):
            return load_key(argparse.Namespace(key=None, key_file=kf))
        raise SystemExit("preciser --key <sk_hex> ou --key-file <fichier>")
    if len(sk) != 32:
        raise SystemExit("la cle secrete fait 32 octets (64 hex), recu %d" % len(sk))
    return sk


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("bin", nargs="?", help="binaire OTA a signer (rover_fw.bin)")
    ap.add_argument("--key", help="cle secrete Ed25519, 64 caracteres hex (seed 32 o)")
    ap.add_argument("--key-file", help="fichier cle 'SK_HEX=...' (ex. ota_dev_key.txt)")
    ap.add_argument("--keygen", action="store_true", help="genere une paire de cles")
    ap.add_argument("--out", help="fichier de sortie pour --keygen")
    ap.add_argument("--selftest", action="store_true", help="vecteurs RFC 8032")
    ap.add_argument("--check", metavar="SIG_HEX", help="verifie BIN contre SIG_HEX avec la cle publique de pubkey(sk)")
    a = ap.parse_args()

    if a.selftest:
        _selftest()
        return 0

    if a.keygen:
        sk, pk = keypair()
        txt = ("# Paire Ed25519 generee par sign_ota.py --keygen\n"
               "# SK_HEX = cle PRIVEE : PC de flash UNIQUEMENT, ne JAMAIS embarquer dans le firmware.\n"
               "# PK_HEX = cle PUBLIQUE : a mettre dans firmware_c/src/config.h -> OTA_ED25519_PUB.\n"
               "SK_HEX=%s\nPK_HEX=%s\n" % (sk.hex(), pk.hex()))
        if a.out:
            with open(a.out, "w", encoding="utf-8") as f:
                f.write(txt)
            print("paire ecrite dans %s" % a.out)
        print(txt, end="")
        return 0

    if not a.bin:
        ap.print_help()
        return 1
    sk = load_key(a)
    image = open(a.bin, "rb").read()
    sig = sign_image(sk, image)
    pk = pubkey(sk)
    print("image      : %s (%d octets)" % (a.bin, len(image)))
    print("sha512     : %s" % sha512(image).hex())
    print("pubkey     : %s" % pk.hex())
    print("sig (hex)  : %s" % sig.hex())
    print("commande   : flashs %d %s" % (len(image), sig.hex()))
    assert verify(pk, sha512(image), sig), "auto-verification KO !"
    if a.check:
        ok = verify(pk, sha512(image), bytes.fromhex(a.check))
        print("--check    : %s" % ("OK" if ok else "INVALIDE"))
        return 0 if ok else 2
    print("(auto-verify locale OK : la cle publique ci-dessus doit etre OTA_ED25519_PUB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
sign_ota.py â€” signe un binaire OTA du Rover Astra (Ed25519 sur SHA-512 du binaire).

Python 3.12 STDIB UNIQUEMENT (aucune lib crypto externe ; openssl.exe absent de
la machine, vÃ©rifiÃ© avec `where.exe openssl`) :
  - SHA-512 via hashlib (stdlib),
  - Ed25519 (RFC 8032) en python pur : tools/ed25519_pure.py.

Le firmware verifie :  ed25519_verify(OTA_ED25519_PUB, SHA512(image), 64, sig)
avant TOUTE erase/ecriture du slot B (commande "flashs <len> <sig_hex>").

Usage :
  py -3.12 tools/sign_ota.py rover_fw.bin --key <sk_hex_64>
  py -3.12 tools/sign_ota.py rover_fw.bin --key-file tools/ota_dev_key.txt
      -> affiche la signature (128 car. hex) a passer a "flashs <len> <sig>"
  py -3.12 tools/sign_ota.py --keygen --out tools/ota_new_key.txt
      -> genere une paire : SK_HEX (SECRETE, PC de flash uniquement)
                             PK_HEX (a embarquer dans config.h OTA_ED25519_PUB)
  py -3.12 tools/sign_ota.py --selftest
      -> vecteurs RFC 8032 (sign + verify)
"""

import argparse
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ed25519_pure import keypair, sign, verify, pubkey, sha512, _selftest


def sign_image(sk: bytes, image: bytes) -> bytes:
    """Signature Ed25519 (64 o) de SHA-512(image) â€” c'est ce que verifie le firmware."""
    return sign(sk, sha512(image))


def load_key(args) -> bytes:
    if args.key:
        sk = bytes.fromhex(args.key)
    elif args.key_file:
        sk = None
        for line in open(args.key_file, encoding="utf-8"):
            line = line.strip()
            if line.startswith("SK_HEX="):
                sk = bytes.fromhex(line.split("=", 1)[1])
        if sk is None:
            raise SystemExit("pas de SK_HEX= dans %s" % args.key_file)
    else:
        # cle dev du chantier par defaut si presente
        here = os.path.dirname(os.path.abspath(__file__))
        kf = os.path.join(here, "ota_dev_key.txt")
        if os.path.exists(kf):
            return load_key(argparse.Namespace(key=None, key_file=kf))
        raise SystemExit("preciser --key <sk_hex> ou --key-file <fichier>")
    if len(sk) != 32:
        raise SystemExit("la cle secrete fait 32 octets (64 hex), recu %d" % len(sk))
    return sk


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("bin", nargs="?", help="binaire OTA a signer (rover_fw.bin)")
    ap.add_argument("--key", help="cle secrete Ed25519, 64 caracteres hex (seed 32 o)")
    ap.add_argument("--key-file", help="fichier cle 'SK_HEX=...' (ex. ota_dev_key.txt)")
    ap.add_argument("--keygen", action="store_true", help="genere une paire de cles")
    ap.add_argument("--out", help="fichier de sortie pour --keygen")
    ap.add_argument("--selftest", action="store_true", help="vecteurs RFC 8032")
    ap.add_argument("--check", metavar="SIG_HEX", help="verifie BIN contre SIG_HEX avec la cle publique de pubkey(sk)")
    a = ap.parse_args()

    if a.selftest:
        _selftest()
        return 0

    if a.keygen:
        sk, pk = keypair()
        txt = ("# Paire Ed25519 generee par sign_ota.py --keygen\n"
               "# SK_HEX = cle PRIVEE : PC de flash UNIQUEMENT, ne JAMAIS embarquer dans le firmware.\n"
               "# PK_HEX = cle PUBLIQUE : a mettre dans firmware_c/src/config.h -> OTA_ED25519_PUB.\n"
               "SK_HEX=%s\nPK_HEX=%s\n" % (sk.hex(), pk.hex()))
        if a.out:
            with open(a.out, "w", encoding="utf-8") as f:
                f.write(txt)
            print("paire ecrite dans %s" % a.out)
        print(txt, end="")
        return 0

    if not a.bin:
        ap.print_help()
        return 1
    sk = load_key(a)
    image = open(a.bin, "rb").read()
    sig = sign_image(sk, image)
    pk = pubkey(sk)
    print("image      : %s (%d octets)" % (a.bin, len(image)))
    print("sha512     : %s" % sha512(image).hex())
    print("pubkey     : %s" % pk.hex())
    print("sig (hex)  : %s" % sig.hex())
    print("commande   : flashs %d %s" % (len(image), sig.hex()))
    assert verify(pk, sha512(image), sig), "auto-verification KO !"
    if a.check:
        ok = verify(pk, sha512(image), bytes.fromhex(a.check))
        print("--check    : %s" % ("OK" if ok else "INVALIDE"))
        return 0 if ok else 2
    print("(auto-verify locale OK : la cle publique ci-dessus doit etre OTA_ED25519_PUB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
