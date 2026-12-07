#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
OTA à distance du firmware rover (Pico W, TCP 4242).

Protocole non signé (rétrocompatible, CRC seul) :
  1. envoyer 'flash <len>\\n'        -> reponse 'ready\\n'
  2. envoyer les <len> octets du .bin (binaire pur)
  3. attendre 'ok <crc>\\n'
  4. envoyer 'reboot\\n'             -> le rover applique l'OTA au boot

Protocole SIGNÉ (--sign, chantier q-otasign) — si le firmware a une cle Ed25519
embarquée (OTA_ED25519_PUB dans config.h), "flash" repond "err need_sign" :
  1. envoyer 'flashs <len> <sig_hex>\\n'  (sig = Ed25519(sk, SHA512(bin)), 128 car. hex)
                                        -> 'ready\\n'
  2. envoyer les <len> octets (pass 1 : hashés SEULEMENT, aucune écriture flash)
                                     -> 'ok_sig\\n' (ou 'ko badsig\\n' -> STOP, slot B intact)
  3. attendre 'ready\\n' (le rover a effacé le slot B APRES vérification)
  4. RENVOYER les <len> octets (pass 2 : écrits dans le slot B)
                                     -> 'ok <crc>\\n'
  5. envoyer 'reboot\\n'

Usage :
  py -3.12 ota_flash.py <ip_rover> <rover_fw.bin> [port=4242] [token]
  py -3.12 ota_flash.py <ip_rover> <rover_fw.bin> --sign <sk_hex>
  py -3.12 ota_flash.py <ip_rover> <rover_fw.bin> --sign-key-file tools/ota_dev_key.txt
  (la signature peut aussi etre calculee seule : py -3.12 tools/sign_ota.py rover_fw.bin --key-file ...)
"""

import argparse
import os
import socket
import sys
import time
import zlib

TCP_PORT = 4242

_HERE = os.path.dirname(os.path.abspath(__file__))
if os.path.join(_HERE, "tools") not in sys.path:
    sys.path.insert(0, os.path.join(_HERE, "tools"))


class LineReader:
    """Lit des lignes \\n sur le socket avec un buffer persistant (sinon les
    lignes coalescees par TCP sont perdues — bug B9)."""

    def __init__(self, sock):
        self.sock = sock
        self.buf = b""

    def line(self, timeout=10.0):
        self.sock.settimeout(timeout)
        while b"\n" not in self.buf:
            d = self.sock.recv(4096)
            if not d:
                raise ConnectionError("connexion fermee par le rover")
            self.buf += d
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode(errors="replace").strip()


def load_signing_key(args):
    from ed25519_pure import sign, sha512, pubkey
    if args.sign:
        sk = bytes.fromhex(args.sign)
    elif args.sign_key_file:
        sk = None
        for ln in open(args.sign_key_file, encoding="utf-8"):
            ln = ln.strip()
            if ln.startswith("SK_HEX="):
                sk = bytes.fromhex(ln.split("=", 1)[1])
        if sk is None:
            raise SystemExit("pas de SK_HEX= dans %s" % args.sign_key_file)
    else:
        kf = os.path.join(_HERE, "tools", "ota_dev_key.txt")
        if os.path.exists(kf):
            return load_signing_key(argparse.Namespace(sign=None, sign_key_file=kf))
        raise SystemExit("--sign <sk_hex> ou --sign-key-file requis (pas de tools/ota_dev_key.txt)")
    if len(sk) != 32:
        raise SystemExit("cle secrete = 32 octets (64 hex)")
    return sk


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ip")
    ap.add_argument("bin")
    ap.add_argument("port", nargs="?", type=int, default=TCP_PORT)
    ap.add_argument("token", nargs="?", default=os.environ.get("ROVER_TOKEN", "***REMOVED***"))
    ap.add_argument("--sign", metavar="SK_HEX", help="cle secrete Ed25519 (64 hex) -> envoie 'flashs'")
    ap.add_argument("--sign-key-file", metavar="FILE", help="fichier 'SK_HEX=...' (ex tools/ota_dev_key.txt)")
    ap.add_argument("--no-reboot", action="store_true", help="ne pas envoyer 'reboot' a la fin")
    a = ap.parse_args()

    data = open(a.bin, "rb").read()
    ln = len(data)
    print(f"Firmware : {a.bin} ({ln} octets)")
    print(f"Connexion a {a.ip}:{a.port} ...")
    s = socket.create_connection((a.ip, a.port), timeout=5)
    rd = LineReader(s)
    print("Connecte. Banner:", rd.line())

    s.sendall(f"auth {a.token}\n".encode())
    line = rd.line()
    print("<-", line)
    if line == "ok auth":
        pass
    elif line == "err unknown":
        print("(vieux firmware sans auth, on continue sans auth)")
    else:
        print("ERREUR : auth refusee (", line, ") -- token ?")
        sys.exit(2)

    s.sendall(b"stop\n")
    time.sleep(0.2)

    if a.sign or a.sign_key_file:
        # ---- OTA signée : flashs <len> <sig_hex> ----
        from ed25519_pure import sign, sha512, pubkey
        sk = load_signing_key(a)
        sig = sign(sk, sha512(data))
        print(f"cle publique : {pubkey(sk).hex()}  (doit etre OTA_ED25519_PUB du firmware)")
        print(f"sha512(image): {sha512(data).hex()}")
        print(f"-> flashs {ln} <sig 128 hex>")
        s.sendall(f"flashs {ln} {sig.hex()}\n".encode())
        line = rd.line()
        print("<-", line)
        if line != "ready":
            print("ERREUR : le rover n'est pas pret (", line, ") — cle embarquee ? ota_allow_unsigned ?")
            s.close()
            sys.exit(1)
        print(f"Pass 1 : envoi des {ln} octets (hashes SEULEMENT, aucune ecriture flash)...")
        s.sendall(data)
        line = rd.line(timeout=60)
        print("<-", line)
        if line == "ko badsig":
            print("ERREUR : signature INVALIDE cote rover -> AUCUNE ecriture flash effectuee (slot B inchange).")
            s.close()
            sys.exit(1)
        if line != "ok_sig":
            print("ERREUR : reponse inattendue apres pass 1 :", line)
            s.close()
            sys.exit(1)
        print("Signature OK cote rover (ok_sig). Le slot B va etre efface, renvoie de l'image...")
        line = rd.line(timeout=60)
        print("<-", line)
        if line != "ready":
            print("ERREUR : pas de second ready (", line, ")")
            s.close()
            sys.exit(1)
        print(f"Pass 2 : renvoi des {ln} octets (ecriture slot B)...")
        s.sendall(data)
    else:
        # ---- OTA non signée (rétrocompatible) ----
        print(f"-> flash {ln}")
        s.sendall(f"flash {ln}\n".encode())
        line = rd.line()
        print("<-", line)
        if line == "err need_sign":
            print("ERREUR : ce firmware exige une OTA signée ('err need_sign'). Relance avec --sign <sk_hex>.")
            s.close()
            sys.exit(1)
        if line != "ready":
            print("ERREUR : le rover n'est pas pret (", line, ")")
            s.close()
            sys.exit(1)
        print(f"Envoi des {ln} octets binaires ...")
        s.sendall(data)

    line = rd.line(timeout=30)
    print("<-", line)
    if not line.startswith("ok "):
        print("ERREUR : pas de ok crc ->", line)
        s.close()
        sys.exit(1)

    crc_rover = int(line.split()[1], 16)
    crc_pc = zlib.crc32(data) & 0xFFFFFFFF
    print(f"CRC rover={crc_rover:08x}  CRC PC={crc_pc:08x}  -> {'IDENTIQUES' if crc_rover == crc_pc else 'DIFFERENTS !'}")
    if crc_rover != crc_pc:
        print("ERREUR : image corrompue pendant le transfert, NE PAS rebooter. Relance l'OTA.")
        s.close()
        sys.exit(1)

    if a.no_reboot:
        print("(pas de reboot demande)")
        s.close()
        return 0

    print("-> reboot (application de l'OTA au prochain boot)")
    s.sendall(b"reboot\n")
    try:
        print("<-", rd.line(timeout=5))
    except Exception as e:
        print("(deconnexion normale apres reboot :", e, ")")
    s.close()
    print("OTA envoyee. Le rover va redemarrer et appliquer le nouveau firmware.")
    print("Reconnecte-toi dans ~10 s pour verifier (ping).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
