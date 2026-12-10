<<<<<<< HEAD
Ã¯Â»Â¿#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
client_pc.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â client de contrÃƒÆ’Ã‚Â´le du rover via le relais VPS (frp).

ChaÃƒÆ’Ã‚Â®ne : PC -> IP_VPS:4242 -> frps -> frpc (Termux, tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone embarquÃƒÆ’Ã‚Â©)
         -> hotspot tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone -> rover Pico W:4242

Le firmware exige une auth : 1re ligne envoyÃƒÆ’Ã‚Â©e = "auth <ROVER_TOKEN>".
Un "ping" est envoyÃƒÆ’Ã‚Â© toutes les 10 s (keepalive anti CGNAT / zombie 60 s).

Usage :
  py client_pc.py --host IP_VPS --token ASTRA-...            # mode interactif
  py client_pc.py --host IP_VPS --token ... --cmd "dist"     # commande unique
  py client_pc.py --host IP_VPS --token ... --video          # affiche juste l'URL vidÃƒÆ’Ã‚Â©o
  py client_pc.py --host H --token T --script cmds.txt       # envoie un fichier de commandes
  py client_pc.py --host H --token T --plot bat --duration 10 # sparklines ASCII (imu|bat|odo)
  py client_pc.py --host H --token T --csv run.csv --plot odo # log CSV + sparkline
  py client_pc.py --host IP_VPS --token T --tls --cmd ping  # canal CHIFFRE TLS (port 4243)
  py client_pc.py --host H --tls --cacert astra-rover-cert.pem --cmd status
                                                             # TLS + verification du cert
                                                             # (cert auto-signe embarque :
                                                             #  firmware_c/tools/astra-rover-cert.pem)

--plot <imu|bat|odo>  : sparklines ASCII (stdlib, pas de matplotlib) alimentÃƒÆ’Ã‚Â©es
                        par le flux "telemetry 1" (lignes "tl ..." 15 champs).
                        imu = |a| en g, bat = V batterie, odo = distance integree
                        depuis les 4 canaux moteurs (VMAX=0.5 m/s a 3600).
--csv <fichier>       : chaque ligne reÃƒÆ’Ã‚Â§ue est loguÃƒÆ’Ã‚Â©e (ts, elapsed, raw) ; les
                        lignes "tl" ajoutent les 15 champs parsÃƒÆ’Ã‚Â©s en colonnes.
--script <fichier>    : envoie les commandes du fichier ligne par ligne, avec
                        --delay secondes entre chaque (lignes vides/# = ignorees).
--duration <s>        : temps d'ÃƒÆ’Ã‚Â©coute aprÃƒÆ’Ã‚Â¨s --cmd/--script (dÃƒÆ’Ã‚Â©faut : 1 s pour
                        --cmd seul, 5 s avec --plot/--csv, 2 s aprÃƒÆ’Ã‚Â¨s --script).

La liste complÃƒÆ’Ã‚Â¨te des commandes du firmware s'obtient avec la commande "help"
(TCP 4242 ; idem sur BLE via client_ble.py et sur la console USB locale).

VidÃƒÆ’Ã‚Â©o : ouvrir http://IP_VPS:1984/ dans un navigateur (stream "rovercam").
"""

import argparse
import math
import os
import socket
import sys
import threading
import time
from collections import deque

TCP_PORT = 4242
TLS_PORT = 4243     # canal chiffre (option ROVER_TLS=ON du firmware, altcp_tls + mbedTLS)
PING_EVERY_S = 10
MOT_MAX = 3600
VMAX = 0.5          # m/s a consigne 3600 (meme modele que tests/sim_fw.py)

# sparkline ASCII : 10 niveaux
SPARK = " .:-=+*#%@"


def sparkline(values, width=60):
    """values -> chaÃƒÆ’Ã‚Â®ne ASCII de longueur <= width (10 niveaux)."""
    if not values:
        return ""
    vals = list(values)[-width:]
    lo, hi = min(vals), max(vals)
    if hi <= lo:
        return SPARK[5] * len(vals)
    out = []
    for v in vals:
        k = int((v - lo) / (hi - lo) * (len(SPARK) - 1))
        out.append(SPARK[k])
    return "".join(out)


def recv_line(sock, buf):
    while b"\n" not in buf[0]:
        d = sock.recv(4096)
        if not d:
            raise ConnectionError("connexion fermee par le rover/relais")
        buf[0] += d
    line, rest = buf[0].split(b"\n", 1)
    buf[0] = rest
    return line.decode(errors="replace").strip()


def parse_tl(line):
    """Parse une ligne telemetry 'tl t c0 c1 c2 c3 ax ay az gx gy gz seq vbat temp'
    (15 champs) -> dict, ou None si ce n'est pas une ligne tl valide."""
    p = line.split()
    if len(p) != 15 or p[0] != "tl":
        return None
    try:
        return {
            "t_us": int(p[1]),
            "c": [int(v) for v in p[2:6]],
            "ax": int(p[6]), "ay": int(p[7]), "az": int(p[8]),
            "gx": int(p[9]), "gy": int(p[10]), "gz": int(p[11]),
            "seq": int(p[12]),
            "vbat": float(p[13]),
            "temp": int(p[14]),
        }
    except ValueError:
        return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", required=True, help="IP publique du VPS Oracle")
    ap.add_argument("--port", type=int, default=None,
                    help="port (defaut : 4243 si --tls, 4242 sinon)")
    ap.add_argument("--tls", action="store_true",
                    help="canal CHIFFRE TLS (port 4243 par defaut) : le token ne transite plus en clair")
    ap.add_argument("--cacert", metavar="FICHIER",
                    help="avec --tls : certificat du rover pour VERIFIER la chaine "
                         "(ex. firmware_c/tools/astra-rover-cert.pem). Sans --cacert : "
                         "cert auto-signe -> verification DESACTIVEE (MITM possible), warning affiche")
    ap.add_argument("--token", default=os.environ.get("ROVER_TOKEN", "ASTRA-SET-PROD-TOKEN-HERE"))
    ap.add_argument("--cmd", help="commande unique ÃƒÆ’Ã‚Â  envoyer (ex. 'dist', 'move 50 0 0')")
    ap.add_argument("--video", action="store_true", help="affiche l'URL vidÃƒÆ’Ã‚Â©o et quitte")
    ap.add_argument("--plot", choices=["imu", "bat", "odo"],
                    help="sparkline ASCII de la mÃƒÆ’Ã‚Â©trique (flux telemetry auto)")
    ap.add_argument("--csv", metavar="FICHIER", help="log CSV de toutes les lignes reÃƒÆ’Ã‚Â§ues (+ champs tl parsÃƒÆ’Ã‚Â©s)")
    ap.add_argument("--script", metavar="FICHIER", help="fichier de commandes envoyÃƒÆ’Ã‚Â©es ligne par ligne")
    ap.add_argument("--delay", type=float, default=0.5, help="dÃƒÆ’Ã‚Â©lai entre 2 commandes de --script (s)")
    ap.add_argument("--duration", type=float, default=None,
                    help="temps d'ÃƒÆ’Ã‚Â©coute aprÃƒÆ’Ã‚Â¨s --cmd/--script (s)")
    args = ap.parse_args()

    if args.video:
        print(f"Video : http://{args.host}:1984/  (stream 'rovercam')")
        return

    # durÃƒÆ’Ã‚Â©e d'ÃƒÆ’Ã‚Â©coute par dÃƒÆ’Ã‚Â©faut selon le mode (--cmd seul = comportement historique 1 s)
    if args.duration is None:
        if args.cmd and not (args.plot or args.csv or args.script):
            args.duration = 1.0
        elif args.script:
            args.duration = 2.0
        else:
            args.duration = 5.0

    port = args.port if args.port is not None else (TLS_PORT if args.tls else TCP_PORT)
    print(f"Connexion ÃƒÆ’Ã‚Â  {args.host}:{port} {'(TLS)' if args.tls else ''} ...")
    s = socket.create_connection((args.host, port), timeout=10)
    if args.tls:
        import ssl
        if args.cacert:
            # verification de la chaine avec le cert auto-signe du rover comme
            # ancre de confiance. check_hostname off : on se connecte par IP et le
            # cert a CN=astra-rover (SAN DNS:astra-rover), pas d'IP SAN.
            ctx = ssl.create_default_context(cafile=args.cacert)
            ctx.check_hostname = False
            ctx.verify_mode = ssl.CERT_REQUIRED
        else:
            ctx = ssl.create_default_context()
            ctx.check_hostname = False
            ctx.verify_mode = ssl.CERT_NONE
            print("WARNING: --tls sans --cacert : certificat AUTO-SIGNE du rover, "
                  "verification DESACTIVEE -> un MITM sur le relais VPS est possible. "
                  "Utiliser --cacert firmware_c/tools/astra-rover-cert.pem en production.")
        ctx.minimum_version = ssl.TLSVersion.TLSv1_2   # le firmware est TLS 1.2 only
        s = ctx.wrap_socket(s, server_hostname=args.host if args.cacert else None)
        print(f"TLS etabli : {s.version()} / {s.cipher()[0]} "
              f"(peer cert: {s.getpeercert(binary_form=False) is not None})")
    s.settimeout(1.0)
    buf = [b""]
    # lock d'envoi : pinger/reader/main/script peuvent envoyer en parallÃƒÆ’Ã‚Â¨le ;
    # sur un SSLSocket un sendall concurrent corrompt le record TLS (bug constatÃƒÆ’Ã‚Â© en sim)
    send_lock = threading.Lock()
    def send(data):
        with send_lock:
            s.sendall(data)
    print("Banner:", recv_line(s, buf))

    send(f"auth {args.token}\n".encode())
    line = recv_line(s, buf)
    print("<-", line)
    if line != "ok auth":
        print("ERREUR : auth refusÃƒÆ’Ã‚Â©e ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â vÃƒÆ’Ã‚Â©rifier ROVER_TOKEN (config.h) et --token")
        sys.exit(2)

    stop = threading.Event()
    t0 = time.time()

    # ---- etat plot/csv ----
    csv_f = None
    csv_lock = threading.Lock()
    if args.csv:
        csv_f = open(args.csv, "w", newline="")
        csv_f.write("ts,elapsed_s,kind,raw,tl_t_us,c0,c1,c2,c3,ax,ay,az,gx,gy,gz,seq,vbat,temp\n")
        csv_f.flush()
        print(f"CSV -> {args.csv}")

    plot_hist = deque(maxlen=120)     # valeurs de la mÃƒÆ’Ã‚Â©trique choisie
    odo_state = {"dist": 0.0, "last_t_us": None}
    last_render = [0.0]

    def metric_of(tl):
        if args.plot == "imu":
            return math.sqrt(tl["ax"] ** 2 + tl["ay"] ** 2 + tl["az"] ** 2) / 4096.0  # |a| en g
        if args.plot == "bat":
            return tl["vbat"]
        if args.plot == "odo":
            t = tl["t_us"]
            if odo_state["last_t_us"] is not None:
                dt = (t - odo_state["last_t_us"]) / 1e6
                if 0 < dt < 1.0:           # ignore les wraps/aberrations
                    v = -(sum(tl["c"]) / 4.0) / MOT_MAX * VMAX
                    odo_state["dist"] += abs(v) * dt
            odo_state["last_t_us"] = t
            return odo_state["dist"]
        return None

    def render_plot():
        if not args.plot or not plot_hist:
            return
        now = time.time()
        if now - last_render[0] < 0.5:
            return
        last_render[0] = now
        val = plot_hist[-1]
        line = f"{args.plot}: |{sparkline(plot_hist)}| {val:.3f}"
        if sys.stdout.isatty():
            print("\r" + line + "   ", end="", flush=True)
        else:
            print(line, flush=True)

    def log_csv(kind, raw, tl=None):
        if not csv_f:
            return
        ts = time.time()
        row = [time.strftime("%H:%M:%S", time.localtime(ts)), "%.3f" % (ts - t0), kind, raw]
        if tl:
            row += [str(tl["t_us"])] + [str(v) for v in tl["c"]] + \
                   [str(tl["ax"]), str(tl["ay"]), str(tl["az"]), str(tl["gx"]), str(tl["gy"]), str(tl["gz"]),
                    str(tl["seq"]), "%.1f" % tl["vbat"], str(tl["temp"])]
        else:
            row += [""] * 15
        with csv_lock:
            csv_f.write(",".join(row) + "\n")
            csv_f.flush()

    def pinger():
        while not stop.is_set():
            try:
                send(b"ping\n")
            except OSError:
                return
            stop.wait(PING_EVERY_S)

    def reader():
        while not stop.is_set():
            try:
                line = recv_line(s, buf)
            except socket.timeout:
                continue
            except (ConnectionError, OSError):
                print("!! connexion perdue", flush=True)
                stop.set()
                return
            print("<-", line, flush=True)
            tl = parse_tl(line)
            if tl is not None and (args.plot or args.csv):
                if args.plot:
                    m = metric_of(tl)
                    if m is not None:
                        plot_hist.append(m)
                        render_plot()
                log_csv("tl" if tl else "line", line, tl)
            elif args.csv:
                log_csv("line", line)

    # telemetry auto si --plot ou --csv (les lignes "tl" nourrissent plot/csv)
    if args.plot or args.csv:
        send(b"telemetry 1\n")

    threading.Thread(target=pinger, daemon=True).start()
    threading.Thread(target=reader, daemon=True).start()

    if args.script:
        try:
            with open(args.script, "r") as f:
                lines = f.read().splitlines()
        except OSError as e:
            print(f"ERREUR: lecture de {args.script}: {e}")
            lines = []
        n = 0
        for cmd in lines:
            cmd = cmd.strip()
            if not cmd or cmd.startswith("#"):
                continue
            if stop.is_set():
                break
            print("->", cmd, flush=True)
            try:
                send((cmd + "\n").encode())
            except OSError:
                break
            n += 1
            time.sleep(args.delay)
        print(f"Script terminÃƒÆ’Ã‚Â© : {n} commande(s) envoyÃƒÆ’Ã‚Â©e(s), ÃƒÆ’Ã‚Â©coute {args.duration} s ...", flush=True)
        stop.wait(args.duration)
        stop.set()
        if args.plot and sys.stdout.isatty():
            print()  # newline aprÃƒÆ’Ã‚Â¨s la sparkline en \r
        try:
            send(b"stop\n")   # sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© : moteurs ÃƒÆ’Ã‚Â  0 ÃƒÆ’Ã‚Â  la fermeture
            time.sleep(0.3)
            s.close()
        except OSError:
            pass
        if csv_f:
            csv_f.close()
        return

    if args.cmd:
        send((args.cmd + "\n").encode())
        stop.wait(args.duration)
        stop.set()
        if args.plot and sys.stdout.isatty():
            print()
        if csv_f:
            csv_f.close()
        return

    print("Mode interactif ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â taper une commande (ping, dist, imu, scan, move vx vy w, stop, diag, reboot,")
    print("  status, time, odo, go <m>, turn <deg>, stall, telemetry 1|0,")
    print("  log start|stop|status|dump|erase, rec <nom>|rec stop, play <nom>, macro list|del|save|load|erase,")
    print("  set <cle> <v>, get [cle], conf save|reset, wifi list|add|del, settoken <t>, help). Ctrl+C pour quitter.")
    try:
        while not stop.is_set():
            cmd = input("> ")
            if not cmd:
                continue
            send((cmd + "\n").encode())
    except (KeyboardInterrupt, EOFError):
        pass
    finally:
        stop.set()
        if args.plot and sys.stdout.isatty():
            print()
        try:
            send(b"stop\n")   # sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© : moteurs ÃƒÆ’Ã‚Â  0 ÃƒÆ’Ã‚Â  la fermeture
            time.sleep(0.3)
            s.close()
        except OSError:
            pass
        if csv_f:
            csv_f.close()


if __name__ == "__main__":
    main()
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
client_pc.py Ã¢â‚¬â€ client de contrÃƒÂ´le du rover via le relais VPS (frp).

ChaÃƒÂ®ne : PC -> IP_VPS:4242 -> frps -> frpc (Termux, tÃƒÂ©lÃƒÂ©phone embarquÃƒÂ©)
         -> hotspot tÃƒÂ©lÃƒÂ©phone -> rover Pico W:4242

Le firmware exige une auth : 1re ligne envoyÃƒÂ©e = "auth <ROVER_TOKEN>".
Un "ping" est envoyÃƒÂ© toutes les 10 s (keepalive anti CGNAT / zombie 60 s).

Usage :
  py client_pc.py --host IP_VPS --token ASTRA-...            # mode interactif
  py client_pc.py --host IP_VPS --token ... --cmd "dist"     # commande unique
  py client_pc.py --host IP_VPS --token ... --video          # affiche juste l'URL vidÃƒÂ©o
  py client_pc.py --host H --token T --script cmds.txt       # envoie un fichier de commandes
  py client_pc.py --host H --token T --plot bat --duration 10 # sparklines ASCII (imu|bat|odo)
  py client_pc.py --host H --token T --csv run.csv --plot odo # log CSV + sparkline
  py client_pc.py --host IP_VPS --token T --tls --cmd ping  # canal CHIFFRE TLS (port 4243)
  py client_pc.py --host H --tls --cacert astra-rover-cert.pem --cmd status
                                                             # TLS + verification du cert
                                                             # (cert auto-signe embarque :
                                                             #  firmware_c/tools/astra-rover-cert.pem)

--plot <imu|bat|odo>  : sparklines ASCII (stdlib, pas de matplotlib) alimentÃƒÂ©es
                        par le flux "telemetry 1" (lignes "tl ..." 15 champs).
                        imu = |a| en g, bat = V batterie, odo = distance integree
                        depuis les 4 canaux moteurs (VMAX=0.5 m/s a 3600).
--csv <fichier>       : chaque ligne reÃƒÂ§ue est loguÃƒÂ©e (ts, elapsed, raw) ; les
                        lignes "tl" ajoutent les 15 champs parsÃƒÂ©s en colonnes.
--script <fichier>    : envoie les commandes du fichier ligne par ligne, avec
                        --delay secondes entre chaque (lignes vides/# = ignorees).
--duration <s>        : temps d'ÃƒÂ©coute aprÃƒÂ¨s --cmd/--script (dÃƒÂ©faut : 1 s pour
                        --cmd seul, 5 s avec --plot/--csv, 2 s aprÃƒÂ¨s --script).

La liste complÃƒÂ¨te des commandes du firmware s'obtient avec la commande "help"
(TCP 4242 ; idem sur BLE via client_ble.py et sur la console USB locale).

VidÃƒÂ©o : ouvrir http://IP_VPS:1984/ dans un navigateur (stream "rovercam").
"""

import argparse
import math
import os
import socket
import sys
import threading
import time
from collections import deque

TCP_PORT = 4242
TLS_PORT = 4243     # canal chiffre (option ROVER_TLS=ON du firmware, altcp_tls + mbedTLS)
PING_EVERY_S = 10
MOT_MAX = 3600
VMAX = 0.5          # m/s a consigne 3600 (meme modele que tests/sim_fw.py)

# sparkline ASCII : 10 niveaux
SPARK = " .:-=+*#%@"


def sparkline(values, width=60):
    """values -> chaÃƒÂ®ne ASCII de longueur <= width (10 niveaux)."""
    if not values:
        return ""
    vals = list(values)[-width:]
    lo, hi = min(vals), max(vals)
    if hi <= lo:
        return SPARK[5] * len(vals)
    out = []
    for v in vals:
        k = int((v - lo) / (hi - lo) * (len(SPARK) - 1))
        out.append(SPARK[k])
    return "".join(out)


def recv_line(sock, buf):
    while b"\n" not in buf[0]:
        d = sock.recv(4096)
        if not d:
            raise ConnectionError("connexion fermee par le rover/relais")
        buf[0] += d
    line, rest = buf[0].split(b"\n", 1)
    buf[0] = rest
    return line.decode(errors="replace").strip()


def parse_tl(line):
    """Parse une ligne telemetry 'tl t c0 c1 c2 c3 ax ay az gx gy gz seq vbat temp'
    (15 champs) -> dict, ou None si ce n'est pas une ligne tl valide."""
    p = line.split()
    if len(p) != 15 or p[0] != "tl":
        return None
    try:
        return {
            "t_us": int(p[1]),
            "c": [int(v) for v in p[2:6]],
            "ax": int(p[6]), "ay": int(p[7]), "az": int(p[8]),
            "gx": int(p[9]), "gy": int(p[10]), "gz": int(p[11]),
            "seq": int(p[12]),
            "vbat": float(p[13]),
            "temp": int(p[14]),
        }
    except ValueError:
        return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", required=True, help="IP publique du VPS Oracle")
    ap.add_argument("--port", type=int, default=None,
                    help="port (defaut : 4243 si --tls, 4242 sinon)")
    ap.add_argument("--tls", action="store_true",
                    help="canal CHIFFRE TLS (port 4243 par defaut) : le token ne transite plus en clair")
    ap.add_argument("--cacert", metavar="FICHIER",
                    help="avec --tls : certificat du rover pour VERIFIER la chaine "
                         "(ex. firmware_c/tools/astra-rover-cert.pem). Sans --cacert : "
                         "cert auto-signe -> verification DESACTIVEE (MITM possible), warning affiche")
    ap.add_argument("--token", default=os.environ.get("ROVER_TOKEN", "ASTRA-SET-PROD-TOKEN-HERE"))
    ap.add_argument("--cmd", help="commande unique ÃƒÂ  envoyer (ex. 'dist', 'move 50 0 0')")
    ap.add_argument("--video", action="store_true", help="affiche l'URL vidÃƒÂ©o et quitte")
    ap.add_argument("--plot", choices=["imu", "bat", "odo"],
                    help="sparkline ASCII de la mÃƒÂ©trique (flux telemetry auto)")
    ap.add_argument("--csv", metavar="FICHIER", help="log CSV de toutes les lignes reÃƒÂ§ues (+ champs tl parsÃƒÂ©s)")
    ap.add_argument("--script", metavar="FICHIER", help="fichier de commandes envoyÃƒÂ©es ligne par ligne")
    ap.add_argument("--delay", type=float, default=0.5, help="dÃƒÂ©lai entre 2 commandes de --script (s)")
    ap.add_argument("--duration", type=float, default=None,
                    help="temps d'ÃƒÂ©coute aprÃƒÂ¨s --cmd/--script (s)")
    args = ap.parse_args()

    if args.video:
        print(f"Video : http://{args.host}:1984/  (stream 'rovercam')")
        return

    # durÃƒÂ©e d'ÃƒÂ©coute par dÃƒÂ©faut selon le mode (--cmd seul = comportement historique 1 s)
    if args.duration is None:
        if args.cmd and not (args.plot or args.csv or args.script):
            args.duration = 1.0
        elif args.script:
            args.duration = 2.0
        else:
            args.duration = 5.0

    port = args.port if args.port is not None else (TLS_PORT if args.tls else TCP_PORT)
    print(f"Connexion ÃƒÂ  {args.host}:{port} {'(TLS)' if args.tls else ''} ...")
    s = socket.create_connection((args.host, port), timeout=10)
    if args.tls:
        import ssl
        if args.cacert:
            # verification de la chaine avec le cert auto-signe du rover comme
            # ancre de confiance. check_hostname off : on se connecte par IP et le
            # cert a CN=astra-rover (SAN DNS:astra-rover), pas d'IP SAN.
            ctx = ssl.create_default_context(cafile=args.cacert)
            ctx.check_hostname = False
            ctx.verify_mode = ssl.CERT_REQUIRED
        else:
            ctx = ssl.create_default_context()
            ctx.check_hostname = False
            ctx.verify_mode = ssl.CERT_NONE
            print("WARNING: --tls sans --cacert : certificat AUTO-SIGNE du rover, "
                  "verification DESACTIVEE -> un MITM sur le relais VPS est possible. "
                  "Utiliser --cacert firmware_c/tools/astra-rover-cert.pem en production.")
        ctx.minimum_version = ssl.TLSVersion.TLSv1_2   # le firmware est TLS 1.2 only
        s = ctx.wrap_socket(s, server_hostname=args.host if args.cacert else None)
        print(f"TLS etabli : {s.version()} / {s.cipher()[0]} "
              f"(peer cert: {s.getpeercert(binary_form=False) is not None})")
    s.settimeout(1.0)
    buf = [b""]
    # lock d'envoi : pinger/reader/main/script peuvent envoyer en parallÃƒÂ¨le ;
    # sur un SSLSocket un sendall concurrent corrompt le record TLS (bug constatÃƒÂ© en sim)
    send_lock = threading.Lock()
    def send(data):
        with send_lock:
            s.sendall(data)
    print("Banner:", recv_line(s, buf))

    send(f"auth {args.token}\n".encode())
    line = recv_line(s, buf)
    print("<-", line)
    if line != "ok auth":
        print("ERREUR : auth refusÃƒÂ©e Ã¢â‚¬â€ vÃƒÂ©rifier ROVER_TOKEN (config.h) et --token")
        sys.exit(2)

    stop = threading.Event()
    t0 = time.time()

    # ---- etat plot/csv ----
    csv_f = None
    csv_lock = threading.Lock()
    if args.csv:
        csv_f = open(args.csv, "w", newline="")
        csv_f.write("ts,elapsed_s,kind,raw,tl_t_us,c0,c1,c2,c3,ax,ay,az,gx,gy,gz,seq,vbat,temp\n")
        csv_f.flush()
        print(f"CSV -> {args.csv}")

    plot_hist = deque(maxlen=120)     # valeurs de la mÃƒÂ©trique choisie
    odo_state = {"dist": 0.0, "last_t_us": None}
    last_render = [0.0]

    def metric_of(tl):
        if args.plot == "imu":
            return math.sqrt(tl["ax"] ** 2 + tl["ay"] ** 2 + tl["az"] ** 2) / 4096.0  # |a| en g
        if args.plot == "bat":
            return tl["vbat"]
        if args.plot == "odo":
            t = tl["t_us"]
            if odo_state["last_t_us"] is not None:
                dt = (t - odo_state["last_t_us"]) / 1e6
                if 0 < dt < 1.0:           # ignore les wraps/aberrations
                    v = -(sum(tl["c"]) / 4.0) / MOT_MAX * VMAX
                    odo_state["dist"] += abs(v) * dt
            odo_state["last_t_us"] = t
            return odo_state["dist"]
        return None

    def render_plot():
        if not args.plot or not plot_hist:
            return
        now = time.time()
        if now - last_render[0] < 0.5:
            return
        last_render[0] = now
        val = plot_hist[-1]
        line = f"{args.plot}: |{sparkline(plot_hist)}| {val:.3f}"
        if sys.stdout.isatty():
            print("\r" + line + "   ", end="", flush=True)
        else:
            print(line, flush=True)

    def log_csv(kind, raw, tl=None):
        if not csv_f:
            return
        ts = time.time()
        row = [time.strftime("%H:%M:%S", time.localtime(ts)), "%.3f" % (ts - t0), kind, raw]
        if tl:
            row += [str(tl["t_us"])] + [str(v) for v in tl["c"]] + \
                   [str(tl["ax"]), str(tl["ay"]), str(tl["az"]), str(tl["gx"]), str(tl["gy"]), str(tl["gz"]),
                    str(tl["seq"]), "%.1f" % tl["vbat"], str(tl["temp"])]
        else:
            row += [""] * 15
        with csv_lock:
            csv_f.write(",".join(row) + "\n")
            csv_f.flush()

    def pinger():
        while not stop.is_set():
            try:
                send(b"ping\n")
            except OSError:
                return
            stop.wait(PING_EVERY_S)

    def reader():
        while not stop.is_set():
            try:
                line = recv_line(s, buf)
            except socket.timeout:
                continue
            except (ConnectionError, OSError):
                print("!! connexion perdue", flush=True)
                stop.set()
                return
            print("<-", line, flush=True)
            tl = parse_tl(line)
            if tl is not None and (args.plot or args.csv):
                if args.plot:
                    m = metric_of(tl)
                    if m is not None:
                        plot_hist.append(m)
                        render_plot()
                log_csv("tl" if tl else "line", line, tl)
            elif args.csv:
                log_csv("line", line)

    # telemetry auto si --plot ou --csv (les lignes "tl" nourrissent plot/csv)
    if args.plot or args.csv:
        send(b"telemetry 1\n")

    threading.Thread(target=pinger, daemon=True).start()
    threading.Thread(target=reader, daemon=True).start()

    if args.script:
        try:
            with open(args.script, "r") as f:
                lines = f.read().splitlines()
        except OSError as e:
            print(f"ERREUR: lecture de {args.script}: {e}")
            lines = []
        n = 0
        for cmd in lines:
            cmd = cmd.strip()
            if not cmd or cmd.startswith("#"):
                continue
            if stop.is_set():
                break
            print("->", cmd, flush=True)
            try:
                send((cmd + "\n").encode())
            except OSError:
                break
            n += 1
            time.sleep(args.delay)
        print(f"Script terminÃƒÂ© : {n} commande(s) envoyÃƒÂ©e(s), ÃƒÂ©coute {args.duration} s ...", flush=True)
        stop.wait(args.duration)
        stop.set()
        if args.plot and sys.stdout.isatty():
            print()  # newline aprÃƒÂ¨s la sparkline en \r
        try:
            send(b"stop\n")   # sÃƒÂ©curitÃƒÂ© : moteurs ÃƒÂ  0 ÃƒÂ  la fermeture
            time.sleep(0.3)
            s.close()
        except OSError:
            pass
        if csv_f:
            csv_f.close()
        return

    if args.cmd:
        send((args.cmd + "\n").encode())
        stop.wait(args.duration)
        stop.set()
        if args.plot and sys.stdout.isatty():
            print()
        if csv_f:
            csv_f.close()
        return

    print("Mode interactif Ã¢â‚¬â€ taper une commande (ping, dist, imu, scan, move vx vy w, stop, diag, reboot,")
    print("  status, time, odo, go <m>, turn <deg>, stall, telemetry 1|0,")
    print("  log start|stop|status|dump|erase, rec <nom>|rec stop, play <nom>, macro list|del|save|load|erase,")
    print("  set <cle> <v>, get [cle], conf save|reset, wifi list|add|del, settoken <t>, help). Ctrl+C pour quitter.")
    try:
        while not stop.is_set():
            cmd = input("> ")
            if not cmd:
                continue
            send((cmd + "\n").encode())
    except (KeyboardInterrupt, EOFError):
        pass
    finally:
        stop.set()
        if args.plot and sys.stdout.isatty():
            print()
        try:
            send(b"stop\n")   # sÃƒÂ©curitÃƒÂ© : moteurs ÃƒÂ  0 ÃƒÂ  la fermeture
            time.sleep(0.3)
            s.close()
        except OSError:
            pass
        if csv_f:
            csv_f.close()


if __name__ == "__main__":
    main()
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
