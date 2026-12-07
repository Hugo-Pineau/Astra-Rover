<<<<<<< HEAD
ï»¿#!/usr/bin/env python3
# rover_app.py Ã¢â‚¬â€ APPLICATION UNIQUE du rover (Pico W, TCP 4242).
=======
#!/usr/bin/env python3
# rover_app.py â€” APPLICATION UNIQUE du rover (Pico W, TCP 4242).
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
# Pages :
#   Conduite : ZQSD + A/E hold-to-move (clavier ou pave), vitesse 15..40 %, pivots, STOP
#   Moteurs  : test individuel M1..M4 (mot m1..m4), impulsion duree reglee, presets
#   Capteurs : imu, bat, diag, pinscan, i2csc, odo/go/turn
<<<<<<< HEAD
#   VidÃƒÂ©o    : flux MJPEG du telephone (pull :8081 ou push :9090)
#   Console  : envoi libre de commandes + historique + log colore du trafic
# Usage : py -3.12 C:\temp\rover_app.py [IP]
import json
import math
import os
import queue
import socket
import sys
import threading
import time
from collections import deque
import tkinter as tk
from tkinter import ttk

# UI moderne (theme sombre + widgets custom) Ã¢â‚¬â€ fallback sur le look ttk de base si absent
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
TOKEN_DEFAUT = 'ASTRA-SET-PROD-TOKEN-HERE'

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


# ---------------------------------------------------------------- reseau
class Rover:
    """Connexion TCP + thread lecteur + RECONNEXION AUTOMATIQUE.

    Le lien traverse souvent un relais (VPS frp) ou le tailnet : il tombe
    (CGNAT, 4G, doze Android, zombie inactif du firmware). L'objet survit donc
    a la coupure et se reconnecte seul ; l'app est prevenu par deux evenements
    deposes dans self.q :
        ('__lost__', raison)         lien perdu     -> "reconnexion..."
        ('__reconnected__', banner)  lien retabli   -> l'app renvoie speed/telemetry
    La derniere consigne de MOUVEMENT n'est JAMAIS rejouee (securite).
    Un 'ping' part toutes les PING_EVERY_S secondes : il entretient la
    translation NAT du relais et evite le drop "client inactif 60 s".
    """

    def __init__(self, ip, log, port=PORT, token=None):
        self.ip = ip
        self.port = port
        self.log = log
        self.token = token if token is not None else os.environ.get('ROVER_TOKEN', TOKEN_DEFAUT)
        self.q = queue.Queue()
        self.buf = b''
        self.s = None
        self.alive = False
        self.want_alive = True          # False apres close() : plus de reconnexion
        self.banner = None
        self.auth_ok = False
        self.nb_liens = 0               # connexions reussies depuis le demarrage
        self._send_lock = threading.Lock()
        self._sock_lock = threading.Lock()
        # 1re connexion : leve OSError (l'app affiche l'erreur, pas de retry auto)
        self.banner, self.auth_ok = self._handshake()
        self.nb_liens = 1
        threading.Thread(target=self._reader, daemon=True).start()
        threading.Thread(target=self._pinger, daemon=True).start()

    def _handshake(self):
        """Connecte, lit la banniere 'hello', envoie 'auth <token>'. Leve OSError."""
        s = socket.create_connection((self.ip, self.port), timeout=5)
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)   # pas de Nagle sur lien relaye
        s.settimeout(0.05)
        with self._sock_lock:
            self.s = s
            self.buf = b''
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
            try:
                d = s.recv(4096)
            except socket.timeout:
                continue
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
            try:
                d = s.recv(4096)
            except socket.timeout:
                continue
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

    def lines(self, t=3.0):
        out = []
        end = time.time() + t
        while time.time() < end:
            try:
                k, v = self.q.get(timeout=0.05)
            except queue.Empty:
                continue
            if k == 'line':
                out.append(v)
            elif k == '__closed__':
                break
            else:
                self.q.put((k, v))
                time.sleep(0.02)
        return out

    def send(self, c, quiet=False):
        with self._send_lock:
            s = self.s
            if not self.alive or s is None:
                return False
            try:
                s.sendall((c + '\n').encode())
            except OSError as e:
                self._mark_lost(str(e))
                return False
        if not quiet:
            self.log('>> ' + c)
        return True

    def close(self):
        self.want_alive = False
        self._mark_lost('arret demande')
        self.q.put(('__closed__', ''))


# ---------------------------------------------------------------- carte PC
# Toute l'integration de position est faite ICI (PC) a partir des donnees
# brutes envoyees par le rover : lignes "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz"
# (c* = consignes moteurs envoyees, imu en LSB brut Ã‚Â±8g -> 4096 LSB/g).
MOT_MAX = 3600.0
VMAX = 1.45   # m/s a PWM plein (mesure live 28/11 : move 20 @ speed 20 -> ~0.058 m/s a 4 %)
WMAX = 6.9    # rad/s a PWM plein (mesure live 28/11 : w=100 @ speed 30 -> gz ~ -118 dps a 30 %)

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

class MjpegReader(threading.Thread):
    """Lit un flux MJPEG (multipart/x-mixed-replace) et garde la derniere frame."""
    def __init__(self, url, log):
        super().__init__(daemon=True)
        self.url = url; self.log = log
        self.stop_ev = threading.Event()
        self._frame = None; self._lock = threading.Lock()
        self.fps = 0.0; self.err = None; self.running = False

    def run(self):
        import http.client, urllib.parse
        try:
            u = urllib.parse.urlparse(self.url)
            conn = http.client.HTTPConnection(u.hostname, u.port or 8080, timeout=5)
            conn.request("GET", u.path or "/video")
            r = conn.getresponse()
            ct = r.getheader("Content-Type") or ""
            boundary = ct.split("boundary=")[-1].strip().strip('"').encode() if "boundary=" in ct else None
            self.running = True
            buf = b""
            n = 0; t0 = time.time()
            while not self.stop_ev.is_set():
                chunk = r.read1(65536)
                if not chunk:
                    break
                buf += chunk
                if boundary:
                    while True:
                        i = buf.find(boundary)
                        if i < 0:
                            break
                        j = buf.find(boundary, i + len(boundary))
                        if j < 0:
                            if len(buf) > 4000000:
                                buf = buf[-2000000:]
                            break
                        part = buf[i + len(boundary):j]
                        buf = buf[j:]
                        k = part.find(b"\r\n\r\n")
                        if k >= 0:
                            data = part[k + 4:]
                            if data.endswith(b"\r\n"):
                                data = data[:-2]
                            with self._lock:
                                self._frame = data
                            n += 1
                            el = time.time() - t0
                            if el >= 1.0:
                                self.fps = n / el; n = 0; t0 = time.time()
        except Exception as e:
            self.err = str(e)
        finally:
            self.running = False

    def stop(self):
        self.stop_ev.set()

    def latest(self):
        with self._lock:
            return self._frame

class PushReader(threading.Thread):
    """ReÃƒÂ§oit un flux MJPEG POUSSE par le telephone (connexion entrante sur port local)."""
    def __init__(self, port, log):
        super().__init__(daemon=True)
        self.port = port; self.log = log
        self.stop_ev = threading.Event()
        self._frame = None; self._lock = threading.Lock()
        self.fps = 0.0; self.err = None; self.running = False

    def run(self):
        import socket as _s
        srv = None
        try:
            srv = _s.socket(); srv.setsockopt(_s.SOL_SOCKET, _s.SO_REUSEADDR, 1)
            srv.bind(("0.0.0.0", self.port)); srv.listen(1); srv.settimeout(1.0)
            self.running = True
            self.log("push: ÃƒÂ©coute sur port %d (attente du tÃƒÂ©lÃƒÂ©phoneÃ¢â‚¬Â¦)" % self.port)
            while not self.stop_ev.is_set():
                try:
                    conn, addr = srv.accept()
                except _s.timeout:
                    continue
                self.log("push: connexion reÃƒÂ§ue de %s" % (addr,))
                conn.settimeout(5.0)
                buf = b""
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
                        while True:
                            i = buf.find(b"--frame")
                            if i < 0:
                                break
                            j = buf.find(b"--frame", i + 7)
                            if j < 0:
                                if len(buf) > 4000000:
                                    buf = buf[-2000000:]
                                break
                            part = buf[i + 7:j]; buf = buf[j:]
                            k = part.find(b"\r\n\r\n")
                            if k >= 0:
                                data = part[k + 4:]
                                if data.endswith(b"\r\n"):
                                    data = data[:-2]
                                with self._lock:
                                    self._frame = data
                                n += 1
                                el = time.time() - t0
                                if el >= 1.0:
                                    self.fps = n / el; n = 0; t0 = time.time()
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

    def feed_line(self, l, speed_pct=None):
        """Parse une ligne 'tl ...' et integre la pose. Retourne True si ok."""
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
        g = ('gyro(biais %.0f LSB)' % self.gz_bias) if (self.use_gyro and self.gz_calibrated) else 'consigne'
        return 'pose x=%.3f y=%.3f th=%.3f slip=%.2f cap=%s (PC)' % (self.x, self.y, self.th, self.slip, g)


# ---------------------------------------------------------------- appli
class App:
    def __init__(self, root):
        self.root = root
        root.title('Rover Astra Ã¢â‚¬â€ Tableau de bord')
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
                self.btn_disconnect = WDG.RoundButton(self.top.right, text='DÃƒÂ©connecter', kind='ghost',
                                                      command=self.disconnect)
                self.btn_disconnect.pack(side='left', padx=3, pady=11)

                tk.Frame(self.top.right, bg=C['border'], width=1).pack(side='left', fill='y', padx=10, pady=10)
                self.bat_gauge = WDG.BatteryGauge(self.top.right, width=136, height=34, colors=C)
                self.bat_gauge.pack(side='left', padx=4, pady=10)

                self.btn_stop = WDG.RoundButton(self.top.right, text='Ã¢â€“Â  STOP', kind='danger',
                                                command=self.full_stop, font=('Segoe UI', 10, 'bold'))
                self.btn_stop.pack(side='left', padx=(10, 0), pady=10)
            else:
                ttk.Button(self.top.right, text='Connecter', command=self.connect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='Deconnecter', command=self.disconnect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='Ã¢â€“Â  STOP', command=self.full_stop).pack(side='left', padx=10)
                self.bat_gauge = None
                self.conn_led = None

            # --- corps : sidebar verticale (6 vues separees) + zone de pages empilees
            body = tk.Frame(root, bg=C['bg'])
            body.pack(fill='both', expand=True)
            self.sidebar = LAY.Sidebar(
                body,
                items=[
                    ('Ã°Å¸Å½Â®', 'Conduite', 'drive'),
                    ('Ã¢Å¡â„¢', 'Moteurs', 'mot'),
                    ('Ã°Å¸â€œÂ¡', 'Capteurs', 'sens'),
                   ('Ã°Å¸â€œÂ·', 'VidÃƒÂ©o', 'video'),
                    ('Ã¢Å’Â¨', 'Console', 'cli'),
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
            self.conn_lbl = self.status.add_item('dÃƒÂ©connectÃƒÂ©')
            self._set_status(self.conn_lbl, 'err')
            self.bat_lbl = self.status.add_item('bat: Ã¢â‚¬â€')
            self.st_pose = self.status.add_item('pose: Ã¢â‚¬â€')
            self.st_cap = self.status.add_item('cap: Ã¢â‚¬â€')
            self.st_diag = self.status.add_item('trames: Ã¢â‚¬â€')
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
        self.nb.add(self.tab_drive, text='  Ã°Å¸Å½Â® Conduite  ')
        self.nb.add(self.tab_mot, text='  Ã¢Å¡â„¢ Moteurs  ')
        self.nb.add(self.tab_sens, text='  Ã°Å¸â€œÂ¡ Capteurs  ')
        self.tab_video = ttk.Frame(self.nb)
        self.nb.add(self.tab_video, text='  Ã°Å¸â€œÂ· VidÃƒÂ©o  ')
        self.nb.add(self.tab_cli, text='  Ã¢Å’Â¨ Console  ')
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
            self.btn_connect = WDG.RoundButton(bar, text='Ã¢â€”Â Connecter', kind='accent',
                                               command=self.connect)
            self.btn_connect.pack(side='left', padx=4)
            self.btn_disconnect = WDG.RoundButton(bar, text='Ã¢â€”â€¹ DÃƒÂ©connecter', kind='ghost',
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
            self.pose_card.set('Ã¢â‚¬â€')
            self.cap_card = WDG.StatCard(bar, 'CAP')
            self.cap_card.pack(side='left', padx=6)
            self.cap_card.set('Ã¢â‚¬â€')
            self.diag_card = WDG.StatCard(bar, 'TRAMES / REJETS')
            self.diag_card.pack(side='left', padx=6)
            self.diag_card.set('Ã¢â‚¬â€')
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
        self.conn_lbl.configure(text='dÃƒÂ©connectÃƒÂ©')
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
            self.conn_lbl.configure(text='connectÃƒÂ© - %s (%s)' % (self.profil, r.banner))
        else:
            self.conn_lbl.configure(text='connectÃƒÂ© - %s SANS auth (%s)' % (self.profil, r.banner))
            self.log('!! auth refusee : verifier ROVER_TOKEN et le token firmware (settoken)')
        self._set_status(self.conn_lbl, 'ok' if r.auth_ok else 'warn')
        self._set_led('ok')
        self.send('speed %d' % self.speed_var.get())
        self.send('telemetry 1')
        self.root.after(300, self.poll_status)

    def disconnect(self):
        self._conn_gen += 1
        self._connecting = False
        self._connect_result = None
        if self.r:
            self.r.send('stop')
            self.r.send('telemetry 0')
            self.r.close()
            self.r = None
        self.conn_lbl.configure(text='dÃƒÂ©connectÃƒÂ©')
        self._set_status(self.conn_lbl, 'err')
        self._set_led('off')

    def poll_status(self):
        if self.r and self.r.alive:
            self.send('bat')
            self.send('status')
        self.root.after(2500, self.poll_status)

    # ================================================== onglet CONDUITE
    def build_drive(self):
        t = self.tab_drive
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)
        big = THEME.FONT_BIG if HAS_UI else ('TkDefaultFont', 11, 'bold')

        # ---- colonne gauche : pave directionnel ergonomique
        c1, b1 = self._card(main, 'PILOTAGE MANUEL Ã¢â‚¬â€ ZQSD / A E (maintenir) Ã‚Â· ESPACE = STOP')
        c1.configure(width=380)
        c1.pack(side='left', padx=(0, 12), fill='y')
        if HAS_UI:
            self.pad = WDG.DirectionPad(b1, colors=C, on_press=self.key_down, on_release=self.key_up)
            self.pad.pack(padx=12, pady=16)
            self.btn = getattr(self.pad, 'buttons', {})
        else:
            pad = ttk.Frame(b1)
            pad.pack(padx=10, pady=10)
            self.btn = {}

            def mk(row, col, label, key):
                b = ttk.Button(pad, text=label, width=9)
                b.grid(row=row, column=col, padx=4, pady=4)
                b.bind('<ButtonPress-1>', lambda e, k=key: self.key_down(k))
                b.bind('<ButtonRelease-1>', lambda e, k=key: self.key_up(k))
                self.btn[key] = b

            mk(0, 1, 'Z\navancer', 'z')
            mk(1, 0, 'Q\ngauche', 'q')
            mk(1, 1, 'STOP', ' ')
            mk(1, 2, 'D\ndroite', 'd')
            mk(2, 1, 'S\nreculer', 's')
            mk(0, 0, 'A\nrot G', 'a')
            mk(0, 2, 'E\nrot D', 'e')
            self.btn[' '].bind('<ButtonPress-1>', lambda e: self.full_stop())

        ttk.Label(b1, text='Astuce : combinable en diagonale (ex. Z + D)',
                  foreground=C.get('muted', '#888')).pack(pady=(6, 0))

        # ---- colonne droite : vitesse, etat, pivots, jauges moteurs
        right = tk.Frame(main, bg=_bg)
        right.pack(side='left', fill='both', expand=True)

        c2, b2 = self._card(right, 'VITESSE DE CROISIÃƒË†RE (15 Ã¢â‚¬â€œ 40 %)')
        c2.pack(fill='x', pady=(0, 10))
        row_sp = ttk.Frame(b2)
        row_sp.pack(fill='x', pady=4)
        self.speed_var = tk.IntVar(value=25)
        self.speed_scale = ttk.Scale(row_sp, from_=15, to=40, orient='horizontal', length=240,
                                     command=self.on_speed)
        self.speed_scale.set(25)
        self.speed_scale.pack(side='left', padx=(4, 12))
        self.speed_lbl = ttk.Label(row_sp, text='25 %', font=big, foreground=C.get('accent', '#38bdf8'))
        self.speed_lbl.pack(side='left', padx=6)
        ttk.Button(row_sp, text='Appliquer', style='Accent.TButton' if HAS_UI else 'TButton',
                   command=lambda: self.send('speed %d' % self.speed_var.get())).pack(side='right', padx=6)

        row_pre = ttk.Frame(b2)
        row_pre.pack(fill='x', pady=(6, 2))
        ttk.Label(row_pre, text='Paliers rapides :', foreground=C.get('muted', '#888')).pack(side='left', padx=4)
        for pct in (15, 25, 35, 40):
            def _set_pct(p=pct):
                self.speed_scale.set(p)
                self.on_speed(p)
                self.send('speed %d' % p)

            if HAS_UI:
                WDG.RoundButton(row_pre, text=f'{pct} %', kind='panel', padx=10, pady=3,
                                command=_set_pct).pack(side='left', padx=4)
            else:
                ttk.Button(row_pre, text=f'{pct} %', command=_set_pct).pack(side='left', padx=4)

        c3, b3 = self._card(right, 'CONSIGNE ACTIVE & SÃƒâ€°CURITÃƒâ€°')
        c3.pack(fill='x', pady=(0, 10))
        self.dir_lbl = ttk.Label(b3, text='dir: Ã¢â‚¬â€', font=big)
        self.dir_lbl.pack(side='left', padx=8, pady=4)

        c4, b4 = self._card(right, 'PIVOTS ASSERVIS (GYRO)')
        c4.pack(fill='x', pady=(0, 10))
        for lbl_p, deg in [('Ã¢Å¸Â² -90Ã‚Â° (Gauche)', -90), ('Ã¢Å¸Â³ +90Ã‚Â° (Droite)', 90), ('Ã¢â€ Â» 180Ã‚Â° Demi-tour', 180)]:
            if HAS_UI:
                WDG.RoundButton(b4, text=lbl_p, kind='panel',
                                command=lambda d=deg: self.pivot(d)).pack(side='left', padx=6, pady=6)
            else:
                ttk.Button(b4, text=lbl_p, command=lambda d=deg: self.pivot(d)).pack(side='left', padx=6, pady=6)

        c5, b5 = self._card(right, 'CHARGE MOTEURS M1Ã¢â‚¬â€œM4 (PWM LIVE)')
        c5.pack(fill='both', expand=True)
        if HAS_UI:
            self.mot_bars = WDG.MotorBars(b5, width=420, height=116, colors=C)
            self.mot_bars.pack(fill='x', padx=8, pady=6)
        else:
            self.mot_bars = None

    def pivot(self, deg):
        """Rotation one-shot de deg degres, boucle fermee sur le gyro (mapper.th)."""
        rate = rot_rate_dps(self.speed_var.get())
        if rate <= 0:
            return
        dt = abs(deg) / rate
        w = 100 if deg > 0 else -100
        self.pressed.clear()
        self._pivot_th0 = self._gyro_th
        self._pivot_target = self._gyro_th - math.radians(deg)
        self.send_move(0, 0, w)
        self.dir_lbl.configure(text='dir: pivot %dÃ‚Â°...' % deg)
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(max(0.2, dt) * 2500), self.stop_mot)
        self.root.after(100, self._pivot_check)

    def _pivot_check(self):
        if not hasattr(self, '_pivot_target') or self._pivot_target is None:
            return
        th = self._gyro_th
        tgt, th0 = self._pivot_target, self._pivot_th0
        rate = rot_rate_dps(self.speed_var.get())
        anti = math.radians(rate * 0.27)
        tgt_eff = tgt + (anti if tgt < th0 else -anti)
        done = (th <= tgt_eff) if tgt < th0 else (th >= tgt_eff)
        if done:
            self.send('stop')
            self._pivot_target = None
            self.dir_lbl.configure(text='dir: pivot %.1fÃ‚Â° OK' % math.degrees(th - th0))
            self.log('pivot termine: %+.1f deg (gyro)' % math.degrees(th - th0))
            return
        self.root.after(100, self._pivot_check)

    def on_speed(self, v):
        self.speed_var.set(int(float(v)))
        self.speed_lbl.configure(text='%d %%' % self.speed_var.get())

    def compute_move(self):
        vx = vy = w = 0
        for k in self.pressed:
            if k in DIRS:
                a, b, c = DIRS[k]
                vx += a
                vy += b
                w += c
        return max(-100, min(100, vx)), max(-100, min(100, vy)), max(-100, min(100, w))

=======
#   VidÃ©o    : flux MJPEG du telephone (pull :8081 ou push :9090)
#   Console  : envoi libre de commandes + historique + log colore du trafic
# Usage : py -3.12 C:\temp\rover_app.py [IP]
import json
import math
import os
import queue
import socket
import sys
import threading
import time
from collections import deque
import tkinter as tk
from tkinter import ttk

# UI moderne (theme sombre + widgets custom) â€” fallback sur le look ttk de base si absent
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


# ---------------------------------------------------------------- reseau
class Rover:
    """Connexion TCP + thread lecteur + RECONNEXION AUTOMATIQUE.

    Le lien traverse souvent un relais (VPS frp) ou le tailnet : il tombe
    (CGNAT, 4G, doze Android, zombie inactif du firmware). L'objet survit donc
    a la coupure et se reconnecte seul ; l'app est prevenu par deux evenements
    deposes dans self.q :
        ('__lost__', raison)         lien perdu     -> "reconnexion..."
        ('__reconnected__', banner)  lien retabli   -> l'app renvoie speed/telemetry
    La derniere consigne de MOUVEMENT n'est JAMAIS rejouee (securite).
    Un 'ping' part toutes les PING_EVERY_S secondes : il entretient la
    translation NAT du relais et evite le drop "client inactif 60 s".
    """

    def __init__(self, ip, log, port=PORT, token=None):
        self.ip = ip
        self.port = port
        self.log = log
        self.token = token if token is not None else os.environ.get('ROVER_TOKEN', TOKEN_DEFAUT)
        self.q = queue.Queue()
        self.buf = b''
        self.s = None
        self.alive = False
        self.want_alive = True          # False apres close() : plus de reconnexion
        self.banner = None
        self.auth_ok = False
        self.nb_liens = 0               # connexions reussies depuis le demarrage
        self._send_lock = threading.Lock()
        self._sock_lock = threading.Lock()
        # 1re connexion : leve OSError (l'app affiche l'erreur, pas de retry auto)
        self.banner, self.auth_ok = self._handshake()
        self.nb_liens = 1
        threading.Thread(target=self._reader, daemon=True).start()
        threading.Thread(target=self._pinger, daemon=True).start()

    def _handshake(self):
        """Connecte, lit la banniere 'hello', envoie 'auth <token>'. Leve OSError."""
        s = socket.create_connection((self.ip, self.port), timeout=5)
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)   # pas de Nagle sur lien relaye
        s.settimeout(0.05)
        with self._sock_lock:
            self.s = s
            self.buf = b''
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
            try:
                d = s.recv(4096)
            except socket.timeout:
                continue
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
            try:
                d = s.recv(4096)
            except socket.timeout:
                continue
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

    def lines(self, t=3.0):
        out = []
        end = time.time() + t
        while time.time() < end:
            try:
                k, v = self.q.get(timeout=0.05)
            except queue.Empty:
                continue
            if k == 'line':
                out.append(v)
            elif k == '__closed__':
                break
            else:
                self.q.put((k, v))
                time.sleep(0.02)
        return out

    def send(self, c, quiet=False):
        with self._send_lock:
            s = self.s
            if not self.alive or s is None:
                return False
            try:
                s.sendall((c + '\n').encode())
            except OSError as e:
                self._mark_lost(str(e))
                return False
        if not quiet:
            self.log('>> ' + c)
        return True

    def close(self):
        self.want_alive = False
        self._mark_lost('arret demande')
        self.q.put(('__closed__', ''))


# ---------------------------------------------------------------- carte PC
# Toute l'integration de position est faite ICI (PC) a partir des donnees
# brutes envoyees par le rover : lignes "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz"
# (c* = consignes moteurs envoyees, imu en LSB brut Â±8g -> 4096 LSB/g).
MOT_MAX = 3600.0
VMAX = 1.45   # m/s a PWM plein (mesure live 28/11 : move 20 @ speed 20 -> ~0.058 m/s a 4 %)
WMAX = 6.9    # rad/s a PWM plein (mesure live 28/11 : w=100 @ speed 30 -> gz ~ -118 dps a 30 %)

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

class MjpegReader(threading.Thread):
    """Lit un flux MJPEG (multipart/x-mixed-replace) et garde la derniere frame."""
    def __init__(self, url, log):
        super().__init__(daemon=True)
        self.url = url; self.log = log
        self.stop_ev = threading.Event()
        self._frame = None; self._lock = threading.Lock()
        self.fps = 0.0; self.err = None; self.running = False

    def run(self):
        import http.client, urllib.parse
        try:
            u = urllib.parse.urlparse(self.url)
            conn = http.client.HTTPConnection(u.hostname, u.port or 8080, timeout=5)
            conn.request("GET", u.path or "/video")
            r = conn.getresponse()
            ct = r.getheader("Content-Type") or ""
            boundary = ct.split("boundary=")[-1].strip().strip('"').encode() if "boundary=" in ct else None
            self.running = True
            buf = b""
            n = 0; t0 = time.time()
            while not self.stop_ev.is_set():
                chunk = r.read1(65536)
                if not chunk:
                    break
                buf += chunk
                if boundary:
                    while True:
                        i = buf.find(boundary)
                        if i < 0:
                            break
                        j = buf.find(boundary, i + len(boundary))
                        if j < 0:
                            if len(buf) > 4000000:
                                buf = buf[-2000000:]
                            break
                        part = buf[i + len(boundary):j]
                        buf = buf[j:]
                        k = part.find(b"\r\n\r\n")
                        if k >= 0:
                            data = part[k + 4:]
                            if data.endswith(b"\r\n"):
                                data = data[:-2]
                            with self._lock:
                                self._frame = data
                            n += 1
                            el = time.time() - t0
                            if el >= 1.0:
                                self.fps = n / el; n = 0; t0 = time.time()
        except Exception as e:
            self.err = str(e)
        finally:
            self.running = False

    def stop(self):
        self.stop_ev.set()

    def latest(self):
        with self._lock:
            return self._frame

class PushReader(threading.Thread):
    """ReÃ§oit un flux MJPEG POUSSE par le telephone (connexion entrante sur port local)."""
    def __init__(self, port, log):
        super().__init__(daemon=True)
        self.port = port; self.log = log
        self.stop_ev = threading.Event()
        self._frame = None; self._lock = threading.Lock()
        self.fps = 0.0; self.err = None; self.running = False

    def run(self):
        import socket as _s
        srv = None
        try:
            srv = _s.socket(); srv.setsockopt(_s.SOL_SOCKET, _s.SO_REUSEADDR, 1)
            srv.bind(("0.0.0.0", self.port)); srv.listen(1); srv.settimeout(1.0)
            self.running = True
            self.log("push: Ã©coute sur port %d (attente du tÃ©lÃ©phoneâ€¦)" % self.port)
            while not self.stop_ev.is_set():
                try:
                    conn, addr = srv.accept()
                except _s.timeout:
                    continue
                self.log("push: connexion reÃ§ue de %s" % (addr,))
                conn.settimeout(5.0)
                buf = b""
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
                        while True:
                            i = buf.find(b"--frame")
                            if i < 0:
                                break
                            j = buf.find(b"--frame", i + 7)
                            if j < 0:
                                if len(buf) > 4000000:
                                    buf = buf[-2000000:]
                                break
                            part = buf[i + 7:j]; buf = buf[j:]
                            k = part.find(b"\r\n\r\n")
                            if k >= 0:
                                data = part[k + 4:]
                                if data.endswith(b"\r\n"):
                                    data = data[:-2]
                                with self._lock:
                                    self._frame = data
                                n += 1
                                el = time.time() - t0
                                if el >= 1.0:
                                    self.fps = n / el; n = 0; t0 = time.time()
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

    def feed_line(self, l, speed_pct=None):
        """Parse une ligne 'tl ...' et integre la pose. Retourne True si ok."""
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
        g = ('gyro(biais %.0f LSB)' % self.gz_bias) if (self.use_gyro and self.gz_calibrated) else 'consigne'
        return 'pose x=%.3f y=%.3f th=%.3f slip=%.2f cap=%s (PC)' % (self.x, self.y, self.th, self.slip, g)


# ---------------------------------------------------------------- appli
class App:
    def __init__(self, root):
        self.root = root
        root.title('Rover Astra â€” Tableau de bord')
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
                self.btn_disconnect = WDG.RoundButton(self.top.right, text='DÃ©connecter', kind='ghost',
                                                      command=self.disconnect)
                self.btn_disconnect.pack(side='left', padx=3, pady=11)

                tk.Frame(self.top.right, bg=C['border'], width=1).pack(side='left', fill='y', padx=10, pady=10)
                self.bat_gauge = WDG.BatteryGauge(self.top.right, width=136, height=34, colors=C)
                self.bat_gauge.pack(side='left', padx=4, pady=10)

                self.btn_stop = WDG.RoundButton(self.top.right, text='â–  STOP', kind='danger',
                                                command=self.full_stop, font=('Segoe UI', 10, 'bold'))
                self.btn_stop.pack(side='left', padx=(10, 0), pady=10)
            else:
                ttk.Button(self.top.right, text='Connecter', command=self.connect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='Deconnecter', command=self.disconnect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='â–  STOP', command=self.full_stop).pack(side='left', padx=10)
                self.bat_gauge = None
                self.conn_led = None

            # --- corps : sidebar verticale (6 vues separees) + zone de pages empilees
            body = tk.Frame(root, bg=C['bg'])
            body.pack(fill='both', expand=True)
            self.sidebar = LAY.Sidebar(
                body,
                items=[
                    ('ðŸŽ®', 'Conduite', 'drive'),
                    ('âš™', 'Moteurs', 'mot'),
                    ('ðŸ“¡', 'Capteurs', 'sens'),
                   ('ðŸ“·', 'VidÃ©o', 'video'),
                    ('âŒ¨', 'Console', 'cli'),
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
            self.conn_lbl = self.status.add_item('dÃ©connectÃ©')
            self._set_status(self.conn_lbl, 'err')
            self.bat_lbl = self.status.add_item('bat: â€”')
            self.st_pose = self.status.add_item('pose: â€”')
            self.st_cap = self.status.add_item('cap: â€”')
            self.st_diag = self.status.add_item('trames: â€”')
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
        self.nb.add(self.tab_drive, text='  ðŸŽ® Conduite  ')
        self.nb.add(self.tab_mot, text='  âš™ Moteurs  ')
        self.nb.add(self.tab_sens, text='  ðŸ“¡ Capteurs  ')
        self.tab_video = ttk.Frame(self.nb)
        self.nb.add(self.tab_video, text='  ðŸ“· VidÃ©o  ')
        self.nb.add(self.tab_cli, text='  âŒ¨ Console  ')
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
            self.btn_connect = WDG.RoundButton(bar, text='â— Connecter', kind='accent',
                                               command=self.connect)
            self.btn_connect.pack(side='left', padx=4)
            self.btn_disconnect = WDG.RoundButton(bar, text='â—‹ DÃ©connecter', kind='ghost',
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
            self.pose_card.set('â€”')
            self.cap_card = WDG.StatCard(bar, 'CAP')
            self.cap_card.pack(side='left', padx=6)
            self.cap_card.set('â€”')
            self.diag_card = WDG.StatCard(bar, 'TRAMES / REJETS')
            self.diag_card.pack(side='left', padx=6)
            self.diag_card.set('â€”')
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
        self.conn_lbl.configure(text='dÃ©connectÃ©')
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
            self.conn_lbl.configure(text='connectÃ© - %s (%s)' % (self.profil, r.banner))
        else:
            self.conn_lbl.configure(text='connectÃ© - %s SANS auth (%s)' % (self.profil, r.banner))
            self.log('!! auth refusee : verifier ROVER_TOKEN et le token firmware (settoken)')
        self._set_status(self.conn_lbl, 'ok' if r.auth_ok else 'warn')
        self._set_led('ok')
        self.send('speed %d' % self.speed_var.get())
        self.send('telemetry 1')
        self.root.after(300, self.poll_status)

    def disconnect(self):
        self._conn_gen += 1
        self._connecting = False
        self._connect_result = None
        if self.r:
            self.r.send('stop')
            self.r.send('telemetry 0')
            self.r.close()
            self.r = None
        self.conn_lbl.configure(text='dÃ©connectÃ©')
        self._set_status(self.conn_lbl, 'err')
        self._set_led('off')

    def poll_status(self):
        if self.r and self.r.alive:
            self.send('bat')
            self.send('status')
        self.root.after(2500, self.poll_status)

    # ================================================== onglet CONDUITE
    def build_drive(self):
        t = self.tab_drive
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)
        big = THEME.FONT_BIG if HAS_UI else ('TkDefaultFont', 11, 'bold')

        # ---- colonne gauche : pave directionnel ergonomique
        c1, b1 = self._card(main, 'PILOTAGE MANUEL â€” ZQSD / A E (maintenir) Â· ESPACE = STOP')
        c1.configure(width=380)
        c1.pack(side='left', padx=(0, 12), fill='y')
        if HAS_UI:
            self.pad = WDG.DirectionPad(b1, colors=C, on_press=self.key_down, on_release=self.key_up)
            self.pad.pack(padx=12, pady=16)
            self.btn = getattr(self.pad, 'buttons', {})
        else:
            pad = ttk.Frame(b1)
            pad.pack(padx=10, pady=10)
            self.btn = {}

            def mk(row, col, label, key):
                b = ttk.Button(pad, text=label, width=9)
                b.grid(row=row, column=col, padx=4, pady=4)
                b.bind('<ButtonPress-1>', lambda e, k=key: self.key_down(k))
                b.bind('<ButtonRelease-1>', lambda e, k=key: self.key_up(k))
                self.btn[key] = b

            mk(0, 1, 'Z\navancer', 'z')
            mk(1, 0, 'Q\ngauche', 'q')
            mk(1, 1, 'STOP', ' ')
            mk(1, 2, 'D\ndroite', 'd')
            mk(2, 1, 'S\nreculer', 's')
            mk(0, 0, 'A\nrot G', 'a')
            mk(0, 2, 'E\nrot D', 'e')
            self.btn[' '].bind('<ButtonPress-1>', lambda e: self.full_stop())

        ttk.Label(b1, text='Astuce : combinable en diagonale (ex. Z + D)',
                  foreground=C.get('muted', '#888')).pack(pady=(6, 0))

        # ---- colonne droite : vitesse, etat, pivots, jauges moteurs
        right = tk.Frame(main, bg=_bg)
        right.pack(side='left', fill='both', expand=True)

        c2, b2 = self._card(right, 'VITESSE DE CROISIÃˆRE (15 â€“ 40 %)')
        c2.pack(fill='x', pady=(0, 10))
        row_sp = ttk.Frame(b2)
        row_sp.pack(fill='x', pady=4)
        self.speed_var = tk.IntVar(value=25)
        self.speed_scale = ttk.Scale(row_sp, from_=15, to=40, orient='horizontal', length=240,
                                     command=self.on_speed)
        self.speed_scale.set(25)
        self.speed_scale.pack(side='left', padx=(4, 12))
        self.speed_lbl = ttk.Label(row_sp, text='25 %', font=big, foreground=C.get('accent', '#38bdf8'))
        self.speed_lbl.pack(side='left', padx=6)
        ttk.Button(row_sp, text='Appliquer', style='Accent.TButton' if HAS_UI else 'TButton',
                   command=lambda: self.send('speed %d' % self.speed_var.get())).pack(side='right', padx=6)

        row_pre = ttk.Frame(b2)
        row_pre.pack(fill='x', pady=(6, 2))
        ttk.Label(row_pre, text='Paliers rapides :', foreground=C.get('muted', '#888')).pack(side='left', padx=4)
        for pct in (15, 25, 35, 40):
            def _set_pct(p=pct):
                self.speed_scale.set(p)
                self.on_speed(p)
                self.send('speed %d' % p)

            if HAS_UI:
                WDG.RoundButton(row_pre, text=f'{pct} %', kind='panel', padx=10, pady=3,
                                command=_set_pct).pack(side='left', padx=4)
            else:
                ttk.Button(row_pre, text=f'{pct} %', command=_set_pct).pack(side='left', padx=4)

        c3, b3 = self._card(right, 'CONSIGNE ACTIVE & SÃ‰CURITÃ‰')
        c3.pack(fill='x', pady=(0, 10))
        self.dir_lbl = ttk.Label(b3, text='dir: â€”', font=big)
        self.dir_lbl.pack(side='left', padx=8, pady=4)

        c4, b4 = self._card(right, 'PIVOTS ASSERVIS (GYRO)')
        c4.pack(fill='x', pady=(0, 10))
        for lbl_p, deg in [('âŸ² -90Â° (Gauche)', -90), ('âŸ³ +90Â° (Droite)', 90), ('â†» 180Â° Demi-tour', 180)]:
            if HAS_UI:
                WDG.RoundButton(b4, text=lbl_p, kind='panel',
                                command=lambda d=deg: self.pivot(d)).pack(side='left', padx=6, pady=6)
            else:
                ttk.Button(b4, text=lbl_p, command=lambda d=deg: self.pivot(d)).pack(side='left', padx=6, pady=6)

        c5, b5 = self._card(right, 'CHARGE MOTEURS M1â€“M4 (PWM LIVE)')
        c5.pack(fill='both', expand=True)
        if HAS_UI:
            self.mot_bars = WDG.MotorBars(b5, width=420, height=116, colors=C)
            self.mot_bars.pack(fill='x', padx=8, pady=6)
        else:
            self.mot_bars = None

    def pivot(self, deg):
        """Rotation one-shot de deg degres, boucle fermee sur le gyro (mapper.th)."""
        rate = rot_rate_dps(self.speed_var.get())
        if rate <= 0:
            return
        dt = abs(deg) / rate
        w = 100 if deg > 0 else -100
        self.pressed.clear()
        self._pivot_th0 = self._gyro_th
        self._pivot_target = self._gyro_th - math.radians(deg)
        self.send_move(0, 0, w)
        self.dir_lbl.configure(text='dir: pivot %dÂ°...' % deg)
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(max(0.2, dt) * 2500), self.stop_mot)
        self.root.after(100, self._pivot_check)

    def _pivot_check(self):
        if not hasattr(self, '_pivot_target') or self._pivot_target is None:
            return
        th = self._gyro_th
        tgt, th0 = self._pivot_target, self._pivot_th0
        rate = rot_rate_dps(self.speed_var.get())
        anti = math.radians(rate * 0.27)
        tgt_eff = tgt + (anti if tgt < th0 else -anti)
        done = (th <= tgt_eff) if tgt < th0 else (th >= tgt_eff)
        if done:
            self.send('stop')
            self._pivot_target = None
            self.dir_lbl.configure(text='dir: pivot %.1fÂ° OK' % math.degrees(th - th0))
            self.log('pivot termine: %+.1f deg (gyro)' % math.degrees(th - th0))
            return
        self.root.after(100, self._pivot_check)

    def on_speed(self, v):
        self.speed_var.set(int(float(v)))
        self.speed_lbl.configure(text='%d %%' % self.speed_var.get())

    def compute_move(self):
        vx = vy = w = 0
        for k in self.pressed:
            if k in DIRS:
                a, b, c = DIRS[k]
                vx += a
                vy += b
                w += c
        return max(-100, min(100, vx)), max(-100, min(100, vy)), max(-100, min(100, w))

>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
    def send_move(self, vx, vy, w):
        if vx != 0 and vy == 0 and w == 0:
            DRIFT = DRIFT_DPS if vx > 0 else DRIFT_DPS_BACK
            if DRIFT == 0:
                DRIFT = 0.0
            om = (self.speed_var.get() / 100.0) * WMAX
            if om > 0:
                w = w + int(round(math.radians(DRIFT) / om * 100))
                w = max(-100, min(100, w))
        self.send('move %d %d %d' % (vx, vy, w))
        self.dir_lbl.configure(text='dir: (%d,%d,%d)' % (vx, vy, w))
<<<<<<< HEAD

    def key_down(self, k):
        k = ' ' if k == 'space' else k.lower()
        if k in DIRS:
            self.pressed.add(k)
            if hasattr(self, 'pad'):
                self.pad.set_active(k, True)
            vx, vy, w = self.compute_move()
            self.send_move(vx, vy, w)
        elif k == ' ':
            if hasattr(self, 'pad'):
                self.pad.set_active('space', True)
            self.full_stop()

    def key_up(self, k):
        k = ' ' if k == 'space' else k.lower()
        if hasattr(self, 'pad'):
            self.pad.set_active(k, False)
        if k in DIRS:
            self.pressed.discard(k)
            if self.pressed:
                vx, vy, w = self.compute_move()
                self.send_move(vx, vy, w)
            else:
                self.send('stop')
                self.dir_lbl.configure(text='dir: Ã¢â‚¬â€')

    def on_key_press(self, e):
        if isinstance(e.widget, (tk.Entry, ttk.Entry, ttk.Spinbox, tk.Text)):
            return
        self.key_down(e.char)

    def on_key_release(self, e):
        if isinstance(e.widget, (tk.Entry, ttk.Entry, ttk.Spinbox, tk.Text)):
            return
        self.key_up(e.char)

    def full_stop(self):
        self.pressed.clear()
        if hasattr(self, 'pad'):
            for k in ('z', 'q', 's', 'd', 'a', 'e', 'space'):
                self.pad.set_active(k, False)
        self.send('stop')
        self.dir_lbl.configure(text='dir: STOP')

    def build_video(self):
        t = self.tab_video
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        _raised = getattr(self, '_C', {}).get('raised', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        c0, b0 = self._card(main, 'CAMÃƒâ€°RA DU TÃƒâ€°LÃƒâ€°PHONE (MJPEG Ã¢â‚¬â€ appli "IP Webcam" sur le tel)')
        c0.pack(fill='x', pady=6)
        row = tk.Frame(b0, bg=_raised); row.pack(fill='x', padx=6, pady=4)
        ttk.Label(row, text='URL:').pack(side='left')
        self.video_url = tk.StringVar(value='http://10.194.178.1:8080/video')
        ttk.Entry(row, textvariable=self.video_url, width=38).pack(side='left', padx=4)
        ttk.Button(row, text='Ã¢â€“Â¶ Start', command=self.video_start).pack(side='left', padx=4)
        ttk.Button(row, text='Ã¢â€“Â  Stop', command=self.video_stop).pack(side='left')
        ttk.Button(row, text='Ã¢â€¡Âª Push (rÃƒÂ©ception :9090)', command=self.video_push).pack(side='left', padx=8)
        self.video_lbl = ttk.Label(b0, text='arrÃƒÂªtÃƒÂ©e Ã¢â‚¬â€ appli "IP Webcam" sur le tel, puis Start')
        self.video_lbl.pack(anchor='w', padx=6, pady=2)
        c1, b1 = self._card(main, 'FLUX EN DIRECT')
        c1.pack(fill='both', expand=True, pady=6)
        self.video_cv = tk.Canvas(b1, bg='black', highlightthickness=0)
        self.video_cv.pack(fill='both', expand=True, padx=6, pady=6)
        self._mj = None
        self._video_after = None
        self._vt = None

    def video_start(self):
        self.video_stop()
        url = self.video_url.get().strip()
        self._mj = MjpegReader(url, self.log)
        self._mj.start()
        self.video_lbl.configure(text='connexion ÃƒÂ  %s Ã¢â‚¬Â¦' % url)
        self._video_tick()

    def video_stop(self):
        if self._mj is not None:
            self._mj.stop(); self._mj = None
        if self._video_after is not None:
            try: self.root.after_cancel(self._video_after)
            except Exception: pass
            self._video_after = None
        self.video_lbl.configure(text='arrÃƒÂªtÃƒÂ©e')

    def _video_tick(self):
        mj = self._mj
        if mj is None:
            return
        f = mj.latest()
        if f:
            try:
                import io as _io
                from PIL import Image, ImageTk
                img = Image.open(_io.BytesIO(f)); img.thumbnail((640, 480))
                self._vt = ImageTk.PhotoImage(img)
                self.video_cv.delete('all')
                self.video_cv.create_image(2, 2, anchor='nw', image=self._vt)
            except Exception as e:
                self.log('video decode: %s' % e)
        if mj.running:
            self.video_lbl.configure(text='Ã¢â€”Â en direct Ã¢â‚¬â€ %.1f fps' % mj.fps)
        else:
            self.video_lbl.configure(text='erreur: %s' % (mj.err or 'connexion perdue'))
        self._video_after = self.root.after(80, self._video_tick)

    def video_push(self):
        """Mode push : le tÃƒÂ©lÃƒÂ©phone envoie le flux vers ce PC (port 9090)."""
        self.video_stop()
        self._mj = PushReader(9090, self.log)
        self._mj.start()
        self.video_lbl.configure(text='push: ÃƒÂ©coute sur :9090, en attente du tÃƒÂ©lÃƒÂ©phoneÃ¢â‚¬Â¦')
        self._video_tick()

    # ================================================== onglet MOTEURS
    def build_motors(self):
        t = self.tab_mot
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)
        g = 'Ghost.TButton' if HAS_UI else 'TButton'

        c0, b0 = self._card(main, 'PUISSANCE & DURÃƒâ€°E DÃ¢â‚¬â„¢IMPULSION')
        c0.pack(fill='x', pady=(0, 10))
        ttk.Label(b0, text='Puissance PWM :').pack(side='left', padx=6)
        self.pow_var = tk.IntVar(value=300)
        self.pow_lbl = ttk.Label(b0, text='300', width=6, font=('Consolas', 10, 'bold'))

        def _on_pow(v):
            val = int(float(v))
            self.pow_var.set(val)
            self.pow_lbl.configure(text=str(val))

        sc_pow = ttk.Scale(b0, from_=-3600, to=3600, orient='horizontal', length=220, command=_on_pow)
        sc_pow.set(300)
        sc_pow.pack(side='left', padx=6)
        self.pow_lbl.pack(side='left')

        ttk.Label(b0, text='   DurÃƒÂ©e (s) :').pack(side='left', padx=(14, 0))
        self.dur_var = tk.DoubleVar(value=0.6)
        self.dur_lbl = ttk.Label(b0, text='0.6 s', width=6, font=('Consolas', 10, 'bold'))

        def _on_dur(v):
            val = round(float(v), 1)
            self.dur_var.set(val)
            self.dur_lbl.configure(text=f'{val:.1f} s')

        sc_dur = ttk.Scale(b0, from_=0.1, to=2.0, orient='horizontal', length=130, command=_on_dur)
        sc_dur.set(0.6)
        sc_dur.pack(side='left', padx=6)
        self.dur_lbl.pack(side='left')

        c1, b1 = self._card(main, 'TEST INDIVIDUEL DES CANAUX M1 Ã¢â‚¬â€œ M4 (Ã‚Â±3600)')
        c1.pack(fill='x', pady=(0, 10))
        self.ch_vars = [tk.IntVar(value=0) for _ in range(4)]
        for i in range(4):
            f = ttk.LabelFrame(b1, text=' M%d ' % (i + 1))
            f.pack(side='left', expand=True, fill='x', padx=8, pady=6)
            sc = ttk.Scale(f, from_=3600, to=-3600, orient='vertical', length=150,
                           command=lambda v, idx=i: self.ch_vars[idx].set(int(float(v))))
            sc.set(0)
            sc.pack(pady=4)
            ttk.Label(f, textvariable=self.ch_vars[i], font=('Consolas', 10, 'bold')).pack()
            bf = ttk.Frame(f)
            bf.pack(pady=4)
            ttk.Button(bf, text='+', width=3, style=g,
                       command=lambda idx=i, s=sc: (self.ch_vars[idx].set(abs(self.ch_vars[idx].get()) or 400), s.set(self.ch_vars[idx].get()))).pack(side='left', padx=2)
            ttk.Button(bf, text='0', width=3, style=g,
                       command=lambda idx=i, s=sc: (self.ch_vars[idx].set(0), s.set(0))).pack(side='left', padx=2)
            ttk.Button(bf, text='-', width=3, style=g,
                       command=lambda idx=i, s=sc: (self.ch_vars[idx].set(-abs(self.ch_vars[idx].get()) or -400), s.set(self.ch_vars[idx].get()))).pack(side='left', padx=2)

        c2, b2 = self._card(main, 'EXÃƒâ€°CUTION & PRESETS DIRECTIONNELS')
        c2.pack(fill='x', pady=(0, 8))
        if HAS_UI:
            WDG.RoundButton(b2, text='Ã¢â€“Â¶ Envoyer impulsion', kind='accent', command=self.pulse).pack(side='left', padx=6, pady=6)
            WDG.RoundButton(b2, text='Ã¢â€“Â  STOP', kind='danger', command=self.stop_mot).pack(side='left', padx=6)
            WDG.RoundButton(b2, text='RÃƒÂ©initialiser ÃƒÂ  0', kind='ghost',
                            command=lambda: [v.set(0) for v in self.ch_vars]).pack(side='left', padx=6)
        else:
            ttk.Button(b2, text='Envoyer impulsion', command=self.pulse).pack(side='left', padx=6, pady=6)
            ttk.Button(b2, text='STOP', command=self.stop_mot).pack(side='left', padx=6)
            ttk.Button(b2, text='Tout ÃƒÂ  0', command=lambda: [v.set(0) for v in self.ch_vars]).pack(side='left', padx=6)

        row_m = ttk.Frame(b2)
        row_m.pack(fill='x', pady=(6, 4))
        for label, mv in [('Ã¢â€“Â² Avancer', (100, 0, 0)), ('Ã¢â€“Â¼ Reculer', (-100, 0, 0)),
                          ('Ã¢â€”â‚¬ Gauche', (0, -100, 0)), ('Ã¢â€“Â¶ Droite', (0, 100, 0)),
                          ('Ã¢Å¸Â² Rot. G', (0, 0, -100)), ('Ã¢Å¸Â³ Rot. D', (0, 0, 100))]:
            if HAS_UI:
                WDG.RoundButton(row_m, text=label, kind='panel',
                                command=lambda m=mv: self.preset_move(m)).pack(side='left', padx=4)
            else:
                ttk.Button(row_m, text=label, command=lambda m=mv: self.preset_move(m)).pack(side='left', padx=4)

        ttk.Label(main, text='SÃƒÂ©curitÃƒÂ© : chaque essai = impulsion de la durÃƒÂ©e rÃƒÂ©glÃƒÂ©e puis arrÃƒÂªt auto (dead-man firmware 3 s).',
                  foreground=C.get('muted', '#666')).pack(pady=4)

    def pulse(self):
        v = [x.get() for x in self.ch_vars]
        self.send('mot %d %d %d %d' % tuple(v))
        d = max(0.1, self.dur_var.get())
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(d * 1000), self.stop_mot)

    def stop_mot(self):
        self.send('stop')

    def preset_move(self, mv):
        vx, vy, w = mv
        p = max(1, abs(self.pow_var.get())) // 36 or 1
        self.send_move(vx * p // 100 or vx, vy * p // 100 or vy, w * p // 100 or w)
        d = max(0.1, self.dur_var.get())
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(d * 1000), self.stop_mot)

    # ================================================== onglet CAPTEURS
    def build_sensors(self):
        t = self.tab_sens
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)
        big = THEME.FONT_BIG if HAS_UI else 'TkDefaultFont'

        c0, b0 = self._card(main, 'VALEURS CAPTEURS EN DIRECT')
        c0.pack(fill='x', pady=(0, 10))
        self.imu_lbl = ttk.Label(b0, text='imu: Ã¢â‚¬â€', font=big)
        self.imu_lbl.pack(side='left', padx=12, pady=6)
        self.bat2_lbl = ttk.Label(b0, text='bat: Ã¢â‚¬â€', font=big)
        self.bat2_lbl.pack(side='left', padx=12)
        self.diag_lbl = ttk.Label(b0, text='diag: Ã¢â‚¬â€', font=big)
        self.diag_lbl.pack(side='left', padx=12)

        c1, b1 = self._card(main, 'SONDES & DIAGNOSTICS')
        c1.pack(fill='x', pady=(0, 10))
        row1 = ttk.Frame(b1)
        row1.pack(fill='x', pady=3)
        row2 = ttk.Frame(b1)
        row2.pack(fill='x', pady=3)
        cmds1 = [('Ã°Å¸â€œÂ IMU', 'imu'), ('Ã¢â€”Å’ Calib Bias (10s)', 'bias'),
                 ('Ã°Å¸â€â€¹ Batterie', 'bat'), ('Ã°Å¸Â©Âº Diag', 'diag'), ('Ã°Å¸â€œÅ  Status', 'status')]
        cmds2 = [('Ã°Å¸â€œÂ Pinscan', 'pinscan'), ('Ã°Å¸â€Å’ I2C Scan', 'i2csc'), ('Ã°Å¸Â§Â­ OdomÃƒÂ©trie', 'odo'),
                 ('Ã¢Å¾Â¡ Go 1m', 'go 1'), ('Ã¢Å¸Â³ Turn 90Ã‚Â°', 'turn 90')]
        for row, cmds in ((row1, cmds1), (row2, cmds2)):
            for txt, cmd in cmds:
                if HAS_UI:
                    WDG.RoundButton(row, text=txt, kind='panel', padx=10, pady=4,
                                    command=lambda cc=cmd: self.send(cc)).pack(side='left', padx=4)
                else:
                    ttk.Button(row, text=txt, command=lambda cc=cmd: self.send(cc)).pack(side='left', padx=4)

    # ================================================== onglet CONSOLE
    def build_console(self):
        t = self.tab_cli
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)

        # Raccourcis commandes frequentes
        chips = tk.Frame(main, bg=_bg)
        chips.pack(fill='x', pady=(0, 8))
        ttk.Label(chips, text='Commandes rapides :', background=_bg,
                  foreground=C.get('muted', '#888')).pack(side='left', padx=(0, 8))
        for qcmd in ('help', 'status', 'diag', 'odo', 'odo reset', 'wifi list', 'get'):
            if HAS_UI:
                WDG.RoundButton(chips, text=qcmd, kind='panel', padx=9, pady=2,
                                command=lambda c=qcmd: self.send(c)).pack(side='left', padx=3)
            else:
                ttk.Button(chips, text=qcmd, command=lambda c=qcmd: self.send(c)).pack(side='left', padx=3)

        bar = tk.Frame(main, bg=_bg)
        bar.pack(fill='x', pady=(0, 8))
        self.cli_var = tk.StringVar()
        e = ttk.Entry(bar, textvariable=self.cli_var, font=(THEME.FONT_MONO if HAS_UI else 'TkFixedFont'))
        e.pack(side='left', fill='x', expand=True, padx=(0, 6))
        e.bind('<Return>', lambda ev: self.cli_send())
        self.cli_hist = []
        self.cli_hist_idx = 0
        self.CLI_CMDS = [
            'ping', 'stop', 'speed', 'move', 'mot', 'telemetry', 'imu', 
            'pinscan', 'i2csc', 'i2cr', 'bat',
            'bias', 'diag', 'status', 'odo', 'odo reset', 'go', 'turn', 'stall',
            'time', 'log start', 'log stop', 'log status', 'log dump', 'log erase',
            'rec', 'play', 'macro', 'settoken', 'wifi list', 'wifi add', 'wifi del',
            'set', 'get', 'conf save', 'conf reset', 'reboot', 'bootloader',
            'flash', 'help', 'auth',
        ]

        def hist_up(ev):
            if self.cli_hist and self.cli_hist_idx > 0:
                self.cli_hist_idx -= 1
                self.cli_var.set(self.cli_hist[self.cli_hist_idx])
            return 'break'

        def hist_down(ev):
            if self.cli_hist and self.cli_hist_idx < len(self.cli_hist) - 1:
                self.cli_hist_idx += 1
                self.cli_var.set(self.cli_hist[self.cli_hist_idx])
            else:
                self.cli_hist_idx = len(self.cli_hist)
                self.cli_var.set('')
            return 'break'

        def tab_complete(ev):
            cur = self.cli_var.get()
            for c in self.CLI_CMDS:
                if c.startswith(cur) and c != cur:
                    self.cli_var.set(c)
                    e.icursor('end')
                    break
            return 'break'

        e.bind('<Up>', hist_up)
        e.bind('<Down>', hist_down)
        e.bind('<Tab>', tab_complete)

        if HAS_UI:
            WDG.RoundButton(bar, text='Ã¢Å¾Â¤ Envoyer', kind='accent', command=self.cli_send).pack(side='left', padx=4)
            WDG.RoundButton(bar, text='Ã°Å¸â€”â€˜ Effacer', kind='ghost',
                            command=lambda: (self.log_pane.clear(), self.log('--- clear ---'))).pack(side='left', padx=4)
            self.log_pane = WDG.LogPane(main, colors=C)
            self.log_pane.pack(fill='both', expand=True)
            self.log_txt = self.log_pane.text
        else:
            ttk.Button(bar, text='Envoyer', command=self.cli_send).pack(side='left', padx=4)
            ttk.Button(bar, text='Effacer', command=lambda: self.log('--- clear ---')).pack(side='left', padx=4)
            self.log_txt = tk.Text(main, height=24, state='disabled')
            self.log_txt.pack(fill='both', expand=True, padx=4, pady=4)

    def cli_send(self):
        c = self.cli_var.get().strip()
        if not c:
            return
        first = c.split()[0] if c.split() else ''
        if first in ('reboot', 'bootloader', 'flash'):
            try:
                from tkinter import messagebox
                if not messagebox.askyesno('Confirmation',
                                           'Commande dangereuse: %r\nConfirmer ?' % c):
                    self.log('>> annule: ' + c)
                    self.cli_var.set('')
                    return
            except Exception:
                pass
        self.send(c)
        if not self.cli_hist or self.cli_hist[-1] != c:
            self.cli_hist.append(c)
        self.cli_hist_idx = len(self.cli_hist)
        self.cli_var.set('')

    # ================================================== boucle principale
    def poll(self):
        self._traiter_connexion()
        if self.r:
            try:
                while True:
                    k, v = self.r.q.get_nowait()
                    if k == '__closed__':
                        self.conn_lbl.configure(text='CONNEXION PERDUE')
                        self._set_status(self.conn_lbl, 'err')
                        self._set_led('err')
                        self.r = None
                    elif k == '__lost__':
                        self.conn_lbl.configure(text='LIEN PERDU - reconnexion...')
                        self._set_status(self.conn_lbl, 'err')
                        self._set_led('err')
                        self.log('!! lien perdu (%s) - reconnexion auto, consigne non rejouee'
                                 % (v or '?'))
                    elif k == '__reconnected__':
                        self.conn_lbl.configure(text='reconnectÃƒÂ© - %s (%s)'
                                                % (getattr(self, 'profil', '?'), v or 'ok'))
                        self._set_status(self.conn_lbl, 'ok')
                        self._set_led('ok')
                        self.log('== lien retabli (%s) - speed + telemetry renvoyes' % (v or 'ok'))
                        self.send('speed %d' % self.speed_var.get())
                        self.send('telemetry 1')
                    elif v.startswith('bat '):
                        self.bat_lbl.configure(text='bat: %s V' % v[4:])
                        self.bat2_lbl.configure(text='bat: %s V' % v[4:])
                        try:
                            vb = float(v[4:])
                            self._bat_check(vb)
                            if self.bat_gauge:
                                self.bat_gauge.set_voltage(vb)
                                self.bat_gauge.set_low(vb < 6.4)
                        except ValueError:
                            pass
                    elif v.startswith('tl '):
                        self.mapper.feed_line(v, self.speed_var.get())
                        self._gyro_th = self.mapper.th_gyro
                        if self.mapper.vbat:
                            self.bat_lbl.configure(text='bat: %.1f V' % self.mapper.vbat)
                            self.bat2_lbl.configure(text='bat: %.1f V' % self.mapper.vbat)
                            self._bat_check(self.mapper.vbat)
                        try:
                            pp = v.split()
                            cc = [int(pp[2 + i]) for i in range(4)]
                            if getattr(self, 'mot_bars', None) is not None:
                                self.mot_bars.set_levels(cc)
                        except (ValueError, IndexError):
                            pass
                    elif v.startswith('imu '):
                        self.imu_lbl.configure(text=v)
                        self.log('<< ' + v)
                    elif v.startswith('diag '):
                        self.diag_lbl.configure(text=v)
                        self.log('<< ' + v)
                    elif v.startswith('status '):
                        d = {}
                        for tok in v.split()[1:]:
                            k, _, val = tok.partition('=')
                            if k:
                                d[k] = val
                        self.last_status = d
                        try:
                            rssi = int(d.get('rssi', '0') or 0)
                        except ValueError:
                            rssi = 0
                        if getattr(self, 'rssi_gauge', None) is not None:
                            self.rssi_gauge.set_dbm(rssi)
                        if d.get('lockout') == '1':
                            self.log('!! LOCKOUT actif (bat_crit ou tilt) Ã¢â‚¬â€ commandes move bloquees')
                    elif v.startswith('warn '):
                        self.log('<< ' + v)
                        if v.startswith('warn bat_'):
                            self._bat_warned = True
                            self.bat_lbl.configure(foreground='red')
                            if self.bat_gauge:
                                self.bat_gauge.set_low(True)
                            self.log('!! ALERTE BATTERIE: ' + v + ' Ã¢â‚¬â€ stop 6.4 V / warn 6.8 V')
                        elif v.startswith('warn tilt'):
                            self.log('!! ALERTE TILT: rover bascule, moteurs bloques (err lockout)')
                        elif v.startswith('warn stall'):
                            self.log('!! ALERTE STALL: ' + v)
                    elif v.startswith('err lockout') or v.startswith('err rate'):
                        self.log('!! ' + v)
                        self.conn_lbl.configure(text=v)
                        self._set_status(self.conn_lbl, 'warn')
                    elif v and v != 'pong':
                        self.log('<< ' + v)
            except queue.Empty:
                pass
        self._update_hud()
        self.root.after(100, self.poll)

    def _bat_check(self, vb):
        """Securite batterie : warn < 6.4 V, et STOP auto envoye une fois par episode bas."""
        if vb < 6.4:
            if not getattr(self, '_bat_warned', False):
                self._bat_warned = True
                self.log('!! BATTERIE BASSE %.1f V (2S) Ã¢â‚¬â€ risque de brownout, branche l USB ou charge' % vb)
                self.bat_lbl.configure(foreground='red')
            if not getattr(self, '_bat_stopped', False):
                self._bat_stopped = True
                if self.r and self.r.alive:
                    self.send('stop')
                self.log('!! STOP auto envoye (bat < 6.4 V)')
        elif vb >= 6.6:
            self._bat_warned = False
            self._bat_stopped = False
            self.bat_lbl.configure(foreground=getattr(self, '_C', {}).get('text', '#000000'))

    def _update_hud(self):
        """Met a jour la barre de statut (jauge batterie, pose, cap, diag, cadran)."""
        if not HAS_UI and not HAS_LAYOUT:
            return
        m = self.mapper
        if getattr(self, 'st_pose', None) is not None:
            self.st_pose.configure(text='pose: ' + m.pose_line())
        if getattr(self, 'st_cap', None) is not None:
            mode = 'gyro' if (m.use_gyro and m.gz_calibrated) else 'cmd'
            self.st_cap.configure(text='cap: %dÃ‚Â° %s' % (round(math.degrees(m.th)) % 360, mode))
        if getattr(self, 'st_diag', None) is not None:
            d = m.diag
            rej = d['bad_dt'] + d['dup']
            self.st_diag.configure(text='%d tr / %d rej' % (d['n'], rej))
        if getattr(self, 'pose_card', None):
            self.pose_card.set('%.2f, %.2f' % (m.x, m.y))
        if getattr(self, 'cap_card', None):
            mode = 'gyro' if (m.use_gyro and m.gz_calibrated) else 'cmd'
            self.cap_card.set('%dÃ‚Â° %s' % (round(math.degrees(m.th)) % 360, mode),
                              state='ok' if mode == 'gyro' else None)
        if getattr(self, 'diag_card', None):
            d = m.diag
            rej = d['bad_dt'] + d['dup']
            self.diag_card.set('%d tr / %d rej' % (d['n'], rej), state='err' if rej else 'ok')
        if getattr(self, 'bat_gauge', None) and m.vbat:
            self.bat_gauge.set_voltage(m.vbat)
            self.bat_gauge.set_low(m.vbat < 6.4)
        if hasattr(self, 'dial'):
            self.dial.set_heading(math.degrees(m.th) % 360)

    def quit(self):
        if self.r:
            self.r.send('stop')
            self.r.send('telemetry 0')
            time.sleep(0.15)
            self.r.close()
        self.root.destroy()


if __name__ == '__main__':
    root = tk.Tk()
    App(root)
    root.mainloop()
=======

    def key_down(self, k):
        k = ' ' if k == 'space' else k.lower()
        if k in DIRS:
            self.pressed.add(k)
            if hasattr(self, 'pad'):
                self.pad.set_active(k, True)
            vx, vy, w = self.compute_move()
            self.send_move(vx, vy, w)
        elif k == ' ':
            if hasattr(self, 'pad'):
                self.pad.set_active('space', True)
            self.full_stop()

    def key_up(self, k):
        k = ' ' if k == 'space' else k.lower()
        if hasattr(self, 'pad'):
            self.pad.set_active(k, False)
        if k in DIRS:
            self.pressed.discard(k)
            if self.pressed:
                vx, vy, w = self.compute_move()
                self.send_move(vx, vy, w)
            else:
                self.send('stop')
                self.dir_lbl.configure(text='dir: â€”')

    def on_key_press(self, e):
        if isinstance(e.widget, (tk.Entry, ttk.Entry, ttk.Spinbox, tk.Text)):
            return
        self.key_down(e.char)

    def on_key_release(self, e):
        if isinstance(e.widget, (tk.Entry, ttk.Entry, ttk.Spinbox, tk.Text)):
            return
        self.key_up(e.char)

    def full_stop(self):
        self.pressed.clear()
        if hasattr(self, 'pad'):
            for k in ('z', 'q', 's', 'd', 'a', 'e', 'space'):
                self.pad.set_active(k, False)
        self.send('stop')
        self.dir_lbl.configure(text='dir: STOP')

    def build_video(self):
        t = self.tab_video
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        _raised = getattr(self, '_C', {}).get('raised', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        c0, b0 = self._card(main, 'CAMÃ‰RA DU TÃ‰LÃ‰PHONE (MJPEG â€” appli "IP Webcam" sur le tel)')
        c0.pack(fill='x', pady=6)
        row = tk.Frame(b0, bg=_raised); row.pack(fill='x', padx=6, pady=4)
        ttk.Label(row, text='URL:').pack(side='left')
        self.video_url = tk.StringVar(value='http://10.194.178.1:8080/video')
        ttk.Entry(row, textvariable=self.video_url, width=38).pack(side='left', padx=4)
        ttk.Button(row, text='â–¶ Start', command=self.video_start).pack(side='left', padx=4)
        ttk.Button(row, text='â–  Stop', command=self.video_stop).pack(side='left')
        ttk.Button(row, text='â‡ª Push (rÃ©ception :9090)', command=self.video_push).pack(side='left', padx=8)
        self.video_lbl = ttk.Label(b0, text='arrÃªtÃ©e â€” appli "IP Webcam" sur le tel, puis Start')
        self.video_lbl.pack(anchor='w', padx=6, pady=2)
        c1, b1 = self._card(main, 'FLUX EN DIRECT')
        c1.pack(fill='both', expand=True, pady=6)
        self.video_cv = tk.Canvas(b1, bg='black', highlightthickness=0)
        self.video_cv.pack(fill='both', expand=True, padx=6, pady=6)
        self._mj = None
        self._video_after = None
        self._vt = None

    def video_start(self):
        self.video_stop()
        url = self.video_url.get().strip()
        self._mj = MjpegReader(url, self.log)
        self._mj.start()
        self.video_lbl.configure(text='connexion Ã  %s â€¦' % url)
        self._video_tick()

    def video_stop(self):
        if self._mj is not None:
            self._mj.stop(); self._mj = None
        if self._video_after is not None:
            try: self.root.after_cancel(self._video_after)
            except Exception: pass
            self._video_after = None
        self.video_lbl.configure(text='arrÃªtÃ©e')

    def _video_tick(self):
        mj = self._mj
        if mj is None:
            return
        f = mj.latest()
        if f:
            try:
                import io as _io
                from PIL import Image, ImageTk
                img = Image.open(_io.BytesIO(f)); img.thumbnail((640, 480))
                self._vt = ImageTk.PhotoImage(img)
                self.video_cv.delete('all')
                self.video_cv.create_image(2, 2, anchor='nw', image=self._vt)
            except Exception as e:
                self.log('video decode: %s' % e)
        if mj.running:
            self.video_lbl.configure(text='â— en direct â€” %.1f fps' % mj.fps)
        else:
            self.video_lbl.configure(text='erreur: %s' % (mj.err or 'connexion perdue'))
        self._video_after = self.root.after(80, self._video_tick)

    def video_push(self):
        """Mode push : le tÃ©lÃ©phone envoie le flux vers ce PC (port 9090)."""
        self.video_stop()
        self._mj = PushReader(9090, self.log)
        self._mj.start()
        self.video_lbl.configure(text='push: Ã©coute sur :9090, en attente du tÃ©lÃ©phoneâ€¦')
        self._video_tick()

    # ================================================== onglet MOTEURS
    def build_motors(self):
        t = self.tab_mot
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)
        g = 'Ghost.TButton' if HAS_UI else 'TButton'

        c0, b0 = self._card(main, 'PUISSANCE & DURÃ‰E Dâ€™IMPULSION')
        c0.pack(fill='x', pady=(0, 10))
        ttk.Label(b0, text='Puissance PWM :').pack(side='left', padx=6)
        self.pow_var = tk.IntVar(value=300)
        self.pow_lbl = ttk.Label(b0, text='300', width=6, font=('Consolas', 10, 'bold'))

        def _on_pow(v):
            val = int(float(v))
            self.pow_var.set(val)
            self.pow_lbl.configure(text=str(val))

        sc_pow = ttk.Scale(b0, from_=-3600, to=3600, orient='horizontal', length=220, command=_on_pow)
        sc_pow.set(300)
        sc_pow.pack(side='left', padx=6)
        self.pow_lbl.pack(side='left')

        ttk.Label(b0, text='   DurÃ©e (s) :').pack(side='left', padx=(14, 0))
        self.dur_var = tk.DoubleVar(value=0.6)
        self.dur_lbl = ttk.Label(b0, text='0.6 s', width=6, font=('Consolas', 10, 'bold'))

        def _on_dur(v):
            val = round(float(v), 1)
            self.dur_var.set(val)
            self.dur_lbl.configure(text=f'{val:.1f} s')

        sc_dur = ttk.Scale(b0, from_=0.1, to=2.0, orient='horizontal', length=130, command=_on_dur)
        sc_dur.set(0.6)
        sc_dur.pack(side='left', padx=6)
        self.dur_lbl.pack(side='left')

        c1, b1 = self._card(main, 'TEST INDIVIDUEL DES CANAUX M1 â€“ M4 (Â±3600)')
        c1.pack(fill='x', pady=(0, 10))
        self.ch_vars = [tk.IntVar(value=0) for _ in range(4)]
        for i in range(4):
            f = ttk.LabelFrame(b1, text=' M%d ' % (i + 1))
            f.pack(side='left', expand=True, fill='x', padx=8, pady=6)
            sc = ttk.Scale(f, from_=3600, to=-3600, orient='vertical', length=150,
                           command=lambda v, idx=i: self.ch_vars[idx].set(int(float(v))))
            sc.set(0)
            sc.pack(pady=4)
            ttk.Label(f, textvariable=self.ch_vars[i], font=('Consolas', 10, 'bold')).pack()
            bf = ttk.Frame(f)
            bf.pack(pady=4)
            ttk.Button(bf, text='+', width=3, style=g,
                       command=lambda idx=i, s=sc: (self.ch_vars[idx].set(abs(self.ch_vars[idx].get()) or 400), s.set(self.ch_vars[idx].get()))).pack(side='left', padx=2)
            ttk.Button(bf, text='0', width=3, style=g,
                       command=lambda idx=i, s=sc: (self.ch_vars[idx].set(0), s.set(0))).pack(side='left', padx=2)
            ttk.Button(bf, text='-', width=3, style=g,
                       command=lambda idx=i, s=sc: (self.ch_vars[idx].set(-abs(self.ch_vars[idx].get()) or -400), s.set(self.ch_vars[idx].get()))).pack(side='left', padx=2)

        c2, b2 = self._card(main, 'EXÃ‰CUTION & PRESETS DIRECTIONNELS')
        c2.pack(fill='x', pady=(0, 8))
        if HAS_UI:
            WDG.RoundButton(b2, text='â–¶ Envoyer impulsion', kind='accent', command=self.pulse).pack(side='left', padx=6, pady=6)
            WDG.RoundButton(b2, text='â–  STOP', kind='danger', command=self.stop_mot).pack(side='left', padx=6)
            WDG.RoundButton(b2, text='RÃ©initialiser Ã  0', kind='ghost',
                            command=lambda: [v.set(0) for v in self.ch_vars]).pack(side='left', padx=6)
        else:
            ttk.Button(b2, text='Envoyer impulsion', command=self.pulse).pack(side='left', padx=6, pady=6)
            ttk.Button(b2, text='STOP', command=self.stop_mot).pack(side='left', padx=6)
            ttk.Button(b2, text='Tout Ã  0', command=lambda: [v.set(0) for v in self.ch_vars]).pack(side='left', padx=6)

        row_m = ttk.Frame(b2)
        row_m.pack(fill='x', pady=(6, 4))
        for label, mv in [('â–² Avancer', (100, 0, 0)), ('â–¼ Reculer', (-100, 0, 0)),
                          ('â—€ Gauche', (0, -100, 0)), ('â–¶ Droite', (0, 100, 0)),
                          ('âŸ² Rot. G', (0, 0, -100)), ('âŸ³ Rot. D', (0, 0, 100))]:
            if HAS_UI:
                WDG.RoundButton(row_m, text=label, kind='panel',
                                command=lambda m=mv: self.preset_move(m)).pack(side='left', padx=4)
            else:
                ttk.Button(row_m, text=label, command=lambda m=mv: self.preset_move(m)).pack(side='left', padx=4)

        ttk.Label(main, text='SÃ©curitÃ© : chaque essai = impulsion de la durÃ©e rÃ©glÃ©e puis arrÃªt auto (dead-man firmware 3 s).',
                  foreground=C.get('muted', '#666')).pack(pady=4)

    def pulse(self):
        v = [x.get() for x in self.ch_vars]
        self.send('mot %d %d %d %d' % tuple(v))
        d = max(0.1, self.dur_var.get())
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(d * 1000), self.stop_mot)

    def stop_mot(self):
        self.send('stop')

    def preset_move(self, mv):
        vx, vy, w = mv
        p = max(1, abs(self.pow_var.get())) // 36 or 1
        self.send_move(vx * p // 100 or vx, vy * p // 100 or vy, w * p // 100 or w)
        d = max(0.1, self.dur_var.get())
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(d * 1000), self.stop_mot)

    # ================================================== onglet CAPTEURS
    def build_sensors(self):
        t = self.tab_sens
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)
        big = THEME.FONT_BIG if HAS_UI else 'TkDefaultFont'

        c0, b0 = self._card(main, 'VALEURS CAPTEURS EN DIRECT')
        c0.pack(fill='x', pady=(0, 10))
        self.imu_lbl = ttk.Label(b0, text='imu: â€”', font=big)
        self.imu_lbl.pack(side='left', padx=12, pady=6)
        self.bat2_lbl = ttk.Label(b0, text='bat: â€”', font=big)
        self.bat2_lbl.pack(side='left', padx=12)
        self.diag_lbl = ttk.Label(b0, text='diag: â€”', font=big)
        self.diag_lbl.pack(side='left', padx=12)

        c1, b1 = self._card(main, 'SONDES & DIAGNOSTICS')
        c1.pack(fill='x', pady=(0, 10))
        row1 = ttk.Frame(b1)
        row1.pack(fill='x', pady=3)
        row2 = ttk.Frame(b1)
        row2.pack(fill='x', pady=3)
        cmds1 = [('ðŸ“ IMU', 'imu'), ('â—Œ Calib Bias (10s)', 'bias'),
                 ('ðŸ”‹ Batterie', 'bat'), ('ðŸ©º Diag', 'diag'), ('ðŸ“Š Status', 'status')]
        cmds2 = [('ðŸ“ Pinscan', 'pinscan'), ('ðŸ”Œ I2C Scan', 'i2csc'), ('ðŸ§­ OdomÃ©trie', 'odo'),
                 ('âž¡ Go 1m', 'go 1'), ('âŸ³ Turn 90Â°', 'turn 90')]
        for row, cmds in ((row1, cmds1), (row2, cmds2)):
            for txt, cmd in cmds:
                if HAS_UI:
                    WDG.RoundButton(row, text=txt, kind='panel', padx=10, pady=4,
                                    command=lambda cc=cmd: self.send(cc)).pack(side='left', padx=4)
                else:
                    ttk.Button(row, text=txt, command=lambda cc=cmd: self.send(cc)).pack(side='left', padx=4)

    # ================================================== onglet CONSOLE
    def build_console(self):
        t = self.tab_cli
        C = getattr(self, '_C', {})
        _bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg)
        main.pack(fill='both', expand=True, padx=14, pady=14)

        # Raccourcis commandes frequentes
        chips = tk.Frame(main, bg=_bg)
        chips.pack(fill='x', pady=(0, 8))
        ttk.Label(chips, text='Commandes rapides :', background=_bg,
                  foreground=C.get('muted', '#888')).pack(side='left', padx=(0, 8))
        for qcmd in ('help', 'status', 'diag', 'odo', 'odo reset', 'wifi list', 'get'):
            if HAS_UI:
                WDG.RoundButton(chips, text=qcmd, kind='panel', padx=9, pady=2,
                                command=lambda c=qcmd: self.send(c)).pack(side='left', padx=3)
            else:
                ttk.Button(chips, text=qcmd, command=lambda c=qcmd: self.send(c)).pack(side='left', padx=3)

        bar = tk.Frame(main, bg=_bg)
        bar.pack(fill='x', pady=(0, 8))
        self.cli_var = tk.StringVar()
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
