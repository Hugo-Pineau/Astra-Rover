#!/usr/bin/env python3
# rover_app.py — APPLICATION UNIQUE du rover (Pico W, TCP 4242).
# Pages :
#   Conduite : ZQSD + A/E hold-to-move (clavier ou pave), vitesse 15..40 %, pivots, STOP
#   Moteurs  : test individuel M1..M4 (mot m1..m4), impulsion duree reglee, presets
#   Capteurs : imu, bat, diag, pinscan, i2csc, odo/go/turn
#   Vidéo    : flux MJPEG du telephone (pull :8081 ou push :9090)
#   Console  : envoi libre de commandes + historique + log colore du trafic
# Usage : py -3.12 C:\temp\rover_app.py [IP]
import json
import math
import os
import queue
import select
import socket
import sys
import threading
import time
from collections import deque
from itertools import count as _itercount
import tkinter as tk
from tkinter import ttk

# UI moderne (theme sombre + widgets custom) — fallback sur le look ttk de base si absent
try:
    import rover_ui_theme as THEME
    import rover_widgets as WDG
    HAS_UI = True
except Exception:
    THEME = None
    WDG = None
    HAS_UI = False

# Shell facon VS Code/Linear (TopBar + Sidebar + StatusBar + Card arrondies)
try:
    import rover_ui_layout as LAY
    HAS_LAYOUT = True
except Exception:
    LAY = None
    HAS_LAYOUT = False

# ---------------------------------------------------------------- profils de lien
# local (WiFi/hotspot) | relais (VPS frp) | tailnet (Tailscale) -> rover_conn.py
try:
    import rover_conn as CONN
except Exception:
    CONN = None

CFG = CONN.charger() if CONN else {'actif': 'local', 'profils': {}}
PROFIL = CFG.get('actif', 'local')
PORT = int(os.environ.get('ROVER_PORT', 4242))
PING_EVERY_S = 10                       # keepalive : NAT + anti "client inactif 60 s"
TOKEN_DEFAUT = 'ASTRA-CHANGE-ME-7f3d9a2c'

if len(sys.argv) > 1:
    IP = sys.argv[1]                    # py rover_app.py <IP>
elif os.environ.get('ROVER_HOST'):
    IP = os.environ['ROVER_HOST']       # set ROVER_HOST=<ip VPS ou tailnet>
elif CONN:
    IP = CONN.resoudre(CFG)[0] or '10.194.178.52'
else:
    IP = '10.194.178.52'

# move vx vy w : vx=avant, vy>0 = DROITE physique (firmware inverse vy), w=rotation.
# Touches type jeu video (hold-to-move). Convention carte : x=avant, y=GAUCHE (donc droite = -y).
DIRS = {
    'z': (100, 0, 0),
    's': (-100, 0, 0),
    'q': (0, -100, 0),
    'd': (0, 100, 0),
    'a': (0, 0, -100),
    'e': (0, 0, 100),
}


def _est_reponse_de(stop_on, v):
    """La ligne `v` est-elle la reponse attendue de la commande `stop_on` ?

    Formes reelles du firmware : 'pong' pour ping, 'ok <mot>[ ...]' (ok status...,
    ok move, ok stop), '<mot> ...' (speed 20, bat 6.7, odo ...) et 'err ...'.
    L'ancien matching (v.startswith(stop_on)) ratait 'ok status up=...' et 'pong'
    -> chaque poll attendait le timeout PLEIN -> secondes de latence apparente
    sur le lien BLE (~60 ms reels).
    """
    if stop_on == 'ping':
        return v == 'pong'
    return (v.startswith(stop_on) or
            v.startswith('ok ' + stop_on) or
            v.startswith('err'))


# ---------------------------------------------------------------- reseau
class Rover:
    """Connexion TCP + thread lecteur + RECONNEXION AUTOMATIQUE.

    Le lien traverse souvent un relais (VPS frp) ou le tailnet : il tombe
    (CGNAT, 4G, doze Android, zombie inactif du firmware). L'objet survit donc
    a la coupure et se reconnecte seul ; l'app est prevenu par deux evenements
    deposes dans self.q :
        ('__lost__', raison)         lien perdu     -> "reconnexion..."
        ('__reconnected__', banner)  lien retabli   -> l'app renvoie speed/telemetry
    La derniere consigne de MOUVEMENT n'est JAMAIS rejouee (securite) :
    a la reconnexion les commandes de l'ancien lien sont jetees, seul 'stop'
    survit (un stop est toujours sur).
    Emission : send() ne touche PAS au socket — il depose dans une file a
    priorite (prio 0 = 'stop', prio 1 = le reste) drainee par un thread
    ecrivain unique. Le 'stop' saute devant la file de 'move', et un sendall
    lent ne bloque ni l'UI ni le clavier.
    Timeouts separes : 5 s pour l'ecriture (sendall), select 50 ms pour la
    lecture — un sendall lent ne declare PLUS le lien mort (avant,
    settimeout(0.05) sur tout le socket tuait la connexion).
    Un 'ping' part toutes les PING_EVERY_S secondes : il entretient la
    translation NAT du relais et evite le drop "client inactif 60 s".
    """

    SEND_TIMEOUT_S = 5.0                # timeout sendall : lent != lien mort
    RECV_POLL_S = 0.05                   # granularite select() du lecteur

    def __init__(self, ip, log, port=PORT, token=None):
        self.ip = ip
        self.port = port
        self.log = log
        self.token = token if token is not None else os.environ.get('ROVER_TOKEN', TOKEN_DEFAUT)
        self.q = queue.Queue()
        self.buf = b''
        self.speed_pct = 25              # suivi des 'speed N' -> correction de derive
        self.drift_dps = DRIFT_DPS       # correction live (slider dev), init depuis rover_calib.json
        self.drift_dps_back = DRIFT_DPS_BACK
        self.s = None
        self.alive = False
        self.want_alive = True          # False apres close() : plus de reconnexion
        self.banner = None
        self.auth_ok = False
        self.nb_liens = 0               # connexions reussies depuis le demarrage
        self._sock_lock = threading.Lock()
        self._epoch = 0                 # incremente a chaque (re)connexion
        self._send_q = queue.PriorityQueue()   # (prio 0=stop, 1=autres, seq, cmd, quiet)
        self._send_seq = _itercount()         # tri FIFO au sein d'une meme priorite
        # 1re connexion : leve OSError (l'app affiche l'erreur, pas de retry auto)
        self.banner, self.auth_ok = self._handshake()
        self.nb_liens = 1
        threading.Thread(target=self._reader, daemon=True).start()
        threading.Thread(target=self._writer, daemon=True).start()
        threading.Thread(target=self._pinger, daemon=True).start()

    def _handshake(self):
        """Connecte, lit la banniere 'hello', envoie 'auth <token>'. Leve OSError."""
        s = socket.create_connection((self.ip, self.port), timeout=5)
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)   # pas de Nagle sur lien relaye
        # Timeout ECRITURE uniquement : la lecture passe par select() (voir _reader).
        s.settimeout(self.SEND_TIMEOUT_S)
        with self._sock_lock:
            self.s = s
            self.buf = b''
            self._epoch += 1        # les commandes de l'ancien lien seront jetees
        banner = self._readline_direct(s, 3.0)
        # Auth ROVER_TOKEN : le token n'est JAMAIS logge.
        # Les vieux firmwares repondent "err unknown" -> on continue sans auth.
        auth_ok = False
        try:
            s.sendall(('auth ' + self.token + '\n').encode())
            rep = self._readline_direct(s, 1.5)
            auth_ok = (rep == 'ok auth')
        except OSError:
            pass
        with self._sock_lock:
            if not self.want_alive:
                try:
                    s.close()
                except OSError:
                    pass
                raise OSError('arret demande')
            self.alive = True
        return banner, auth_ok

    def _readline_direct(self, s, timeout):
        """Lit une ligne en direct (handshake seulement, avant le thread lecteur)."""
        end = time.time() + timeout
        while time.time() < end:
            if b'\n' in self.buf:
                l, self.buf = self.buf.split(b'\n', 1)
                return l.decode(errors='replace').strip()
            # select() et non le timeout du socket : la granularite reste 50 ms
            # meme si le socket porte un settimeout(5 s) pour l'ecriture.
            try:
                r, _, _ = select.select([s], [], [], self.RECV_POLL_S)
            except (OSError, ValueError):
                return None
            if not r:
                continue
            try:
                d = s.recv(4096)
            except OSError:
                return None
            if not d:
                return None
            self.buf += d
        return None

    def _mark_lost(self, raison):
        with self._sock_lock:
            if not self.alive:
                return
            self.alive = False
            s, self.s = self.s, None
        try:
            if s is not None:
                s.close()
        except OSError:
            pass
        self.q.put(('__lost__', raison))

    def _reader(self):
        while self.want_alive:
            if not self.alive:
                if not self._reconnect():
                    return
            s = self.s
            if s is None:
                self._mark_lost('socket absente')
                continue
            # Lecture : select 50 ms puis recv (le recv ne bloque pas, la
            # socket est deja lisible). Le settimeout(5 s) ne sert qu'a
            # l'ecriture — il ne peut plus tuer le lien ici.
            try:
                r, _, _ = select.select([s], [], [], self.RECV_POLL_S)
            except (OSError, ValueError) as e:
                self._mark_lost(str(e))
                continue
            if not r:
                continue
            try:
                d = s.recv(4096)
            except OSError as e:
                self._mark_lost(str(e))
                continue
            if not d:
                self._mark_lost('fermee par le rover/relais')
                continue
            self.buf += d
            while b'\n' in self.buf:
                l, self.buf = self.buf.split(b'\n', 1)
                self.q.put(('line', l.decode(errors='replace').strip()))

    def _reconnect(self):
        """Reessais 1, 1.8, 3.2, 5, 5... s jusqu'au retour du lien."""
        delay = 1.0
        while self.want_alive and not self.alive:
            try:
                banner, auth_ok = self._handshake()
            except OSError:
                time.sleep(delay)
                delay = min(5.0, delay * 1.8)
                continue
            self.banner, self.auth_ok = banner, auth_ok
            self.nb_liens += 1
            self.q.put(('__reconnected__', banner or ''))
            return True
        return False

    def _pinger(self):
        """Keepalive : entretient la NAT du relais, evite le drop inactif 60 s."""
        while self.want_alive:
            time.sleep(PING_EVERY_S)
            if self.alive:
                self.send('ping', quiet=True)

    def line(self, t=3.0):
        end = time.time() + t
        while time.time() < end:
            try:
                k, v = self.q.get(timeout=0.05)
            except queue.Empty:
                continue
            if k == 'line':
                return v
            if k == '__closed__':
                return None
            self.q.put((k, v))
            time.sleep(0.02)
        return None

    def lines(self, t=3.0, stop_on=None):
        """Draine des lignes de self.q pendant t s.

        Sorties anticipees (anti-latence) :
        - stop_on : prefixe attendu (ex. 'status') -> retour DES reception ;
        - si la file etait VIDE au depart, la 1re ligne non-'tl ' recue est
          forcement la reponse directe a la commande qui vient d'etre envoyee
          -> retour immediat (avant, on attendait le timeout PLEIN).
        Ne vole pas les reponses des AUTRES envoyeurs : un 'pong' (ping
        keepalive, move...) ou un echo 'ok ...' recus en attendant stop_on
        sont remis dans la file POUR LEUR PROPRIETAIRE — sauf si la ligne
        est justement la reponse attendue.
        Les lignes 'tl ' restent absorbees (telemetry) et les evenements
        internes sont remis dans la file pour les autres consommateurs.
        """
        out = []
        end = time.time() + t
        depart_vide = self.q.empty()
        while time.time() < end:
            try:
                k, v = self.q.get(timeout=0.05)
            except queue.Empty:
                continue
            if k == 'line':
                if stop_on is not None and (v == 'pong' or v == 'ok' or v.startswith('ok ')):
                    # reponse eventuelle d'une AUTRE commande : remise en file,
                    # SAUF si c'est la reponse attendue de stop_on.
                    if not _est_reponse_de(stop_on, v):
                        self.q.put((k, v))     # on ne la vole pas
                        continue                # (sans sleep : cf. ci-dessous)
                out.append(v)
                if stop_on is not None and _est_reponse_de(stop_on, v):
                    break                   # la reponse attendue (ou un err)
                if stop_on is None and depart_vide and not v.startswith('tl '):
                    break                   # file vide au depart : ligne = reponse directe
            elif k == '__closed__':
                break
            else:
                self.q.put((k, v))
                time.sleep(0.02)   # evenements internes : evite le hot-loop get/put
        return out

    def send(self, c, quiet=False):
        """Depose la commande dans la file d'emission (prio 0 = stop).

        Ne touche pas au socket : jamais de blocage de l'UI/clavier, et le
        'stop' saute devant les 'move' en attente. Les commandes deposees
        sur un lien mort sont jetees par l'ecrivain (sauf 'stop').

        CORRECTION DE DERIVE CENTRALISEE ICI : tout 'move vx 0 0' (avant ou
        arriere pur) recoit la composante w de rover_calib.json, QUEL QUE
        soit l'appelant (Tk, webui /api/send, /api/cmd, client_pc). Comme
        c'est la couche la plus basse, aucune double correction n'est
        possible. Le 'speed N' courant est suivi ici pour le calcul.
        """
        c = self._apply_drift(str(c))
        with self._sock_lock:
            if not self.alive or self.s is None:
                return False
            epoch = self._epoch
        prio = 0 if c.split(' ', 1)[0] == 'stop' else 1
        self._send_q.put((prio, next(self._send_seq), epoch, c, quiet))
        return True

    def _apply_drift(self, c):
        """Correction de derive, version runtime et centralisee.

        Toute commande 'move' en conduite dominante avant/arriere
        (|vx| > |vy|) recoit une composante w :
            w += round(radians(drift_dps) / om * 100),  om = (speed/100)*WMAX
        drift_dps / drift_dps_back sont lus en live sur self (modifiables
        a chaud via set_drift / le slider dev), initialises depuis
        rover_calib.json. 'speed N' met a jour self.speed_pct.
        """
        if c.startswith('speed'):
            try:
                self.speed_pct = max(0, min(100, int(c.split()[1])))
            except (ValueError, IndexError):
                pass
            return c
        if not c.startswith('move '):
            return c
        try:
            p = c.split()
            vx, vy, w = int(p[1]), int(p[2]), int(p[3])
        except (ValueError, IndexError):
            return c
        if vx != 0 and abs(vy) < abs(vx):
            drift = self.drift_dps if vx > 0 else self.drift_dps_back
            om = (self.speed_pct / 100.0) * WMAX
            if om > 0 and drift != 0:
                w = w + int(round(math.radians(drift) / om * 100))
                w = max(-100, min(100, w))
                return 'move %d %d %d' % (vx, vy, w)
        return c

    def set_drift(self, dps, back=None):
        """Reglage LIVE de la correction (slider dev) : dps en dps (gyro)."""
        self.drift_dps = float(dps)
        if back is not None:
            self.drift_dps_back = float(back)

    def _writer(self):
        """Thread ecrivain unique : draine la file a priorite vers le socket."""
        while self.want_alive:
            try:
                prio, seq, epoch, c, quiet = self._send_q.get(timeout=0.2)
            except queue.Empty:
                continue
            with self._sock_lock:
                s = self.s
                alive = self.alive
                epoch_courant = self._epoch
            if not alive or s is None:
                continue               # lien mort : jetee (stop inclus, inutile)
            if epoch != epoch_courant and c.split(' ', 1)[0] != 'stop':
                continue               # vieille commande d'un lien precedent : JETEE
            try:
                s.sendall((c + '\n').encode())
            except socket.timeout:
                # Ecriture lente (relais encombre) : ce n'est PAS un lien mort.
                if not quiet:
                    self.log('!! ecriture lente, cmd perdue: ' + c)
                continue
            except OSError as e:
                self._mark_lost(str(e))
                continue
            if not quiet:
                self.log('>> ' + c)

    def close(self):
        self.want_alive = False
        self._mark_lost('arret demande')
        self.q.put(('__closed__', ''))


# ---------------------------------------------------------------- carte PC
# Toute l'integration de position est faite ICI (PC) a partir des donnees
# brutes envoyees par le rover : lignes "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz"
# (c* = consignes moteurs envoyees, imu en LSB brut ±8g -> 4096 LSB/g).
MOT_MAX = 3600.0
VMAX = 1.45   # m/s a PWM plein (mesure live 28/11 : move 20 @ speed 20 -> ~0.058 m/s a 4 %)
WMAX = 6.9    # rad/s a PWM plein (mesure live 28/11 : w=100 @ speed 30 -> gz ~ -118 dps a 30 %)

# ---- odometrie encodeurs (firmware BLE natif, projet 2) ----
# Exigence projet 2 : la distance parcourue est calculee via le DIAMETRE DES
# ROUES (circonference = pi * diametre) x ticks encodeurs, PAS au temps x consigne.
ODO_DIAMETRE_M = 0.068        # diametre de roue (m) — a calibrer sur le rover reel
ODO_TICKS_PAR_TOUR = 585      # impulsions encodeur par tour de roue
ODO_M_PAR_TICK = math.pi * ODO_DIAMETRE_M / ODO_TICKS_PAR_TOUR   # metres par tick
ODO_ENTRAXE_M = 0.16          # entraxe roues G/D (m) — pour le cap
ODO_TICK_SIGN = 1.0           # -1 si les encodeurs DECREMENTENT en avancant (a calibrer)
ODO_CAP_SIGN = 1.0            # -1 si le cap tourne a l'envers (a calibrer, cf. _integre_odo)

CALIB_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rover_calib.json')


def _load_calib():
    try:
        with open(CALIB_PATH) as f:
            return json.load(f)
    except Exception:
        return {}


_CALIB = _load_calib()
if 'vmax' in _CALIB:
    VMAX = float(_CALIB['vmax'])
if 'wmax' in _CALIB:
    WMAX = float(_CALIB['wmax'])

_SOI = b"\xff\xd8"; _EOI = b"\xff\xd9"


def _jpeg_end(buf, k):
    """Indice de fin (exclusif) du VRAI EOI du JPEG dont le SOI est en k, ou -1 si incomplet.

    Walk des marqueurs JPEG (stuffing FF00 + RST D0-D7 geres dans le scan) : immune aux
    FFD9 embarques avant le vrai EOI (miniature EXIF, tables DQT/DHT) qui tronquaient les
    frames servies (affichage vert/violet)."""
    n = len(buf); p = k + 2
    while p + 1 < n:
        if buf[p] != 0xFF:
            p += 1
            continue
        m = buf[p + 1]
        if m == 0xFF:
            p += 1
            continue
        if m == 0x00 or m == 0x01 or 0xD0 <= m <= 0xD7:   # stuffing / TEM / RST
            p += 2
            continue
        if m == 0xD8:                                     # SOI
            p += 2
            continue
        if m == 0xD9:                                     # EOI
            return p + 2
        if p + 4 > n:
            return -1
        if m == 0xDA:                                     # SOS : header (longueur) puis scan entropique
            p += 2 + ((buf[p + 2] << 8) | buf[p + 3])
            while p + 1 < n:
                if buf[p] == 0xFF:
                    m2 = buf[p + 1]
                    if m2 == 0x00 or 0xD0 <= m2 <= 0xD7:   # stuffing / RST dans le scan
                        p += 2
                        continue
                    break                                 # vrai marker (EOI, SOS suivant, ...)
                p += 1
            continue
        p += 2 + ((buf[p + 2] << 8) | buf[p + 3])         # segment avec longueur
    return -1


def _jpeg_ok(data):
    """Une frame servable DOIT etre un JPEG complet : SOI (FFD8) ... vrai EOI (FFD9) en fin."""
    if not data or len(data) < 4 or data[:2] != _SOI:
        return False
    return _jpeg_end(data, 0) == len(data)


def _norm_boundary(ct):
    """Content-Type 'multipart/...; boundary=frame' -> delimiteur reel b'--frame' (RFC 2046 :
    sur le fil, chaque part est precedee de '--' + boundary). Sans ce prefixe, l'ancien code
    matchait 'frame' n'importe ou (y compris DANS la payload JPEG) et servait des frames coupees."""
    if "boundary=" not in ct:
        return None
    b = ct.split("boundary=")[-1].split(";")[0].strip().strip('"').encode()
    if b and not b.startswith(b"--"):
        b = b"--" + b
    return b or None


def _part_payload(part):
    """Coupe une part multipart en (headers, payload) ; tronque au Content-Length si present."""
    k = part.find(b"\r\n\r\n")
    if k >= 0:
        hdr, data = part[:k], part[k + 4:]
    else:
        k = part.find(b"\n\n")
        if k < 0:
            return b"", part
        hdr, data = part[:k], part[k + 2:]
    if data.endswith(b"\r\n"):
        data = data[:-2]
    elif data.endswith(b"\n"):
        data = data[:-1]
    for line in hdr.replace(b"\r\n", b"\n").split(b"\n"):
        if line.lower().startswith(b"content-length:"):
            try:
                cl = int(line.split(b":", 1)[1].strip())
                if 0 < cl <= len(data):
                    data = data[:cl]
            except Exception:
                pass
    return hdr, data


class MjpegReader(threading.Thread):
    """Lit un flux MJPEG (multipart/x-mixed-replace) et garde la derniere frame *complete*.

    Correctif frames vertes/violettes : une frame n'est publiee que si c'est un JPEG entier
    (SOI..vrai EOI, Content-Length respecte). Une part tronquee ou corrompue est IGNOREE :
    on garde la frame precedente (fallback) — jamais de frame partielle servie au decodeur.
    """
    def __init__(self, url, log):
        super().__init__(daemon=True)
        self.url = url; self.log = log
        self.stop_ev = threading.Event()
        self._frame = None; self._lock = threading.Lock()
        self.fps = 0.0; self.err = None; self.running = False
        self.seq = 0; self.t_last = 0.0; self.dropped = 0

    def _store(self, data):
        """Stocke la frame UNIQUEMENT si JPEG complet ; sinon False (la precedente reste)."""
        if not _jpeg_ok(data):
            self.dropped += 1
            return False
        with self._lock:
            self._frame = data
            self.seq += 1
            self.t_last = time.time()
        return True

    def _tick_fps(self, n, t0):
        el = time.time() - t0
        if el >= 1.0:
            self.fps = n / el
            return 0, time.time()
        return n, t0

    def run(self):
        import http.client, urllib.parse
        try:
            u = urllib.parse.urlparse(self.url)
            conn = http.client.HTTPConnection(u.hostname, u.port or 8080, timeout=5)
            conn.request("GET", u.path or "/video")
            r = conn.getresponse()
            ct = r.getheader("Content-Type") or ""
            boundary = _norm_boundary(ct) or b"--frame"   # defaut = delimiteur du tel (MjpegServer.kt)
            self.running = True
            buf = b""
            n = 0; t0 = time.time()
            while not self.stop_ev.is_set():
                chunk = r.read1(65536)
                if not chunk:
                    break
                buf += chunk
                while True:
                    i = buf.find(boundary)
                    if i < 0:
                        # ne garde que la fin du buffer (une boundary coupe peut trainer)
                        keep = len(boundary) - 1
                        if len(buf) > keep:
                            buf = buf[-keep:]
                        break
                    if i > 0:
                        buf = buf[i:]           # elague le garbage avant la boundary
                        i = 0
                    j = buf.find(boundary, len(boundary))
                    if j < 0:
                        # part pas encore terminee : publier la JPEG des que SOI..vrai EOI complets
                        k = buf.find(_SOI, len(boundary))
                        e = _jpeg_end(buf, k) if k >= 0 else -1
                        if e > 0:
                            if self._store(buf[k:e]):
                                n, t0 = self._tick_fps(n + 1, t0)
                            buf = buf[e:]
                        elif len(buf) > 4000000:
                            buf = buf[-2000000:]
                        break
                    part = buf[len(boundary):j]
                    buf = buf[j:]
                    _hdr, data = _part_payload(part)
                    if self._store(data):
                        n, t0 = self._tick_fps(n + 1, t0)
        except Exception as e:
            self.err = str(e)
        finally:
            self.running = False

    def stop(self):
        self.stop_ev.set()

    def latest(self):
        with self._lock:
            return self._frame

    def stats(self):
        with self._lock:
            return {'seq': self.seq, 't_last': self.t_last, 'fps': self.fps,
                    'dropped': self.dropped, 'running': self.running, 'err': self.err}

class PushReader(threading.Thread):
    """Reçoit un flux MJPEG POUSSE par le telephone (connexion entrante sur port local)."""
    def __init__(self, port, log):
        super().__init__(daemon=True)
        self.port = port; self.log = log
        self.stop_ev = threading.Event()
        self._frame = None; self._lock = threading.Lock()
        self.fps = 0.0; self.err = None; self.running = False
        self.seq = 0; self.t_last = 0.0   # n° de frame + horodatage (détection flux périmé)
        self.dropped = 0                  # parts invalides ignorées (jamais servies)

    def _store(self, data):
        """Stocke la frame UNIQUEMENT si JPEG complet (SOI..vrai EOI) ; sinon False
        -> on garde la frame précédente (fallback), jamais de frame partielle servie."""
        if not _jpeg_ok(data):
            self.dropped += 1
            return False
        with self._lock:
            self._frame = data
            self.seq += 1
            self.t_last = time.time()
        return True

    def _tick_fps(self, n, t0):
        el = time.time() - t0
        if el >= 1.0:
            self.fps = n / el
            return 0, time.time()
        return n, t0

    def run(self):
        import socket as _s
        srv = None
        try:
            srv = _s.socket(); srv.setsockopt(_s.SOL_SOCKET, _s.SO_REUSEADDR, 1)
            srv.bind(("0.0.0.0", self.port)); srv.listen(1); srv.settimeout(1.0)
            self.running = True
            self.log("push: écoute sur port %d (attente du téléphone…)" % self.port)
            while not self.stop_ev.is_set():
                try:
                    conn, addr = srv.accept()
                except _s.timeout:
                    continue
                self.log("push: connexion reçue de %s" % (addr,))
                try:
                    conn.setsockopt(_s.IPPROTO_TCP, _s.TCP_NODELAY, 1)   # anti-stall Nagle (40-200 ms) sur le flux push
                except Exception:
                    pass
                conn.settimeout(5.0)
                buf = b""
                boundary = b"--frame"   # delimiteur par defaut (MjpegServer.kt BOUNDARY="frame" -> "--frame")
                n = 0; t0 = time.time()
                try:
                    while not self.stop_ev.is_set():
                        try:
                            chunk = conn.recv(65536)
                        except _s.timeout:
                            break
                        if not chunk:
                            break
                        buf += chunk
                        # si le flux commence par un en-tete HTTP, lire la boundary declaree
                        if buf.startswith(b"HTTP"):
                            hend = buf.find(b"\r\n\r\n")
                            if hend >= 0:
                                head = buf[:hend].decode("latin-1", "replace")
                                for line in head.split("\r\n"):
                                    if line.lower().startswith("content-type:"):
                                        nb = _norm_boundary(line)
                                        if nb:
                                            boundary = nb
                                buf = buf[hend + 4:]
                            else:
                                if len(buf) > 65536:
                                    buf = b""
                                continue
                        bl = len(boundary)
                        while True:
                            i = buf.find(boundary)
                            if i < 0:
                                # elague le garbage avant une boundary eventuellement coupee en fin de buffer
                                keep = bl - 1
                                if len(buf) > keep:
                                    buf = buf[-keep:]
                                break
                            if i > 0:
                                buf = buf[i:]
                                i = 0
                            j = buf.find(boundary, bl)
                            if j < 0:
                                # pas de boundary suivante : extraire la JPEG des que SOI..vrai EOI complets
                                # -> la frame est dispo immédiatement, sans attendre la frame suivante
                                k = buf.find(_SOI, bl)
                                e = _jpeg_end(buf, k) if k >= 0 else -1
                                if e > 0:
                                    if self._store(buf[k:e]):
                                        n, t0 = self._tick_fps(n + 1, t0)
                                    buf = buf[e:]
                                    continue
                                if len(buf) > 4000000:
                                    buf = buf[-2000000:]
                                break
                            part = buf[bl:j]; buf = buf[j:]
                            _hdr, data = _part_payload(part)
                            if self._store(data):
                                n, t0 = self._tick_fps(n + 1, t0)
                finally:
                    conn.close()
            srv.close()
        except Exception as e:
            self.err = str(e)
        finally:
            if srv is not None:
                try: srv.close()
                except Exception: pass
            self.running = False

    def stop(self):
        self.stop_ev.set()

    def latest(self):
        with self._lock:
            return self._frame

    def stats(self):
        with self._lock:
            return {'seq': self.seq, 't_last': self.t_last, 'fps': self.fps,
                    'dropped': self.dropped, 'running': self.running, 'err': self.err}

DRIFT_DPS = float(_CALIB.get('drift_dps', 0.0))
DRIFT_DPS_BACK = float(_CALIB.get('drift_dps_back', -DRIFT_DPS))
ROT_DPS = {int(k): float(v) for k, v in _CALIB.get('rot_dps', {}).items()}
GZ_SCALE = float(_CALIB.get('gz_scale', 1.0))


def rot_rate_dps(speed_pct):
    """Taux de rotation reel (dps) a w=100 pour un speed donne, par interpolation
    de la table mesuree (le taux n'est pas lineaire a cause des frottements)."""
    if not ROT_DPS:
        return math.degrees((speed_pct / 100.0) * WMAX)
    ks = sorted(ROT_DPS)
    if speed_pct <= ks[0]:
        return ROT_DPS[ks[0]] * speed_pct / ks[0]
    if speed_pct >= ks[-1]:
        return ROT_DPS[ks[-1]] * speed_pct / ks[-1]
    for i in range(len(ks) - 1):
        if ks[i] <= speed_pct <= ks[i + 1]:
            f = (speed_pct - ks[i]) / (ks[i + 1] - ks[i])
            return ROT_DPS[ks[i]] + f * (ROT_DPS[ks[i + 1]] - ROT_DPS[ks[i]])
    return ROT_DPS[ks[-1]]


class Mapper:
    def __init__(self):
        self.reset()

    def reset(self):
        self.x = self.y = self.th = 0.0
        self.vx = self.vy = 0.0
        self.slip = 1.0
        self.traj = deque(maxlen=512)
        self._last_t = None
        self._last_seq = None
        self.gz_bias = 0.0
        self.gz_sigma = 1.0
        self._gz_cal = []
        self.gz_calibrated = False
        self.th_gyro = 0.0
        self._gz_med = deque(maxlen=3)
        self.use_gyro = bool(_CALIB.get('gyro_heading', True))
        self.vbat_nom = float(_CALIB.get('vbat_nom', 7.4))
        self.vbat_comp = bool(_CALIB.get('vbat_comp', True))
        self.vbat = None
        self.temp = None
        self.diag = {'n': 0, 'bad_dt': 0, 'dup': 0, 'zupt': 0, 'gyro_lost': 0}
        self._zupt_cnt = 0
        self._stop_since = None
        self._prev_vcmd = 0.0
        self._stall_t = 0.0
        self._was_stopped = True
        # ---- telemetrie NOUVEAU format 'tl bat=.. dist=.. odo=.. c0=.. v=..' ----
        self.dist_cm = None        # derniere distance sonar (cm) ; None = KO/absente
        self.odo_m = 0.0           # distance odo firmware (moyenne |ticks| x m/tick)
        self.ticks = None          # derniers compteurs encodeurs cumules [c0..c3]
        self.v_ms = None           # vitesse calculee par le firmware (m/s)
        self._odo_prev = None      # compteurs precedents (integration par deltas)
        self.odo_ok = False        # True des que des deltas encodeurs ont ete integres

    def feed_line(self, l, speed_pct=None):
        """Parse une ligne 'tl ...' et integre la pose. Retourne True si ok.

        Deux formats acceptes :
        - NOUVEAU (firmware BLE natif, projet 2) : 'tl bat=<V> dist=<cm> odo=<m>
          c0=<t> c1=<t> c2=<t> c3=<t> v=<m/s>' -> odometrie ENCODEURS via le
          diametre de roue (feed_tl_kv) ;
        - ANCIEN (firmware TCP firmware_c_ble) : 'tl <t_us> c0..c3 ax..gz [seq]
          [vbat] [temp]' -> integration temps x consigne (feed), conservee en
          REPLI tant qu'il n'y a pas de donnees odo encodeurs.
        """
        if self.feed_tl_kv(l):
            return True
        p = l.split()
        if len(p) < 12 or p[0] != 'tl':
            return False
        try:
            t_us = int(p[1])
            c = [int(p[2 + i]) for i in range(4)]
            imu = None if p[6] == '-' else [int(p[6 + i]) for i in range(6)]
            seq = int(p[12]) if len(p) > 12 else None
            vbat = float(p[13]) if len(p) > 13 and p[13] not in ('-', 'None') else None
            temp = int(p[14]) if len(p) > 14 else None
        except ValueError:
            return False
        self.feed(t_us, c, imu, speed_pct, seq=seq, vbat=vbat, temp=temp)
        return True

    def feed_tl_kv(self, l):
        """Parse le NOUVEAU format 'tl bat=.. dist=.. odo=.. c0=.. c1=.. c2=.. c3=.. v=..'
        (firmware BLE natif, ligne autonome a 10 Hz, prefixee 'tl ') : met a jour
        l'etat (bat, dist sonar, ticks, dist odo, vitesse) et integre la pose par
        ODOMETRIE ENCODEURS. Retourne False si la ligne n'est pas de ce format
        (l'ancien parseur prend alors le relais)."""
        p = l.split()
        if len(p) < 2 or p[0] != 'tl' or '=' not in p[1]:
            return False
        kv = {}
        for tok in p[1:]:
            k, _, val = tok.partition('=')
            if k:
                kv[k] = val
        try:
            bat = float(kv.get('bat', '-1'))
            dist = float(kv.get('dist', '-1'))
            odo = float(kv.get('odo', '0'))
            ticks = [int(kv.get('c%d' % i, '0')) for i in range(4)]
            v = float(kv.get('v', '0'))
        except ValueError:
            return False
        # sentinelle -1 = capteur KO (convention firmware) -> None cote PC
        self.vbat = bat if bat > 0 else None
        self.dist_cm = dist if dist >= 0 else None
        self.odo_m = odo
        self.v_ms = v
        self.ticks = ticks
        self._integre_odo(ticks)
        return True

    def _integre_odo(self, ticks):
        """Integre x/y/cap a partir des DELTAS de compteurs encodeurs (roues).

        CHOIX DOCUMENTE — deltas SIGNES dc_i = ticks_i - prev_i (pas |dc_i| comme
        dans la formule litterale de la spec) : avec des valeurs absolues, un
        pivot sur place donnerait dG = dD (cap invisible -> les pivots asservis,
        qui bouclent sur mapper.th_gyro, ne termineraient JAMAIS) et une marche
        arriere deplacerait la pose vers l'AVANT. En signe, avec le diametre de
        roue : dG/dD = parcours roues gauches (M1,M2) / droites (M3,M4),
        avance ds = (dG + dD) / 2 le long du cap, cap += (dD - dG) / entraxe.
        Le signe global est calibre par ODO_TICK_SIGN / ODO_CAP_SIGN (sens de
        comptage des encodeurs a verifier sur le rover reel) ; ODO_CAP_SIGN est
        aligne par defaut sur la convention th de l'appli (w > 0 -> th diminue,
        cf. feed() et pivot()).
        Repli : tant qu'aucune donnee odo n'arrive, l'ancienne integration temps
        x consigne (feed, ancien format 'tl') continue de s'appliquer.
        """
        if self._odo_prev is None:
            self._odo_prev = list(ticks)
            if not self.traj:
                self.traj.append((self.x, self.y))
            return
        dc = [ODO_TICK_SIGN * (ticks[i] - self._odo_prev[i]) for i in range(4)]
        self._odo_prev = list(ticks)
        if not any(dc):
            return                      # ligne dupliquee ou rover immobile
        dG = (dc[0] + dc[1]) / 2.0 * ODO_M_PAR_TICK     # roues gauches (M1, M2)
        dD = (dc[2] + dc[3]) / 2.0 * ODO_M_PAR_TICK     # roues droites (M3, M4)
        ds = (dG + dD) / 2.0
        dth = -ODO_CAP_SIGN * (dD - dG) / ODO_ENTRAXE_M
        th_mid = self.th + 0.5 * dth
        self.th += dth
        self.th = math.atan2(math.sin(self.th), math.cos(self.th))
        self.th_gyro = self.th          # plus d'IMU : le cap vient des encodeurs
        self.x += ds * math.cos(th_mid)
        self.y += ds * math.sin(th_mid)
        self.odo_ok = True
        self.diag['n'] += 1
        if not self.traj or math.hypot(self.x - self.traj[-1][0], self.y - self.traj[-1][1]) > 0.02:
            self.traj.append((self.x, self.y))

    def _om_cmd(self, w, speed_pct):
        if speed_pct:
            w_cmd = w * 100.0 / (36.0 * speed_pct) if speed_pct > 0 else 0.0
            return math.radians(rot_rate_dps(speed_pct)) * w_cmd / 100.0
        return w / MOT_MAX * WMAX

    def feed(self, t_us, c, imu, speed_pct=None, seq=None, vbat=None, temp=None):
        self.diag['n'] += 1
        if vbat is not None:
            self.vbat = vbat
        if temp is not None:
            self.temp = temp
        if seq is not None:
            if self._last_seq is not None and seq <= self._last_seq:
                self.diag['dup'] += 1
                return
            self._last_seq = seq
        if self._last_t is None:
            self._last_t = t_us
            if not self.traj:
                self.traj.append((self.x, self.y))
            return
        raw_dt = ((t_us - self._last_t) & 0xFFFFFFFF) / 1e6
        if raw_dt < 0.001:
            self.diag['dup'] += 1
            return
        if raw_dt > 0.5:
            self.diag['bad_dt'] += 1
            self._last_t = t_us
            return
        dt = raw_dt
        self._last_t = t_us
        vx = -(c[0] + c[1] + c[2] + c[3]) / 4.0
        vy = (-c[0] + c[1] + c[2] - c[3]) / 4.0
        w = (-c[0] - c[1] + c[2] + c[3]) / 4.0
        vcmd = abs(vx / MOT_MAX * VMAX) + abs(vy / MOT_MAX * VMAX)
        cmd_all = vcmd + abs(w / MOT_MAX * WMAX)
        stopped = cmd_all < 0.05
        gz_corr = None
        amag = None
        anorm = None
        if imu is not None:
            ax = imu[0] / 4096.0 * 9.81
            ay = imu[1] / 4096.0 * 9.81
            az_g = imu[2] / 4096.0 * 9.81
            amag = math.hypot(ax, ay)
            anorm = math.hypot(ax, ay, az_g)
            self._gz_med.append(imu[5])
            gz_m = sorted(self._gz_med)[len(self._gz_med) // 2]
            if abs(gz_m) < 32000:
                gz_corr = gz_m - self.gz_bias
            else:
                self.diag['gyro_lost'] += 1
        if stopped and imu is not None and anorm is not None and abs(anorm - 9.81) < 0.6:
            if self._stop_since is None:
                self._stop_since = t_us
            settle = ((t_us - self._stop_since) & 0xFFFFFFFF) / 1e6
            if settle > 0.5:
                self._zupt_cnt += 1
                if not self.gz_calibrated:
                    self._gz_cal.append(imu[5])
                    if len(self._gz_cal) >= 40:
                        n = len(self._gz_cal)
                        self.gz_bias = sum(self._gz_cal) / n
                        self.gz_sigma = math.sqrt(sum((v - self.gz_bias) ** 2 for v in self._gz_cal) / n) or 1.0
                        self.gz_calibrated = True
                        self.th_gyro = self.th
                elif self._zupt_cnt >= 3 and gz_corr is not None \
                        and abs(gz_corr) < max(3.0 * self.gz_sigma, 30.0):
                    self.gz_bias += 0.02 * (gz_m - self.gz_bias)
                    self.diag['zupt'] += 1
        else:
            self._stop_since = None
            self._zupt_cnt = 0
        th_old = self.th
        if self.use_gyro and self.gz_calibrated and gz_corr is not None:
            dth = math.radians(gz_corr / 131.0) * dt
            self.th_gyro -= dth
            self.th -= dth
        else:
            self.th -= self._om_cmd(w, speed_pct) * dt
        self.th = math.atan2(math.sin(self.th), math.cos(self.th))
        V_DEAD = 0.03
        k_bat = 1.0
        if vbat is not None and vbat > 0 and self.vbat_comp:
            k_bat = max(0.75, min(1.05, vbat / self.vbat_nom))
        if stopped:
            v = u = 0.0
            self._was_stopped = True
            self.slip = 1.0
            self._stall_t = 0.0
        else:
            v = vx / MOT_MAX * VMAX * self.slip * k_bat
            u = vy / MOT_MAX * VMAX * self.slip * k_bat
            if abs(v) < V_DEAD:
                v = 0.0
            if abs(u) < V_DEAD:
                u = 0.0
            if amag is not None:
                accel_cmd = abs(vcmd - self._prev_vcmd) / dt if dt > 0 else 0.0
                if self._was_stopped and cmd_all > 0.3 and amag < 0.3:
                    self._stall_t += dt
                    self.slip = 0.0 if self._stall_t > 0.5 else 0.3
                elif accel_cmd > 0.3 and amag < 0.6:
                    self.slip = 0.3
                    self._stall_t = 0.0
                else:
                    self.slip = 1.0
                    self._stall_t = 0.0
                if amag > 0.3:
                    self._was_stopped = False
            else:
                self.slip = 1.0
        th_mid = th_old - 0.5 * (th_old - self.th)
        self.x += (v * math.cos(th_mid) - u * math.sin(th_mid)) * dt
        self.y += (v * math.sin(th_mid) + u * math.cos(th_mid)) * dt
        self._prev_vcmd = vcmd
        if not self.traj or math.hypot(self.x - self.traj[-1][0], self.y - self.traj[-1][1]) > 0.02:
            self.traj.append((self.x, self.y))

    def pose_line(self):
        if self.odo_ok:
            g = 'odo encodeurs'      # cap issu des encodeurs (diametre de roue)
        else:
            g = ('gyro(biais %.0f LSB)' % self.gz_bias) if (self.use_gyro and self.gz_calibrated) else 'consigne'
        return 'pose x=%.3f y=%.3f th=%.3f slip=%.2f cap=%s (PC)' % (self.x, self.y, self.th, self.slip, g)


# ---------------------------------------------------------------- appli
class App:
    def __init__(self, root):
        self.root = root
        root.title('Rover Astra — Tableau de bord')
        root.geometry('1260x820+40+40')
        root.minsize(1060, 700)
        if HAS_UI:
            THEME.apply_theme(root)
            self._C = THEME.COLORS
        else:
            self._C = {}
        root.configure(bg=self._C.get('bg', '#ffffff'))

        self.r = None
        self._connecting = False
        self._connect_result = None     # (genre, host, objet, generation) lu par poll()
        self._conn_gen = 0
        self.profil = PROFIL
        self.profile_var = None
        self.pressed = set()
        self._space_down = False
        self.pulse_timer = None
        self.mapper = Mapper()
        self._gyro_th = 0.0
        self._last_tl_t = None
        self._move_since = 0.0
        self.btn = {}
        self._send_lock = threading.Lock()
        self.nb = None

        self._build_shell(root)
        self.build_drive()
        self.build_motors()
        self.build_sensors()
        self.build_video()
        self.build_console()

        root.bind('<KeyPress>', self.on_key_press)
        root.bind('<KeyRelease>', self.on_key_release)
        root.bind('<FocusOut>', self._on_focus_out)   # fenetre masquee/defocus -> STOP
        root.protocol('WM_DELETE_WINDOW', self.quit)
        self.poll()

    # ---- helpers UI (avec fallback si rover_ui_theme/rover_widgets absents)
    def _card(self, parent, title=''):
        """Card arrondie (shell VS Code/Linear) ou LabelFrame ttk (fallback). -> (card, contenu)"""
        if HAS_LAYOUT:
            c = LAY.Card(parent, title=title, colors=getattr(self, '_CARD', None))
            return c, c.inner
        if HAS_UI:
            return THEME.make_card(parent, title)
        f = ttk.LabelFrame(parent, text=title)
        return f, f

    def _set_status(self, widget, state):
        if HAS_UI:
            THEME.set_status(widget, state)

    def _set_led(self, state):
        """LED de connexion dans la topbar : ok (vert) / err (rouge) / off (gris)."""
        led = getattr(self, 'conn_led', None)
        if led is None:
            return
        C = getattr(self, '_C', {})
        col = {
            'ok': C.get('ok', '#34d399'),
            'err': C.get('err', '#f87171'),
            'off': C.get('muted', '#8b949e'),
        }.get(state, C.get('muted', '#8b949e'))
        led.itemconfigure(self._led_oval, fill=col)

    def show_page(self, key):
        """Affiche la page `key` du shell (appele par la Sidebar)."""
        self.page = key
        p = getattr(self, '_pages', {}).get(key)
        if p is not None:
            p.tkraise()

    def _build_shell(self, root):
        """Coque facon VS Code/Linear : TopBar + Sidebar (6 onglets dedies) + StatusBar."""
        if HAS_LAYOUT:
            C = dict(LAY.DEFAULT_COLORS)
            if HAS_UI:
                C.update(THEME.COLORS)
            self._C = C
            root.configure(bg=C['bg'])
            if HAS_UI:
                st = ttk.Style(root)
                st.configure('TFrame', background=C['panel'])
                st.configure('TLabel', background=C['panel'], foreground=C['text'])
                for _s in ('ok', 'warn', 'err', 'off'):
                    st.configure('Status.' + _s + '.TLabel', background=C['sidebar'])
            # On preserve panel != raised pour garder une vraie hierarchie visuelle
            self._CARD = dict(C)

            # --- barre du haut : titre + profil/IP + connexion + jauge batterie + STOP
            self.top = LAY.TopBar(root, title='Rover Astra', colors=C, height=54)
            self.top.pack(fill='x')

            self.profile_var = tk.StringVar(value=getattr(self, 'profil', 'local'))
            self.profile_cb = ttk.Combobox(self.top.right, textvariable=self.profile_var,
                                           width=8, state='readonly',
                                           values=list(CONN.PROFILS) if CONN else ['local'])
            self.profile_cb.pack(side='left', padx=(0, 4), pady=12)
            self.profile_cb.bind('<<ComboboxSelected>>', self._on_profile_selected)

            self.ip_var = tk.StringVar(value=IP)
            ttk.Entry(self.top.right, textvariable=self.ip_var, width=15).pack(side='left', padx=4, pady=12)

            if HAS_UI:
                self.conn_led = tk.Canvas(self.top.right, width=12, height=12,
                                          bg=C['sidebar'], highlightthickness=0)
                self._led_oval = self.conn_led.create_oval(1, 1, 11, 11, fill=C['muted'], outline='')
                self.conn_led.pack(side='left', padx=(6, 4))

                self.btn_connect = WDG.RoundButton(self.top.right, text='Connecter', kind='accent',
                                                   command=self.connect)
                self.btn_connect.pack(side='left', padx=3, pady=11)
                self.btn_disconnect = WDG.RoundButton(self.top.right, text='Déconnecter', kind='ghost',
                                                      command=self.disconnect)
                self.btn_disconnect.pack(side='left', padx=3, pady=11)

                tk.Frame(self.top.right, bg=C['border'], width=1).pack(side='left', fill='y', padx=10, pady=10)
                self.bat_gauge = WDG.BatteryGauge(self.top.right, width=136, height=34, colors=C)
                self.bat_gauge.pack(side='left', padx=4, pady=10)

                self.btn_stop = WDG.RoundButton(self.top.right, text='■ STOP', kind='danger',
                                                command=self.full_stop, font=('Segoe UI', 10, 'bold'))
                self.btn_stop.pack(side='left', padx=(10, 0), pady=10)
            else:
                ttk.Button(self.top.right, text='Connecter', command=self.connect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='Deconnecter', command=self.disconnect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='■ STOP', command=self.full_stop).pack(side='left', padx=10)
                self.bat_gauge = None
                self.conn_led = None

            # --- corps : sidebar verticale (6 vues separees) + zone de pages empilees
            body = tk.Frame(root, bg=C['bg'])
            body.pack(fill='both', expand=True)
            self.sidebar = LAY.Sidebar(
                body,
                items=[
                    ('🎮', 'Conduite', 'drive'),
                    ('⚙', 'Moteurs', 'mot'),
                    ('📡', 'Capteurs', 'sens'),
                   ('📷', 'Vidéo', 'video'),
                    ('⌨', 'Console', 'cli'),
                ],
                on_select=self.show_page,
                colors=C,
            )
            self.sidebar.pack(side='left', fill='y')

            main = tk.Frame(body, bg=C['bg'])
            main.pack(side='left', fill='both', expand=True)
            self.tab_drive = tk.Frame(main, bg=C['bg'])
            self.tab_mot = tk.Frame(main, bg=C['bg'])
            self.tab_sens = tk.Frame(main, bg=C['bg'])
            self.tab_video = tk.Frame(main, bg=C['bg'])
            self.tab_cli = tk.Frame(main, bg=C['bg'])
            self._pages = {
                'drive': self.tab_drive,
                'mot': self.tab_mot,
                'sens': self.tab_sens,
            'video': self.tab_video,
                'cli': self.tab_cli,
            }
            for p in self._pages.values():
                p.place(relx=0, rely=0, relwidth=1, relheight=1)
            self.show_page('drive')

            # --- barre de statut en bas
            self.status = LAY.StatusBar(root, colors=C, height=30)
            self.status.pack(fill='x', side='bottom')
            self.conn_lbl = self.status.add_item('déconnecté')
            self._set_status(self.conn_lbl, 'err')
            self.bat_lbl = self.status.add_item('bat: —')
            self.st_pose = self.status.add_item('pose: —')
            self.st_cap = self.status.add_item('cap: —')
            self.st_diag = self.status.add_item('trames: —')
            if HAS_UI:
                self.rssi_gauge = WDG.RssiGauge(self.status, colors=C)
                self.rssi_gauge.pack(side='right', padx=12)
            else:
                self.rssi_gauge = None
            self.pose_card = self.cap_card = self.diag_card = None
            return

        # ---- fallback sans rover_ui_layout : Notebook 6 onglets + barre en haut
        self._build_statusbar(root)
        self.nb = ttk.Notebook(root)
        self.nb.pack(fill='both', expand=True, padx=8, pady=8)
        self.tab_drive = ttk.Frame(self.nb)
        self.tab_mot = ttk.Frame(self.nb)
        self.tab_sens = ttk.Frame(self.nb)
        self.tab_cli = ttk.Frame(self.nb)
        self.nb.add(self.tab_drive, text='  🎮 Conduite  ')
        self.nb.add(self.tab_mot, text='  ⚙ Moteurs  ')
        self.nb.add(self.tab_sens, text='  📡 Capteurs  ')
        self.tab_video = ttk.Frame(self.nb)
        self.nb.add(self.tab_video, text='  📷 Vidéo  ')
        self.nb.add(self.tab_cli, text='  ⌨ Console  ')
        self.nb.select(self.tab_drive)

    def _build_statusbar(self, root):
        """Barre de statut permanente (mode fallback sans rover_ui_layout)."""
        bar = ttk.Frame(root)
        bar.pack(fill='x', padx=8, pady=(8, 0))
        ttk.Label(bar, text='IP:').pack(side='left')
        self.ip_var = tk.StringVar(value=IP)
        ttk.Entry(bar, textvariable=self.ip_var, width=14).pack(side='left', padx=4)
        self.profile_var = tk.StringVar(value=getattr(self, 'profil', 'local'))
        self.profile_cb = ttk.Combobox(bar, textvariable=self.profile_var, width=8,
                                       state='readonly',
                                       values=list(CONN.PROFILS) if CONN else ['local'])
        self.profile_cb.pack(side='left', padx=2)
        self.profile_cb.bind('<<ComboboxSelected>>', self._on_profile_selected)
        if HAS_UI:
            self.btn_connect = WDG.RoundButton(bar, text='● Connecter', kind='accent',
                                               command=self.connect)
            self.btn_connect.pack(side='left', padx=4)
            self.btn_disconnect = WDG.RoundButton(bar, text='○ Déconnecter', kind='ghost',
                                                  command=self.disconnect)
            self.btn_disconnect.pack(side='left', padx=4)
        else:
            ttk.Button(bar, text='Connecter', command=self.connect).pack(side='left', padx=4)
            ttk.Button(bar, text='Deconnecter', command=self.disconnect).pack(side='left', padx=4)
        self.conn_lbl = ttk.Label(bar, text='deconnecte')
        self.conn_lbl.pack(side='left', padx=8)
        self._set_status(self.conn_lbl, 'err')
        self._set_led('off')
        ttk.Separator(bar, orient='vertical').pack(side='left', fill='y', padx=10)
        if HAS_UI:
            self.bat_gauge = WDG.BatteryGauge(bar, width=150, height=56)
            self.bat_gauge.pack(side='left', padx=6)
        self.bat_lbl = ttk.Label(bar, text='bat: -')
        self.bat_lbl.pack(side='left', padx=6)
        self.bat2_lbl = ttk.Label(bar, text='')
        ttk.Separator(bar, orient='vertical').pack(side='left', fill='y', padx=10)
        if HAS_UI:
            self.pose_card = WDG.StatCard(bar, 'POSE (m)')
            self.pose_card.pack(side='left', padx=6)
            self.pose_card.set('—')
            self.cap_card = WDG.StatCard(bar, 'CAP')
            self.cap_card.pack(side='left', padx=6)
            self.cap_card.set('—')
            self.diag_card = WDG.StatCard(bar, 'TRAMES / REJETS')
            self.diag_card.pack(side='left', padx=6)
            self.diag_card.set('—')
        else:
            self.pose_card = self.cap_card = self.diag_card = None
            self.bat_gauge = None

    # ---- log commun (onglet Console)
    def log(self, m):
        kind = 'info'
        if m.startswith('>>'):
            kind = 'tx'
        elif m.startswith('<<'):
            kind = 'rx'
        if 'ERREUR' in m or 'PERDUE' in m or 'COLLISION' in m:
            kind = 'err'
        elif 'BATTERIE BASSE' in m or 'BLOQUE' in m or 'ralenti' in m:
            kind = 'warn'
        elif 'TERMINE' in m or ' ok' in m.lower() or 'OK' in m:
            kind = 'ok'
        if HAS_UI and hasattr(self, 'log_pane'):
            self.log_pane.log(kind, m)
        elif hasattr(self, 'log_txt'):
            self.log_txt.configure(state='normal')
            self.log_txt.insert('end', '[%s] %s\n' % (time.strftime('%H:%M:%S'), m))
            self.log_txt.see('end')
            self.log_txt.configure(state='disabled')

    def send(self, c):
        with self._send_lock:
            if self.r and self.r.alive:
                return self.r.send(c)
            self.log('>> ' + c + '  (non connecte)')
            return False

    # ---- profils de lien -------------------------------------------
    def _on_profile_selected(self, *_):
        """Change de profil : preremplit l'adresse memorisee du profil."""
        nom = self.profile_var.get()
        self.profil = nom
        h = ''
        if CONN:
            h, _p = CONN.resoudre(CFG, nom)
            CFG['actif'] = nom
        if h:
            self.ip_var.set(h)
        self.log('profil %s %s' % (nom, ('-> %s' % h) if h else '(adresse a saisir)'))

    def _sauver_profil(self, host):
        """Memorise l'adresse utilisee dans le profil courant (rover_conn.json)."""
        nom = getattr(self, 'profil', 'local')
        if CONN:
            CONN.memoriser(CFG, host, nom=nom)
            CONN.enregistrer(CFG)
        return nom

    def connect(self):
        if self.r or getattr(self, '_connecting', False):
            return
        host = (self.ip_var.get() or '').strip()
        if not host:
            self.log('ERREUR: adresse vide pour le profil %s' % getattr(self, 'profil', '?'))
            return
        self._connecting = True
        self._conn_gen += 1
        self.conn_lbl.configure(text='connexion a %s ...' % host)
        self._set_status(self.conn_lbl, 'warn')
        threading.Thread(target=self._connect_worker, args=(host, self._conn_gen),
                         daemon=True).start()

    def _connect_worker(self, host, generation):
        try:
            r = Rover(host, self.log, port=PORT)
        except Exception as e:
            self._connect_result = ('err', host, e, generation)
            return
        self._connect_result = ('ok', host, r, generation)

    def _traiter_connexion(self):
        """Consomme le resultat d'une connexion lancee en arriere-plan (thread UI)."""
        res = self._connect_result
        if res is None:
            return
        self._connect_result = None
        genre, host, obj, generation = res
        if generation != self._conn_gen:
            if genre == 'ok':
                obj.close()
            return
        if genre == 'ok':
            self._connect_ok(host, obj)
        else:
            self._connect_failed(host, obj)

    def _connect_failed(self, host, e):
        self._connecting = False
        self.log('ERREUR connexion %s: %s' % (host, e))
        self.conn_lbl.configure(text='déconnecté')
        self._set_status(self.conn_lbl, 'err')
        self._set_led('off')

    def _connect_ok(self, host, r):
        self._connecting = False
        if self.r:
            r.close()
            return
        self.r = r
        self.profil = self._sauver_profil(host)
        if r.auth_ok:
            self.conn_lbl.configure(text='connecté - %s (%s)' % (self.profil, r.banner))
        else:
            self.conn_lbl.configure(text='connecté - %s SANS auth (%s)' % (self.profil, r.banner))
