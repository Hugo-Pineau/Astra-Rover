#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""conn_watchdog.py — PoC PHASE 1 [1.1] option B : fiabiliser le relais actuel
(Tailscale via hotspot téléphone, ou frp via VPS) pour viser une connexion
« infinie » PC -> rover, SANS nouveau matériel.

Ce que fait ce watchdog (côté PC, stdlib uniquement) :

  1. Heartbeat : envoie `ping` toutes les `--heartbeat` s et exige `pong`
     dans `--hb-timeout` s. Au-delà, le lien est déclaré mort -> reconnexion.
  2. Reconnexion agressive : backoff `--backoff-min` -> `--backoff-max`
     (ex. 1 s -> 30 s), `--max-retry 0` = infini (jamais d'abandon).
  3. File d'attente de commandes offline : une commande non dangereuse
     (`status`, `speed`, `get`, ...) soumise pendant la perte est mise en
     file et rejouée proprement à la reconnexion. Les consignes MOTEUR
     (`move`, `mot`, `go`, `turn`, `play`) ne sont JAMAIS rejouées après
     une reconnexion (règle de sécurité du projet) : elles sont refusées
     immédiatement (`offline_motion`) et un `stop` est émis à chaque
     reconnexion. Avec `--no-queue`, toute commande hors ligne échoue
     proprement (`offline`) sans rien mettre en file.
  4. Journal horodaté + stats (uptime, reconnexions, RTT, file) en fin de run.

Le rover, lui, a déjà : reconnexion WiFi auto + hard reset CYW43 + reboot si
60 s sans lien (wifi.c), stop à la perte du client, et un seul client TCP.
Ce PoC ne touche pas au firmware.

Exemples
    # lien réel (tailnet / frp / local)
    py infra\\pc\\conn_watchdog.py --host 100.75.57.23 --token "$ROVER_TOKEN"
    py infra\\pc\\conn_watchdog.py --host 10.194.178.52 --cmd "status" --cmd "get bat_crit_v"

    # démo hors ligne contre un faux rover embarqué (pertes scriptées)
    py infra\\pc\\conn_watchdog.py --simulate
    py infra\\pc\\conn_watchdog.py --simulate --sim-drop 3:8 --sim-drop 20:5 \\
        --cmd "status" --cmd-delay 5 --cmd "move 30 0 0" --cmd-delay 6 --duration 35

Options
    --host H          adresse du rover / relais (défaut ROVER_HOST)
    --port P          4242 par défaut
    --token T         token (défaut ROVER_TOKEN, sinon placeholder PHASE1 [1.3])
    --heartbeat S     période du ping (défaut 10)
    --hb-timeout S    délai max du pong avant de déclarer le lien mort (défaut 5)
    --backoff-min S   1.0   --backoff-max S   30.0   (backoff exponentiel borné)
    --max-retry N     0 = infini (défaut 0)
    --cmd "ligne"     commande à soumettre (répétable) ; --cmd-delay S la retarde
    --no-queue        pas de file : commande hors ligne = échec propre immédiat
    --duration S      durée du run (défaut 0 = infini, Ctrl+C pour arrêter)
    --simulate        démarre un faux rover local avec pertes scriptées
    --sim-port P      port du faux rover (défaut 14242)
    --sim-drop T:D    fenêtre de perte à T s pendant D s (répétable)
    --sim-latency MS  latence ajoutée aux réponses (simule CGNAT/DERP)
    --json            stats en JSON à la fin
"""

import argparse
import collections
import json
import os
import select
import socket
import sys
import threading
import time

PORT_DEFAUT = 4242
# PHASE1 [1.3] : placeholder du firmware (config.h ROVER_TOKEN), jamais un secret.
TOKEN_DEFAUT = 'ASTRA-SET-PROD-TOKEN-HERE'

# Consignes moteur : JAMAIS rejouées après une reconnexion (règle de sécurité).
MOTION_CMDS = ('move', 'mot', 'go', 'turn', 'play')


def log(msg):
    sys.stderr.write('[%s] %s\n' % (time.strftime('%H:%M:%S'), msg))
    sys.stderr.flush()


# ------------------------------------------------------------------ client TCP
class RoverClient:
    """Un client TCP du rover : bannière hello, auth, lignes '\n'."""

    def __init__(self, host, port, token, timeout=5.0):
        self.host, self.port, self.token = host, port, token
        self.timeout = timeout
        self.sock = None
        self.buf = b''

    def connect(self):
        """Connecte + hello + auth. Retourne (ok, réponse_auth)."""
        s = socket.create_connection((self.host, self.port), timeout=self.timeout)
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        s.settimeout(self.timeout)
        self.sock = s
        self.buf = b''
        banniere = self.recv_line(self.timeout)
        if banniere is None or not banniere.startswith('hello'):
            self.close()
            return False, 'pas de bannière hello (%r)' % banniere
        self.send_line('auth ' + self.token)
        rep = self.recv_line(self.timeout)
        if rep != 'ok auth':
            self.close()
            return False, rep or 'timeout auth'
        return True, rep

    def send_line(self, line):
        if self.sock is None:
            raise OSError('socket fermee')
        self.sock.sendall((line.rstrip('\n') + '\n').encode())

    def recv_line(self, timeout):
        """Lit une ligne, ou None si timeout/fermeture."""
        fin = time.time() + timeout
        while True:
            if b'\n' in self.buf:
                ligne, self.buf = self.buf.split(b'\n', 1)
                return ligne.decode(errors='replace').strip()
            reste = fin - time.time()
            if reste <= 0 or self.sock is None:
                return None
            try:
                r, _, _ = select.select([self.sock], [], [], reste)
            except (OSError, ValueError):
                return None
            if not r:
                return None
            try:
                d = self.sock.recv(4096)
            except OSError:
                return None
            if not d:
                return None
            self.buf += d

    def fileno(self):
        return self.sock.fileno() if self.sock else -1

    def close(self):
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None
        self.buf = b''


# ------------------------------------------------------------------ watchdog
class ConnWatchdog:
    """Supervise le lien vers le rover : heartbeat, reconnexion, file offline."""

    def __init__(self, host, port, token, heartbeat_s=10.0, hb_timeout=5.0,
                 backoff_min=1.0, backoff_max=30.0, max_retry=0, queue=True,
                 logger=log):
        self.host, self.port, self.token = host, port, token
        self.heartbeat_s, self.hb_timeout = heartbeat_s, hb_timeout
        self.backoff_min, self.backoff_max = backoff_min, backoff_max
        self.max_retry = max_retry          # 0 = infini
        self.queue_enabled = queue
        self.log = logger or (lambda m: None)
        self.client = None
        self.online = False
        self.file = collections.deque()     # commandes non-motion en attente
        self.lock = threading.Lock()
        self.stop_flag = False
        self.t0 = None
        self._offline_since = None
        self.stats = dict(connects=0, reconnects=0, auth_fail=0, heartbeats_ok=0,
                          heartbeats_ko=0, queued=0, flushed=0, dropped_motion=0,
                          offline_refused=0, downtime_s=0.0, last_rtt_ms=None,
                          rtt_max_ms=None)
        self.events = []

    def _event(self, msg):
        self.events.append((time.time() - (self.t0 or time.time()), msg))
        self.log(msg)

    def submit(self, cmd):
        """Soumet une commande. Retourne 'sent' | 'queued' | 'offline' |
        'offline_motion' (consigne moteur hors ligne : refusée, jamais rejouée)."""
        premier = cmd.split(None, 1)[0] if cmd.split() else ''
        with self.lock:
            if not self.online:
                if premier in MOTION_CMDS:
                    self.stats['offline_refused'] += 1
                    self._event('REFUS securite: consigne moteur hors ligne non mise en file: %r' % cmd)
                    return 'offline_motion'
                if not self.queue_enabled:
                    self.stats['offline_refused'] += 1
                    return 'offline'
                self.file.append(cmd)
                self.stats['queued'] += 1
                self._event('hors ligne: %r mis en file (%d en attente)' % (cmd, len(self.file)))
                return 'queued'
        try:
            self.client.send_line(cmd)
            return 'sent'
        except OSError:
            return 'offline'

    def _try_connect(self):
        c = RoverClient(self.host, self.port, self.token, timeout=max(3.0, self.hb_timeout))
        ok, rep = c.connect()
        if ok:
            self.client = c
            self.online = True
            self.stats['connects'] += 1
            if self._offline_since is not None:
                self.stats['downtime_s'] += time.time() - self._offline_since
                self._offline_since = None
            self._event('connecte %s:%d (auth ok)' % (self.host, self.port))
            return True
        self.stats['essais'] = self.stats.get('essais', 0) + 1
        if rep and ('err auth' in rep or 'lockout' in rep):
            self.stats['auth_fail'] += 1
            self._event('auth refusee (%s) — PAS de retry auto (anti-bruteforce, 5 essais = lockout 60 s)' % rep)
            return False
        self._event('connexion impossible (%s)' % rep)
        return False

    def _go_offline(self, raison):
        if not self.online:
            return
        with self.lock:
            self.online = False
        if self._offline_since is None:
            self._offline_since = time.time()
        self._event('lien perdu (%s) -> reconnexion agressive' % raison)
        if self.client:
            self.client.close()
            self.client = None

    def _flush_queue(self):
        """À la reconnexion : stop de sécurité d'abord, puis on vide la file.
        Les consignes moteur n'y sont jamais (voir submit)."""
        try:
            self.client.send_line('stop')   # sécurité : jamais de consigne active qui traine
        except OSError:
            pass
        while True:
            with self.lock:
                if not self.file:
                    break
                cmd = self.file.popleft()
            try:
                self.client.send_line(cmd)
                self.stats['flushed'] += 1
                self._event('file rejouee apres reconnexion: %r' % cmd)
            except OSError:
                with self.lock:
                    self.file.appendleft(cmd)
                break

    def run(self, duration_s=0.0):
        """Boucle principale. duration_s=0 -> infini (stop() pour arrêter)."""
        self.t0 = time.time()
        fin = self.t0 + duration_s if duration_s > 0 else None
        delai = self.backoff_min
        dernier_hb = 0.0
        dernier_online = time.time()
        while not self.stop_flag:
            if fin is not None and time.time() >= fin:
                break
            if not self.online:
                if self._try_connect():
                    delai = self.backoff_min
                    dernier_hb = time.time()
                    dernier_online = time.time()
                    with self.lock:
                        self.stats['reconnects'] += 1
                    self._flush_queue()
                else:
                    if self.max_retry and self.stats.get('essais', 0) >= self.max_retry:
                        self._event('abandon apres %d essais' % self.max_retry)
                        break
                    time.sleep(delai)
                    delai = min(delai * 2.0, self.backoff_max)
                continue
            # en ligne : heartbeat + lecture des lignes entrantes (warn, etc.)
            now = time.time()
            if now - dernier_hb >= self.heartbeat_s:
                dernier_hb = now
                t = time.time()
                try:
                    self.client.send_line('ping')
                except OSError:
                    self._go_offline('envoi ping impossible')
                    continue
                # attend 'pong' jusqu'à hb-timeout ; les autres lignes (réponses
                # des commandes de la file, alertes...) sont journalisées et sautées
                fin_hb = time.time() + self.hb_timeout
                rep = None
                while time.time() < fin_hb:
                    l = self.client.recv_line(max(0.05, fin_hb - time.time()))
                    if l is None:
                        break
                    if l == 'pong':
                        rep = 'pong'
                        break
                    if l:
                        self._event('rover> %s' % l)
                if rep == 'pong':
                    rtt = (time.time() - t) * 1000.0
                    self.stats['heartbeats_ok'] += 1
                    self.stats['last_rtt_ms'] = round(rtt, 1)
                    self.stats['rtt_max_ms'] = round(max(self.stats['rtt_max_ms'] or 0.0, rtt), 1)
                else:
                    self.stats['heartbeats_ko'] += 1
                    self._go_offline('pas de pong dans %.0f s (%r)' % (self.hb_timeout, rep))
                    continue
            # draine les lignes entrantes (alertes rover) sans bloquer
            try:
                r, _, _ = select.select([self.client.sock], [], [], 0.2)
            except (OSError, ValueError):
                self._go_offline('select en erreur')
                continue
            if r:
                rep = self.client.recv_line(0.01)
                if rep is None:
                    self._go_offline('lecture fermee')
                    continue
                if rep:
                    self._event('rover> %s' % rep)
            if self.online:
                dernier_online = time.time()
        # bilan
        total = time.time() - self.t0
        if self._offline_since is not None:   # encore hors ligne à la fin
            self.stats['downtime_s'] += total - (self._offline_since - self.t0)
            self._offline_since = None
        up = total - self.stats['downtime_s']
        self.stats['uptime_s'] = round(up, 1)
        self.stats['total_s'] = round(total, 1)
        self.stats['dispo_pct'] = round(100.0 * up / total, 2) if total > 0 else 100.0
        if self.client:
            self.client.close()
        self.online = False
        return self.stats

    def stop(self):
        self.stop_flag = True


# ------------------------------------------------------------------ faux rover (simulation)
class MockRover(threading.Thread):
    """Faux rover TCP pour tester le watchdog sans matériel.

    drops : liste de (debut_s, duree_s) relatives au démarrage du serveur :
            pendant la fenêtre, les connexions sont refusées et le client
            courant est coupé (simule perte WiFi / CGNAT / relais down).
    latency_ms : latence ajoutée à chaque réponse (simule DERP/CGNAT).
    """

    def __init__(self, host='127.0.0.1', port=14242,
                 token=TOKEN_DEFAUT, drops=(), latency_ms=0.0, lockout=False):
        super().__init__(daemon=True)
        self.host, self.port = host, port
        self.token = token
        self.drops = list(drops)
        self.latency_ms = latency_ms
        self.lockout = lockout
        self.received = []            # commandes reçues après auth
        self._lock = threading.Lock()
        self._srv = None
        self._clients = set()
        self._t0 = None
        self._stop = False

    def _in_drop(self, now):
        for debut, duree in self.drops:
            if debut <= now < debut + duree:
                return True
        return False

    def run(self):
        self._t0 = time.time()
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind((self.host, self.port))
        srv.listen(4)
        srv.settimeout(0.2)
        self._srv = srv
        self.port = srv.getsockname()[1]
        while not self._stop:
            now = time.time() - self._t0
            if self._in_drop(now):
                # coupe les clients actifs
                with self._lock:
                    cls = list(self._clients)
                for c in cls:
                    try:
                        c.shutdown(socket.SHUT_RDWR)
                    except OSError:
                        pass
                    try:
                        c.close()
                    except OSError:
                        pass
                with self._lock:
                    self._clients = set()
            try:
                conn, _ = srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            if self._in_drop(time.time() - self._t0):
                conn.close()          # refuse pendant la perte
                continue
            with self._lock:
                self._clients.add(conn)
            threading.Thread(target=self._handle, args=(conn,), daemon=True).start()
        srv.close()

    def _handle(self, conn):
        conn.settimeout(0.5)
        buf = b''
        try:
            conn.sendall(b'hello\n')
            r = self._readline(conn, buf)
            if r is None:
                return
            ligne, buf = r
            if not ligne.startswith('auth '):
                conn.sendall(b'err unknown\n')
                return
            if ligne[5:] != self.token:
                conn.sendall(b'err auth\n')
                return
            conn.sendall(b'ok auth\n')
            while not self._stop:
                if self._in_drop(time.time() - self._t0):
                    return  # la fenêtre de perte coupera la socket
                r = self._readline(conn, buf)
                if r is None:
                    return
                ligne, buf = r
                with self._lock:
                    self.received.append(ligne)
                if self.latency_ms:
                    time.sleep(self.latency_ms / 1000.0)
                rep = self._reply(ligne)
                if rep:
                    conn.sendall(rep)
        except OSError:
            pass
        finally:
            with self._lock:
                self._clients.discard(conn)
            try:
                conn.close()
            except OSError:
                pass

    def _readline(self, conn, buf):
        """Lit une ligne ; socket.timeout (0,5 s) = on reboucle tant que le run
        n'est ni arrêté ni dans une fenêtre de perte."""
        while b'\n' not in buf:
            if self._stop or self._in_drop(time.time() - self._t0):
                return None
            try:
                d = conn.recv(4096)
            except socket.timeout:
                continue
            except OSError:
                return None
            if not d:
                return None
            buf += d
        ligne, reste = buf.split(b'\n', 1)
        return ligne.decode(errors='replace').strip(), reste

    def _reply(self, ligne):
        p = ligne.split()
        if not p:
            return b''
        c = p[0]
        if c == 'ping':
            return b'pong\n'
        if c == 'status':
            return ('status uptime_s=42 wifi=sta ssid=RoverPC ip=10.194.178.52 rssi=-45 '
                    'bat=7.2 temp_c=31.0 tilt=0 lockout=%d ota=none vbus=0 pm=off\n'
                    % (1 if self.lockout else 0)).encode()
        if c in MOTION_CMDS and self.lockout:
            return b'err lockout\n'
        if c == 'move':
            return b'ok move\n'
        if c == 'auth':
            return b'ok auth\n'
        return ('ok %s\n' % c).encode()

    def shutdown(self):
        self._stop = True


# ------------------------------------------------------------------ main
def parse_drop(spec):
    debut, duree = spec.split(':')
    return (float(debut), float(duree))


def main():
    try:
        sys.stdout.reconfigure(errors='replace')
    except (AttributeError, ValueError):
        pass
    ap = argparse.ArgumentParser(description='Watchdog de connexion rover (PHASE1 1.1 option B)')
    ap.add_argument('--host', default=os.environ.get('ROVER_HOST', ''))
    ap.add_argument('--port', type=int, default=int(os.environ.get('ROVER_PORT', PORT_DEFAUT)))
    ap.add_argument('--token', default=os.environ.get('ROVER_TOKEN', TOKEN_DEFAUT))
    ap.add_argument('--heartbeat', type=float, default=10.0)
    ap.add_argument('--hb-timeout', type=float, default=5.0)
    ap.add_argument('--backoff-min', type=float, default=1.0)
    ap.add_argument('--backoff-max', type=float, default=30.0)
    ap.add_argument('--max-retry', type=int, default=0, help='0 = infini')
    ap.add_argument('--cmd', action='append', default=[], help='commande à soumettre (répétable)')
    ap.add_argument('--cmd-delay', type=float, default=0.0, help='retarde les --cmd de S secondes')
    ap.add_argument('--no-queue', action='store_true', help='pas de file : échec propre hors ligne')
    ap.add_argument('--duration', type=float, default=0.0, help='0 = infini')
    ap.add_argument('--simulate', action='store_true', help='faux rover local avec pertes scriptées')
    ap.add_argument('--sim-port', type=int, default=14242)
    ap.add_argument('--sim-drop', action='append', default=[], help='fenêtre de perte "debut:duree" (s), répétable')
    ap.add_argument('--sim-latency', type=float, default=0.0, help='latence réponse mock (ms)')
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args()

    mock = None
    host, port = args.host, args.port
    if args.simulate:
        drops = [parse_drop(d) for d in args.sim_drop] or [(3.0, 8.0)]
        mock = MockRover(port=args.sim_port, token=args.token, drops=drops,
                         latency_ms=args.sim_latency)
        mock.start()
        time.sleep(0.2)
        host, port = mock.host, mock.port
        log('simulation: faux rover sur %s:%d, pertes=%s, latence=%.0f ms'
            % (host, port, drops, args.sim_latency))
    elif not host:
        print('ERREUR : --host manquant (ou ROVER_HOST, ou --simulate)', file=sys.stderr)
        return 1

    wd = ConnWatchdog(host, port, args.token, heartbeat_s=args.heartbeat,
                      hb_timeout=args.hb_timeout, backoff_min=args.backoff_min,
                      backoff_max=args.backoff_max, max_retry=args.max_retry,
                      queue=not args.no_queue)

    # soumission différée des --cmd (permet de tomber dans une fenêtre de perte en sim)
    def soumettre_cmds():
        if args.cmd_delay > 0:
            time.sleep(args.cmd_delay)
        for c in args.cmd:
            r = wd.submit(c)
            log('submit %r -> %s' % (c, r))

    th_cmds = threading.Thread(target=soumettre_cmds, daemon=True)
    th_cmds.start()
    log('watchdog demarre: %s:%d heartbeat=%.0fs hb-timeout=%.0fs queue=%s'
        % (host, port, args.heartbeat, args.hb_timeout, not args.no_queue))
    try:
        stats = wd.run(args.duration if args.duration > 0 else 0.0)
    except KeyboardInterrupt:
        wd.stop()
        stats = wd.stats
    finally:
        if mock:
            mock.shutdown()

    if args.json:
        print(json.dumps(stats, indent=2, ensure_ascii=False))
    else:
        print('--- bilan watchdog ---')
        for k, v in stats.items():
            print('  %-16s %s' % (k, v))
    return 0


if __name__ == '__main__':
    sys.exit(main())
