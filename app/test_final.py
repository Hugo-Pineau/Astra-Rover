#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
test_final.py - Batterie de tests reseau pour le rover Pico W (firmware C, port TCP 4242).

Usage :
  py -3.12 C:\temp\test_final.py <IP_du_rover>            batterie complete
  py -3.12 C:\temp\test_final.py <IP_du_rover> --quick    test rapide (banner + ping x5)
  py -3.12 C:\temp\test_final.py --selftest               selftest sur 127.0.0.1 (mini-serveur local)

Protocole attendu (ligne par ligne, '\n') :
  connexion -> "hello"
  ping      -> "pong"
  imu       -> "imu ax ay az temp gx gy gz" (ou "imu None")
  dist      -> "dist <mm>"
  scan_start-> "scan_begin" puis "pt <angle> <cm|None>" toutes les ~150 ms
  scan_stop -> "scan_end"
  reboot    -> "bye" puis fermeture (watchdog reboot)
PAS de move / go (moteurs au repos).

Etapes :
  1. Ping ICMP x20 + stats (perte, min/moy/max)
  2. TCP 4242 : banner, ping x200 (latence moy/min/max), imu x3, dist x2,
     scan_start + 3 s de points pt, scan_stop, fermeture
  3. Reconnexion rapide x5 (close, 1 s, reopen, ping->pong)
  4. Stabilite 30 s (ping/pong toutes les 100 ms, pertes comptees)
  5. Test "reboot" : envoi de reboot, attente deconnexion, puis surveillance 60 s
     (ping + TCP toutes les 2 s) jusqu'au retour du serveur ; scan d'IP si besoin
     (192.168.137.146, balayage 192.168.137.2..254, 192.168.4.1)
  6. Resume final OK/KO avec chiffres

Robuste : timeouts partout, try/except par etape, jamais de blocage infini.
Code de sortie : 0 si tout OK, 1 sinon.
"""

import os
import re
import socket
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

PORT = 4242
LOG_LINES = []
LOG_FILE = None


def log(msg):
    line = "[%s] %s" % (time.strftime("%H:%M:%S") + ".%03d" % (int(time.time() * 1000) % 1000), msg)
    print(line, flush=True)
    LOG_LINES.append(line)
    if LOG_FILE:
        try:
            with open(LOG_FILE, "a", encoding="utf-8") as f:
                f.write(line + "\n")
        except Exception:
            pass


def stats(lats):
    if not lats:
        return "n/a"
    return "min=%.2f moy=%.2f max=%.2f ms" % (min(lats), sum(lats) / len(lats), max(lats))


# ---------------------------------------------------------------- ICMP ping
def ping_once(ip, timeout_ms=800, hard_timeout=5):
    """Un ping ICMP. Retourne (ok: bool, latence_ms: float|None)."""
    try:
        p = subprocess.run(
            ["ping", "-n", "1", "-w", str(timeout_ms), ip],
            capture_output=True, text=True, timeout=hard_timeout,
        )
        out = (p.stdout or "") + (p.stderr or "")
    except Exception:
        return False, None
    m = re.search(r"(?:temps|time)\s*[=<]\s*(\d*)\s*ms", out, re.IGNORECASE)
    if m:
        lat = float(m.group(1)) if m.group(1) else 0.5
        return True, lat
    if re.search(r"\bTTL\s*=", out, re.IGNORECASE):
        return True, 0.5
    return False, None


def ping_batch(ip, n=20, timeout_ms=800):
    lats = []
    loss = 0
    for _ in range(n):
        ok, lat = ping_once(ip, timeout_ms)
        if ok:
            lats.append(lat if lat is not None else 0.5)
        else:
            loss += 1
    return {"envoyes": n, "recus": n - loss, "perte": loss,
            "perte_pct": (100.0 * loss / n) if n else 100.0,
            "lats": lats, "stats": stats(lats)}


# ---------------------------------------------------------------- TCP client
class RoverConn:
    def __init__(self, ip, port=PORT, timeout=5.0):
        self.sock = socket.create_connection((ip, port), timeout=timeout)
        self.sock.settimeout(timeout)
        self.buf = b""
        self.ip = ip

    def send(self, line):
        self.sock.sendall((line + "\n").encode("utf-8"))

    def readline(self, timeout=3.0):
        """Lit une ligne. Retourne str (sans \n), None si timeout, lève ConnectionError si ferme."""
        deadline = time.perf_counter() + timeout
        while True:
            if b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                return raw.decode("utf-8", "replace").strip()
            rem = deadline - time.perf_counter()
            if rem <= 0:
                return None
            self.sock.settimeout(rem)
            try:
                data = self.sock.recv(4096)
            except socket.timeout:
                return None
            if not data:
                raise ConnectionError("connexion fermee par le rover")
            self.buf += data

    def close(self):
        try:
            self.sock.close()
        except Exception:
            pass


def tcp_probe(ip, port=PORT, connect_timeout=2.0, full=True):
    """Connexion + banner + (optionnel) ping->pong. Retourne (ok, banner, lat_ms)."""
    try:
        c = RoverConn(ip, port, timeout=connect_timeout)
        try:
            banner = c.readline(2.5)
            lat = None
            if full and banner == "hello":
                t0 = time.perf_counter()
                c.send("ping")
                line = c.readline(2.5)
                t1 = time.perf_counter()
                if line == "pong":
                    lat = (t1 - t0) * 1000.0
                else:
                    banner = None
            if banner != "hello":
                return False, banner, None
            return True, banner, lat
        finally:
            c.close()
    except Exception:
        return False, None, None


# ---------------------------------------------------------------- ETAPE 1
def step1_icmp(ip):
    log("ETAPE 1/6 : ping ICMP x20 vers %s (timeout 800 ms)" % ip)
    try:
        r = ping_batch(ip, n=20, timeout_ms=800)
        log("  -> envoyes=%d recus=%d perdus=%d (%.0f%%) %s" %
            (r["envoyes"], r["recus"], r["perte"], r["perte_pct"], r["stats"]))
        r["ok"] = r["perte"] == 0
        return r
    except Exception as e:
        log("  -> ERREUR: %r" % e)
        return {"ok": False, "err": repr(e)}


# ---------------------------------------------------------------- ETAPE 2
def step2_tcp(ip, port=PORT):
    log("ETAPE 2/6 : TCP %s:%d (banner, ping x200, imu x3, dist x2, scan 3 s)" % (ip, port))
    r = {"ok": False}
    conn = None
    try:
        conn = RoverConn(ip, port, timeout=5.0)
        log("  connecte a %s:%d" % (ip, port))
        banner = conn.readline(3.0)
        log("  banner = %r" % banner)
        r["banner"] = banner
        if banner != "hello":
            log("  KO: banner attendu 'hello'")
            return r

        # ping x200 avec latence
        lats = []
        loss = 0
        t_start = time.perf_counter()
        for i in range(200):
            t0 = time.perf_counter()
            conn.send("ping")
            line = conn.readline(2.0)
            t1 = time.perf_counter()
            if line == "pong":
                lats.append((t1 - t0) * 1000.0)
            else:
                loss += 1
                log("  ping #%d sans pong (reponse=%r)" % (i + 1, line))
        dur = time.perf_counter() - t_start
        r["ping200"] = {"envoyes": 200, "recus": 200 - loss, "perdus": loss,
                        "stats": stats(lats), "duree_s": round(dur, 2)}
        log("  ping x200 : recus=%d perdus=%d %s (duree %.2f s)" %
            (200 - loss, loss, r["ping200"]["stats"], dur))

        # imu x3
        imus = []
        for i in range(3):
            conn.send("imu")
            line = conn.readline(2.0)
            imus.append(line)
            log("  imu #%d -> %r" % (i + 1, line))
        r["imu"] = imus
        r["imu_ok"] = all(x is not None and x.startswith("imu") for x in imus)

        # dist x2
        dists = []
        for i in range(2):
            conn.send("dist")
            line = conn.readline(2.0)
            dists.append(line)
            log("  dist #%d -> %r" % (i + 1, line))
        r["dist"] = dists
        r["dist_ok"] = all(x is not None and x.startswith("dist") for x in dists)

        # scan_start + 3 s de points + scan_stop
        conn.send("scan_start")
        first = conn.readline(2.0)
        log("  scan_start -> %r" % first)
        r["scan_begin_ok"] = (first == "scan_begin")
        pts = 0
        autres = []
        t_end = time.perf_counter() + 3.0
        while time.perf_counter() < t_end:
            rem = t_end - time.perf_counter()
            line = conn.readline(max(rem, 0.05))
            if line is None:
                if time.perf_counter() >= t_end:
                    break
                continue
            if line.startswith("pt"):
                pts += 1
            else:
                autres.append(line)
        log("  3 s de scan : %d lignes 'pt' recues, autres=%r" % (pts, autres[:5]))
        r["scan_pts"] = pts
        conn.send("scan_stop")
        got_end = False
        t_end = time.perf_counter() + 3.0
        while time.perf_counter() < t_end:
            line = conn.readline(max(t_end - time.perf_counter(), 0.05))
            if line is None:
                break
            if line == "scan_end":
                got_end = True
                break
        r["scan_end_ok"] = got_end
        log("  scan_stop -> scan_end=%s" % got_end)

        r["ok"] = (r["imu_ok"] and r["dist_ok"] and r["scan_begin_ok"]
                   and pts > 0 and got_end and loss == 0)
        return r
    except Exception as e:
        log("  ERREUR: %r" % e)
        r["err"] = repr(e)
        return r
    finally:
        if conn:
            conn.close()
            log("  connexion fermee")


# ---------------------------------------------------------------- ETAPE 3
def step3_reconnect(ip, port=PORT):
    log("ETAPE 3/6 : reconnexion rapide x5 (close, 1 s, reopen, ping->pong)")
    r = {"ok": True, "details": []}
    for i in range(5):
        try:
            time.sleep(1.0)
            t0 = time.perf_counter()
            ok, banner, lat = tcp_probe(ip, port, connect_timeout=4.0, full=True)
            dt = (time.perf_counter() - t0) * 1000.0
            r["details"].append({"i": i + 1, "ok": ok, "banner": banner,
                                 "lat_ms": round(lat, 2) if lat else None,
                                 "open_ms": round(dt, 1)})
            log("  tentative %d/5 : ok=%s banner=%r lat=%s ms (ouverture %.0f ms)" %
                (i + 1, ok, banner, ("%.2f" % lat) if lat else "-", dt))
            if not ok:
                r["ok"] = False
        except Exception as e:
            r["ok"] = False
            r["details"].append({"i": i + 1, "ok": False, "err": repr(e)})
            log("  tentative %d/5 : ERREUR %r" % (i + 1, e))
    return r


# ---------------------------------------------------------------- ETAPE 4
def step4_stability(ip, port=PORT, duree=30.0, periode=0.1):
    log("ETAPE 4/6 : stabilite %.0f s (ping/pong toutes les %.0f ms)" % (duree, periode * 1000))
    r = {"ok": False}
    conn = None
    try:
        conn = RoverConn(ip, port, timeout=5.0)
        banner = conn.readline(3.0)
        if banner != "hello":
            log("  KO banner=%r" % banner)
            return r
        start = time.perf_counter()
        i = 0
        sent = recv = 0
        lats = []
        while True:
            now = time.perf_counter()
            if now - start >= duree or i >= 1000:
                break
            sent += 1
            t0 = time.perf_counter()
            conn.send("ping")
            line = conn.readline(0.6)
            t1 = time.perf_counter()
            if line == "pong":
                recv += 1
                lats.append((t1 - t0) * 1000.0)
            else:
                log("  perte ping #%d (reponse=%r) a t+%.1f s" % (sent, line, now - start))
            i += 1
            nxt = start + i * periode
            d = nxt - time.perf_counter()
            if d > 0:
                time.sleep(d)
        r["envoyes"] = sent
        r["recus"] = recv
        r["perdus"] = sent - recv
        r["stats"] = stats(lats)
        r["duree_s"] = round(time.perf_counter() - start, 1)
        r["ok"] = (sent > 0 and r["perdus"] == 0)
        log("  -> envoyes=%d recus=%d perdus=%d %s sur %.1f s" %
            (sent, recv, r["perdus"], r["stats"], r["duree_s"]))
        return r
    except Exception as e:
        log("  ERREUR: %r" % e)
        r["err"] = repr(e)
        return r
    finally:
        if conn:
            conn.close()


# ---------------------------------------------------------------- ETAPE 5
def sweep_subnet(port, exclude, timeout=0.8, workers=64):
    """Balaye 192.168.137.2..254 en parallele (connect + banner). Retourne IP ou None."""
    hosts = ["192.168.137.%d" % i for i in range(2, 255) if ("192.168.137.%d" % i) not in exclude]
    found = []

    def probe(h):
        ok, banner, _ = tcp_probe(h, port, connect_timeout=timeout, full=False)
        return h if (ok and banner == "hello") else None

    with ThreadPoolExecutor(max_workers=workers) as ex:
        for res in ex.map(probe, hosts):
            if res:
                found.append(res)
    for h in found:
        ok, banner, lat = tcp_probe(h, port, connect_timeout=2.0, full=True)
        if ok:
            return h
    return None


def step5_reboot(ip, port=PORT, wait_s=60.0):
    log("ETAPE 5/6 : test 'reboot' (envoi, attente deconnexion, surveillance %d s)" % wait_s)
    r = {"ok": False}
    try:
        conn = RoverConn(ip, port, timeout=5.0)
        banner = conn.readline(3.0)
        log("  connecte, banner=%r" % banner)
        t0 = time.perf_counter()
        conn.send("reboot")
        bye = conn.readline(3.0)
        log("  reponse a 'reboot' : %r" % bye)
        r["bye"] = (bye == "bye")
        # attendre la fermeture de la connexion
        closed = False
        try:
            while True:
                if conn.readline(5.0) is None:
                    closed = True
                    break
        except (ConnectionError, OSError):
            closed = True
        conn.close()
        r["deconnexion"] = closed
        log("  deconnexion constatee=%s (bye=%s)" % (closed, r["bye"]))
    except Exception as e:
        log("  ERREUR envoi reboot: %r" % e)
        r["err"] = repr(e)
        t0 = time.perf_counter()

    # surveillance jusqu'au retour du serveur
    candidates = [ip]
    for c in ("192.168.137.146", "192.168.4.1"):
        if c not in candidates:
            candidates.append(c)
    do_sweep = ip.startswith("192.168.137.")
    exclude = set(candidates)
    deadline = t0 + wait_s
    last_sweep = 0.0
    found_ip = None
    cycle = 0
    log("  surveillance : ping + TCP toutes les 2 s, candidats=%r, sweep=%s" % (candidates, do_sweep))
    while time.perf_counter() < deadline:
        cycle += 1
        t_cycle = time.perf_counter()
        # ping ICMP des candidats connus (parallele, court)
        with ThreadPoolExecutor(max_workers=4) as ex:
            pings = dict(zip(candidates, list(ex.map(lambda c: ping_once(c, 300, 2), candidates))))
        # TCP sur les candidats connus
        for c in candidates:
            ok, banner, lat = tcp_probe(c, port, connect_timeout=1.0, full=True)
            if ok:
                found_ip = c
                break
        # balayage du sous-réseau toutes les ~6 s si rien trouve
        if found_ip is None and do_sweep and (t_cycle - last_sweep) >= 6.0:
            last_sweep = t_cycle
            log("  cycle %d : balayage 192.168.137.2..254..." % cycle)
            h = sweep_subnet(port, exclude)
            if h:
                found_ip = h
        if found_ip is not None:
            break
        if cycle % 5 == 0 or any(pings.values()):
            pstr = " ".join("%s:%s" % (c, "OK" if v[0] else "-") for c, v in pings.items())
            log("  cycle %d (t+%.0f s) : rien, ping[%s]" % (cycle, time.perf_counter() - t0, pstr))
        # attendre le prochain cycle de 2 s
        nxt = t_cycle + 2.0
        d = nxt - time.perf_counter()
        if d > 0:
            time.sleep(d)

    if found_ip is not None:
        t_found = time.perf_counter()
        ok, banner, lat = tcp_probe(found_ip, port, connect_timeout=3.0, full=True)
        r["ok"] = ok and banner == "hello"
        r["nouvelle_ip"] = found_ip
        r["delai_retour_s"] = round(t_found - t0, 1)
        r["banner_retour"] = banner
        r["lat_pong_ms"] = round(lat, 2) if lat else None
        log("  ROVER DE RETOUR sur %s apres %.1f s : banner=%r pong lat=%s ms" %
            (found_ip, r["delai_retour_s"], banner, ("%.2f" % lat) if lat else "-"))
    else:
        r["ok"] = False
        log("  KO : rover injoignable apres %d s de surveillance" % wait_s)
    return r


# ---------------------------------------------------------------- resume
def print_summary(results):
    log("=" * 70)
    log("RESUME FINAL")
    log("=" * 70)
    def mark(ok):
        return "OK " if ok else "KO "
    r1, r2, r3, r4, r5 = results
    log("%s 1. ICMP x20          : recus=%s/%s perte=%.0f%% %s" %
        (mark(r1.get("ok")), r1.get("recus", "?"), r1.get("envoyes", "?"),
         r1.get("perte_pct", 100), r1.get("stats", "")))
    p = r2.get("ping200", {})
    log("%s 2. TCP 4242          : banner=%r ping200 recus=%s perdus=%s %s | imu_ok=%s dist_ok=%s scan_pts=%s scan_end=%s" %
        (mark(r2.get("ok")), r2.get("banner"), p.get("recus", "?"), p.get("perdus", "?"),
         p.get("stats", ""), r2.get("imu_ok"), r2.get("dist_ok"),
         r2.get("scan_pts"), r2.get("scan_end_ok")))
    n_ok = sum(1 for d in r3.get("details", []) if d.get("ok"))
    log("%s 3. Reconnexion x5    : %d/5 OK" % (mark(r3.get("ok")), n_ok))
    log("%s 4. Stabilite 30 s    : envoyes=%s recus=%s perdus=%s %s" %
        (mark(r4.get("ok")), r4.get("envoyes", "?"), r4.get("recus", "?"),
         r4.get("perdus", "?"), r4.get("stats", "")))
    log("%s 5. Reboot            : deconnexion=%s bye=%s retour_ip=%s apres %s s banner=%r" %
        (mark(r5.get("ok")), r5.get("deconnexion"), r5.get("bye"),
         r5.get("nouvelle_ip", "-"), r5.get("delai_retour_s", "-"), r5.get("banner_retour")))
    all_ok = all(r.get("ok") for r in results)
    log("=" * 70)
    log("VERDICT GLOBAL : %s" % ("TOUS LES TESTS SONT OK" if all_ok else "AU MOINS UN TEST EN ECHEC"))
    log("=" * 70)
    return all_ok


# ---------------------------------------------------------------- selftest
def run_selftest(port=PORT):
    """Mini-serveur local qui imite le protocole rover sur 127.0.0.1."""
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", port))
    srv.listen(8)
    srv.settimeout(1.0)
    log("[selftest] mini-serveur sur 127.0.0.1:%d" % port)

    def emitter(send, stop_flag):
        a = 0
        d = 1
        while not stop_flag.is_set():
            send("pt %d %d" % (a, 40 + (a % 7)))
            a += 10 * d
            if a >= 180 or a <= 0:
                d = -d
            time.sleep(0.15)

    def handle(c):
        try:
            c.settimeout(5.0)
            buf = b""
            c.sendall(b"hello\n")
            stop_flag = threading.Event()
            th = None
            while True:
                try:
                    data = c.recv(4096)
                except socket.timeout:
                    continue
                if not data:
                    break
                buf += data
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    cmd = raw.decode("utf-8", "replace").strip()
                    if cmd == "ping":
                        c.sendall(b"pong\n")
                    elif cmd == "imu":
                        c.sendall(b"imu 100 200 300 25 1 2 3\n")
                    elif cmd == "dist":
                        c.sendall(b"dist 123\n")
                    elif cmd == "scan_start":
                        c.sendall(b"scan_begin\n")
                        stop_flag.clear()
                        th = threading.Thread(target=emitter, args=(lambda l: c.sendall((l + "\n").encode()), stop_flag), daemon=True)
                        th.start()
                    elif cmd == "scan_stop":
                        stop_flag.set()
                        c.sendall(b"scan_end\n")
                    elif cmd == "reboot":
                        c.sendall(b"bye\n")
                        time.sleep(0.2)
                        c.close()
                        return
        except Exception:
            pass
        finally:
            try:
                c.close()
            except Exception:
                pass

    def accept_loop():
        while True:
            try:
                c, _ = srv.accept()
                threading.Thread(target=handle, args=(c,), daemon=True).start()
            except socket.timeout:
                continue
            except Exception:
                break

    threading.Thread(target=accept_loop, daemon=True).start()
    return "127.0.0.1"


# ---------------------------------------------------------------- main
def main():
    global LOG_FILE
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    flags = [a for a in sys.argv[1:] if a.startswith("--")]
    quick = "--quick" in flags
    selftest = "--selftest" in flags

    if selftest:
        ip = run_selftest(PORT)
    elif args:
        ip = args[0]
    else:
        print("usage: test_final.py <IP> [--quick] | --selftest", flush=True)
        return 2

    safe = ip.replace(".", "_")
    LOG_FILE = r"C:\temp\test_final_%s_%s.log" % (safe, time.strftime("%Y%m%d_%H%M%S"))
    log("=== test_final.py demarre, cible=%s:%d, log=%s ===" % (ip, PORT, LOG_FILE))

    if quick:
        ok_all = True
        for i in range(5):
            ok, banner, lat = tcp_probe(ip, PORT, connect_timeout=5.0, full=True)
            log("quick ping %d/5 : ok=%s banner=%r lat=%s ms" % (i + 1, ok, banner, ("%.2f" % lat) if lat else "-"))
            ok_all = ok_all and ok
            time.sleep(0.5)
        log("QUICK %s" % ("OK" if ok_all else "KO"))
        return 0 if ok_all else 1

    results = []
    results.append(step1_icmp(ip))
    results.append(step2_tcp(ip, PORT))
    results.append(step3_reconnect(ip, PORT))
    results.append(step4_stability(ip, PORT, duree=30.0, periode=0.1))
    results.append(step5_reboot(ip, PORT, wait_s=60.0))
    all_ok = print_summary(results)
    log("fin du script, verdict=%s" % ("OK" if all_ok else "KO"))
    return 0 if all_ok else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        log("interrompu par l'utilisateur")
        sys.exit(130)
