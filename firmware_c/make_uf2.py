<<<<<<< HEAD
#!/usr/bin/env python3
"""Generation / reparation / validation d'un .uf2 pour RP2040 (Pico W).

Le bootrom RP2040 exige, dans CHAQUE bloc de 512 octets :
  - offset   0 : magic0 = 0x0A324655 ("UF2\\n")
  - offset   4 : magic1 = 0x9E5D5157
  - offset 508 : endMagic = 0x0AB16F30  <-- c'est CE champ qui manquait
et un familyID de bloc (flag 0x2000) = 0xE48BFF56 pour RP2040.

Usage :
  python make_uf2.py --fix build/rover_fw.uf2        # repare un .uf2 existant
  python make_uf2.py --from-bin build/rover_fw.bin   # genere depuis le binaire
  python make_uf2.py --check build/rover_fw.uf2      # valide sans rien ecrire
"""
import argparse
import os
import struct
import sys

MAGIC0 = 0x0A324655
MAGIC1 = 0x9E5D5157
ENDMAGIC = 0x0AB16F30
FLAG_FAMILY = 0x00002000
FAMILY_RP2040 = 0xE48BFF56
BLOCK = 512
PAYLOAD = 256


def blocks(data):
    if len(data) % BLOCK:
        raise SystemExit("taille non multiple de 512 : %d" % len(data))
    for i in range(0, len(data), BLOCK):
        yield i, data[i:i + BLOCK]


def check(data):
    """Retourne (ok, liste de problemes)."""
    problems = []
    total = len(data) // BLOCK
    if total == 0:
        problems.append("fichier vide")
    seen = set()
    families = set()
    for idx, (off, blk) in enumerate(blocks(data)):
        m0, m1, flags, addr, psize, bno, nb, fam = struct.unpack("<IIIIIIII", blk[:32])
        if m0 != MAGIC0 or m1 != MAGIC1:
            problems.append("bloc %d : magic d'en-tete invalide (%08x %08x)" % (idx, m0, m1))
        if struct.unpack("<I", blk[508:512])[0] != ENDMAGIC:
            problems.append("bloc %d : endMagic invalide = %r (attendu 0x0AB16F30)"
                            % (idx, blk[508:512]))
        if flags & FLAG_FAMILY:
            families.add(fam)
        if psize > PAYLOAD:
            problems.append("bloc %d : payloadSize %d > 256" % (idx, psize))
        seen.add(bno)
    if families and families != {FAMILY_RP2040}:
        problems.append("familyID inattendu : %s (attendu 0xE48BFF56 pour RP2040)"
                        % [hex(f) for f in families])
    if seen and seen != set(range(total)):
        problems.append("numerotation des blocs incomplete : %d/%d" % (len(seen), total))
    return (not problems), problems


def fix(data):
    out = bytearray(data)
    for off, _ in blocks(data):
        struct.pack_into("<I", out, off + 508, ENDMAGIC)
    return bytes(out)


def from_bin(binary, base=0x10000000, family=FAMILY_RP2040):
    total = (len(binary) + PAYLOAD - 1) // PAYLOAD
    out = bytearray()
    for i in range(total):
        chunk = binary[i * PAYLOAD:(i + 1) * PAYLOAD]
        chunk = chunk + bytes(PAYLOAD - len(chunk))
        blk = bytearray(BLOCK)
        struct.pack_into("<IIIIIIII", blk, 0, MAGIC0, MAGIC1, FLAG_FAMILY,
                         base + i * PAYLOAD, PAYLOAD, i, total, family)
        blk[32:32 + PAYLOAD] = chunk
        struct.pack_into("<I", blk, 508, ENDMAGIC)
        out += blk
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--fix", metavar="UF2")
    g.add_argument("--from-bin", metavar="BIN")
    g.add_argument("--check", metavar="UF2")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()

    if a.check:
        data = open(a.check, "rb").read()
        ok, problems = check(data)
        print("%s : %d blocs, %s" % (a.check, len(data) // BLOCK, "VALIDE" if ok else "INVALIDE"))
        for p in problems[:10]:
            print("  -", p)
        return 0 if ok else 1

    if a.fix:
        data = open(a.fix, "rb").read()
        ok, problems = check(data)
        if ok:
            print("deja valide, rien a faire")
            return 0
        fixed = fix(data)
        ok2, problems2 = check(fixed)
        if not ok2:
            print("echec de la reparation :")
            for p in problems2[:10]:
                print("  -", p)
            return 1
        out = a.out or a.fix
        tmp = out + ".tmp"
        with open(tmp, "wb") as f:
            f.write(fixed)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp, out)
        print("reparÃ© : %s (%d blocs) â€” verification OK" % (out, len(fixed) // BLOCK))
        return 0

    binary = open(a.from_bin, "rb").read()
    uf2 = from_bin(binary)
    ok, problems = check(uf2)
    if not ok:
        print("generation invalide :", problems[:5])
        return 1
    out = a.out or os.path.splitext(a.from_bin)[0] + ".uf2"
    with open(out, "wb") as f:
        f.write(uf2)
        f.flush()
        os.fsync(f.fileno())
    print("genere : %s (%d blocs, %d octets)" % (out, len(uf2) // BLOCK, len(uf2)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
=======
#!/usr/bin/env python3
"""Generation / reparation / validation d'un .uf2 pour RP2040 (Pico W).

Le bootrom RP2040 exige, dans CHAQUE bloc de 512 octets :
  - offset   0 : magic0 = 0x0A324655 ("UF2\\n")
  - offset   4 : magic1 = 0x9E5D5157
  - offset 508 : endMagic = 0x0AB16F30  <-- c'est CE champ qui manquait
et un familyID de bloc (flag 0x2000) = 0xE48BFF56 pour RP2040.

Usage :
  python make_uf2.py --fix build/rover_fw.uf2        # repare un .uf2 existant
  python make_uf2.py --from-bin build/rover_fw.bin   # genere depuis le binaire
  python make_uf2.py --check build/rover_fw.uf2      # valide sans rien ecrire
"""
import argparse
import os
import struct
import sys

MAGIC0 = 0x0A324655
MAGIC1 = 0x9E5D5157
ENDMAGIC = 0x0AB16F30
FLAG_FAMILY = 0x00002000
FAMILY_RP2040 = 0xE48BFF56
BLOCK = 512
PAYLOAD = 256


def blocks(data):
    if len(data) % BLOCK:
        raise SystemExit("taille non multiple de 512 : %d" % len(data))
    for i in range(0, len(data), BLOCK):
        yield i, data[i:i + BLOCK]


def check(data):
    """Retourne (ok, liste de problemes)."""
    problems = []
    total = len(data) // BLOCK
    if total == 0:
        problems.append("fichier vide")
    seen = set()
    families = set()
    for idx, (off, blk) in enumerate(blocks(data)):
        m0, m1, flags, addr, psize, bno, nb, fam = struct.unpack("<IIIIIIII", blk[:32])
        if m0 != MAGIC0 or m1 != MAGIC1:
            problems.append("bloc %d : magic d'en-tete invalide (%08x %08x)" % (idx, m0, m1))
        if struct.unpack("<I", blk[508:512])[0] != ENDMAGIC:
            problems.append("bloc %d : endMagic invalide = %r (attendu 0x0AB16F30)"
                            % (idx, blk[508:512]))
        if flags & FLAG_FAMILY:
            families.add(fam)
        if psize > PAYLOAD:
            problems.append("bloc %d : payloadSize %d > 256" % (idx, psize))
        seen.add(bno)
    if families and families != {FAMILY_RP2040}:
        problems.append("familyID inattendu : %s (attendu 0xE48BFF56 pour RP2040)"
                        % [hex(f) for f in families])
    if seen and seen != set(range(total)):
        problems.append("numerotation des blocs incomplete : %d/%d" % (len(seen), total))
    return (not problems), problems


def fix(data):
    out = bytearray(data)
    for off, _ in blocks(data):
        struct.pack_into("<I", out, off + 508, ENDMAGIC)
    return bytes(out)


def from_bin(binary, base=0x10000000, family=FAMILY_RP2040):
    total = (len(binary) + PAYLOAD - 1) // PAYLOAD
    out = bytearray()
    for i in range(total):
        chunk = binary[i * PAYLOAD:(i + 1) * PAYLOAD]
        chunk = chunk + bytes(PAYLOAD - len(chunk))
        blk = bytearray(BLOCK)
        struct.pack_into("<IIIIIIII", blk, 0, MAGIC0, MAGIC1, FLAG_FAMILY,
                         base + i * PAYLOAD, PAYLOAD, i, total, family)
        blk[32:32 + PAYLOAD] = chunk
        struct.pack_into("<I", blk, 508, ENDMAGIC)
        out += blk
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--fix", metavar="UF2")
    g.add_argument("--from-bin", metavar="BIN")
    g.add_argument("--check", metavar="UF2")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()

    if a.check:
        data = open(a.check, "rb").read()
        ok, problems = check(data)
        print("%s : %d blocs, %s" % (a.check, len(data) // BLOCK, "VALIDE" if ok else "INVALIDE"))
        for p in problems[:10]:
            print("  -", p)
        return 0 if ok else 1

    if a.fix:
        data = open(a.fix, "rb").read()
        ok, problems = check(data)
        if ok:
            print("deja valide, rien a faire")
            return 0
        fixed = fix(data)
        ok2, problems2 = check(fixed)
        if not ok2:
            print("echec de la reparation :")
            for p in problems2[:10]:
                print("  -", p)
            return 1
        out = a.out or a.fix
        tmp = out + ".tmp"
        with open(tmp, "wb") as f:
            f.write(fixed)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp, out)
        print("reparÃ© : %s (%d blocs) â€” verification OK" % (out, len(fixed) // BLOCK))
        return 0

    binary = open(a.from_bin, "rb").read()
    uf2 = from_bin(binary)
    ok, problems = check(uf2)
    if not ok:
        print("generation invalide :", problems[:5])
        return 1
    out = a.out or os.path.splitext(a.from_bin)[0] + ".uf2"
    with open(out, "wb") as f:
        f.write(uf2)
        f.flush()
        os.fsync(f.fileno())
    print("genere : %s (%d blocs, %d octets)" % (out, len(uf2) // BLOCK, len(uf2)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
