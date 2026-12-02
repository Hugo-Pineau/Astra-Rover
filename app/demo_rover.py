# -*- coding: utf-8 -*-
"""
demo_rover.py — chorégraphie de démonstration des roues mecanum (omni).

Usage :  py demo_rover.py [ip] [token]
Le rover doit etre sur un sol dégagé (anti-collision bloque l'avant si obstacle).
Vitesse forcée basse (speed 15) pour la sécurité. STOP final garanti.
"""
import socket, sys, time

HOST = sys.argv[1] if len(sys.argv) > 1 else "192.168.1.59"
PORT = 4242
TOKEN = sys.argv[2] if len(sys.argv) > 2 else "ASTRA-CHANGE-ME-7f3d9a2c"

# (duree_s, vx, vy, w) — vx=avant, vy=droite, w=rotation droite
CHOREO = [
    (0.4, 0, 0, 0),        # stop de départ
    (1.5, 60, 0, 0),       # avance
    (1.5, 0, 80, 0),       # STRAFE droite (le wow omni)
    (1.5, 0, -80, 0),      # strafe gauche
    (1.5, -60, 0, 0),      # recule
    (1.2, 0, 0, 100),      # toupie 360°
    (1.2, 0, 0, -100),     # toupie inverse
    (2.0, 0, 70, 35),      # ORBITE (cercle, nez vers le centre)
    (2.0, 80, 0, 40),      # DRIFT (courbe en avançant)
    (1.2, 70, 70, 0),      # diagonale
    (1.0, 80, 0, 0), (1.0, 0, 80, 0), (1.0, -80, 0, 0), (1.0, 0, -80, 0),  # carré
    (0.5, 0, 0, 100), (0.5, 0, 100, 0), (0.5, 0, 0, -100), (0.5, 0, -100, 0),  # dance
    (0.3, 0, 0, 0),        # STOP final
]

def main():
    s = socket.create_connection((HOST, PORT), timeout=5)
    s.settimeout(0.5)
    buf = b""
    def rl():
        nonlocal buf
        while b"\n" not in buf:
            d = s.recv(4096)
            if not d: raise ConnectionError("ferme")
            buf += d
        line, buf = buf.split(b"\n", 1)
        return line.decode(errors="replace").strip()
    def send(c):
        s.sendall((c + "\n").encode())
    print("banner:", rl())
    send(f"auth {TOKEN}"); print("auth:", rl())
    send("speed 15"); print("speed:", rl())   # vitesse mini, sécurité
    send("ping"); print("ping:", rl())
    try:
        for (duree, vx, vy, w) in CHOREO:
            send(f"move {vx} {vy} {w}")
            print(f"-> move {vx} {vy} {w}  ({duree}s)")
            time.sleep(duree)
    finally:
        send("stop")
        send("speed 25")
        time.sleep(0.3)
        s.close()
        print("STOP envoyé, fin de démo")

if __name__ == "__main__":
    main()
