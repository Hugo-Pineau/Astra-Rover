#!/usr/bin/env python3
# rover_app.py — APPLICATION UNIQUE du rover (Pico W, TCP 4242).
# Onglets :
#   Conduite : ZQSD + A/E hold-to-move (clavier ou boutons), vitesse 15..40 %, STOP
#   Moteurs  : test individuel M1..M4 (mot m1..m4), impulsion duree reglee, presets
#   Carte    : trajectoire (commandes pose/map/map_reset) tracee sur canvas
#   Capteurs : imu, dist (ultrason), bat, diag, scan servo, pinscan, i2csc
#   Console  : envoi libre de commandes + log de tout le trafic
# Usage : py -3.12 C:\temp\rover_app.py [IP]
import socket, sys, threading, time, queue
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

# Shell façon VS Code/Linear (TopBar + Sidebar + StatusBar + Card arrondies)
try:
    import rover_ui_layout as LAY
    HAS_LAYOUT = True
except Exception:
    LAY = None
    HAS_LAYOUT = False
IP = sys.argv[1] if len(sys.argv) > 1 else '10.194.178.52'
PORT = 4242
# move vx vy w : vx=avant, vy>0 = DROITE physique (firmware inverse vy), w=rotation.
# Touches type jeu video (hold-to-move). Convention carte : x=avant, y=GAUCHE (donc droite = -y).
DIRS = {'z': (100, 0, 0), 's': (-100, 0, 0), 'q': (0, -100, 0),
        'd': (0, 100, 0), 'a': (0, 0, -100), 'e': (0, 0, 100)}
# ---------------------------------------------------------------- reseau
class Rover:
    """Connexion TCP + thread lecteur. Partagee par tous les onglets."""
    def __init__(self, ip, log, port=PORT):
        self.log = log
        self.port = port
        self.s = socket.create_connection((ip, port), timeout=5)
        self.s.settimeout(0.05)
        self.buf = b''
        self.q = queue.Queue()
        self.alive = True
        threading.Thread(target=self._reader, daemon=True).start()
        self.banner = self.line(3)
        # Auth ROVER_TOKEN (nouveaux firmwares) : on envoie le token SANS le logger.
        # Les vieux firmwares repondent "err unknown" -> on continue sans auth.
        token = os.environ.get('ROVER_TOKEN', 'ASTRA-CHANGE-ME-7f3d9a2c')
        self.auth_ok = False
        try:
            self.s.sendall(('auth ' + token + '\n').encode())
            rep = self.line(1.0)
            self.auth_ok = (rep == 'ok auth')
        except OSError:
            pass
    def _reader(self):
        while self.alive:
            try:
                d = self.s.recv(4096)
                if not d:
                    self.alive = False; self.q.put(('__closed__', '')); break
                self.buf += d
                while b'\n' in self.buf:
                    l, self.buf = self.buf.split(b'\n', 1)
                    self.q.put(('line', l.decode(errors='replace').strip()))
            except socket.timeout:
                pass
            except OSError:
                self.alive = False; self.q.put(('__closed__', '')); break
    def line(self, t=3.0):
        end = time.time() + t
        while time.time() < end:
            try:
                k, v = self.q.get(timeout=0.05)
                if k == 'line':
                    return v
                if k == '__closed__':
                    return None
            except queue.Empty:
                pass
        return None
    def lines(self, t=3.0):
        """Toutes les lignes reçues pendant t secondes."""
        out = []
        end = time.time() + t
        while time.time() < end:
            try:
                k, v = self.q.get(timeout=0.05)
                if k == 'line':
                    out.append(v)
                elif k == '__closed__':
                    break
            except queue.Empty:
                pass
        return out
    def send(self, c):
        try:
            self.s.sendall((c + '\n').encode())
            self.log('>> ' + c)
            return True
        except OSError:
            self.alive = False
            return False
    def close(self):
        self.alive = False
        try: self.s.close()
        except Exception: pass
# ---------------------------------------------------------------- carte PC
# Toute l'integration de position est faite ICI (PC) a partir des donnees
# brutes envoyees par le rover : lignes "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz"
# (c* = consignes moteurs envoyees, imu en LSB brut ±8g -> 4096 LSB/g).
import math
from collections import deque
MOT_MAX = 3600.0
VMAX = 1.45   # m/s a PWM plein (mesure live 28/11 : move 20 @ speed 20 -> ~0.058 m/s a 4 %)
WMAX = 6.9    # rad/s a PWM plein (mesure live 28/11 : w=100 @ speed 30 -> gz ~ -118 dps a 30 %)
# calibration (rover_calib.json a cote de ce script, genere par calib_straight.py)
import json, os
CALIB_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rover_calib.json')
def _load_calib():
    try:
        with open(CALIB_PATH) as f:
            return json.load(f)
    except Exception:
        return {}
_CALIB = _load_calib()
if 'vmax' in _CALIB: VMAX = float(_CALIB['vmax'])
if 'wmax' in _CALIB: WMAX = float(_CALIB['wmax'])
# ---- Démos mécenum (cf. demo_rover.py / demo_spirale.py) : étapes (durée_s, vx, vy, w) ----
DEMO_CHOREO = [
    (0.4, 0, 0, 0), (1.5, 60, 0, 0), (1.5, 0, 80, 0), (1.5, 0, -80, 0),
    (1.5, -60, 0, 0), (1.2, 0, 0, 100), (1.2, 0, 0, -100),
    (2.0, 0, 70, 35), (2.0, 80, 0, 40), (1.2, 70, 70, 0),
    (1.0, 80, 0, 0), (1.0, 0, 80, 0), (1.0, -80, 0, 0), (1.0, 0, -80, 0),
    (0.5, 0, 0, 100), (0.5, 0, 100, 0), (0.5, 0, 0, -100), (0.5, 0, -100, 0),
    (0.3, 0, 0, 0),
]
DEMOS = {
    'Choréo complète':   ('seq', DEMO_CHOREO),
    'Carré 4x1 s':       ('seq', [(1.0, 80, 0, 0), (1.0, 0, 80, 0), (1.0, -80, 0, 0), (1.0, 0, -80, 0), (0.3, 0, 0, 0)]),
    'Strafe G/D':        ('seq', [(1.5, 0, 80, 0), (1.5, 0, -80, 0), (0.3, 0, 0, 0)]),
    'Toupie +/-360':     ('seq', [(1.2, 0, 0, 100), (1.2, 0, 0, -100), (0.3, 0, 0, 0)]),
    'Orbite (cercle)':   ('seq', [(2.0, 0, 70, 35), (0.3, 0, 0, 0)]),
    'Drift (courbe)':    ('seq', [(2.0, 80, 0, 40), (0.3, 0, 0, 0)]),
    'Diagonale 45':      ('seq', [(1.2, 70, 70, 0), (0.3, 0, 0, 0)]),
    'Spirale 12 s':      ('spirale', 12.0, 45, 25, 90, False),
    'Spirale rentrante': ('spirale', 12.0, 45, 25, 90, True),
}
DRIFT_DPS = float(_CALIB.get('drift_dps', 0.0))
DRIFT_DPS_BACK = float(_CALIB.get('drift_dps_back', -DRIFT_DPS))  # derive en recul (signe inverse par defaut)   # derive gyro (dps) en marche avant
ROT_DPS = {int(k): float(v) for k, v in _CALIB.get('rot_dps', {}).items()}  # taux rotation mesures
GZ_SCALE = float(_CALIB.get('gz_scale', 1.0))   # facteur d'echelle gyro (calib 360 reel)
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
        self.vx = self.vy = 0.0         # vitesse monde estimee (integration accel)
        self.slip = 1.0
        self.traj = deque(maxlen=512)   # ring buffer de points (x, y)
        self._last_t = None
        self._last_seq = None           # dernier seq recu (anti-doublon / retard)
        self.gz_bias = 0.0              # biais gyro Z calibre au repos (LSB)
        self.gz_sigma = 1.0             # ecart-type gyro au repos (LSB)
        self._gz_cal = []               # echantillons de calibration au repos
        self.gz_calibrated = False      # cap gyro actif SEULEMENT apres calibration
        self.th_gyro = 0.0              # cap integre du gyro (biais corrige, mediane-3)
        self._gz_med = deque(maxlen=3)  # mediane-3 anti-pics I2C
        self.use_gyro = bool(_CALIB.get('gyro_heading', True))  # cap gyro, sinon table rot_dps
        self.vbat_nom = float(_CALIB.get('vbat_nom', 7.4))
        self.vbat_comp = bool(_CALIB.get('vbat_comp', True))    # compensation batterie
        self.vbat = None                # derniere tension recue (V)
        self.temp = None                # dernier temp_raw MPU-6050 recu
        self.diag = {'n': 0, 'bad_dt': 0, 'dup': 0, 'zupt': 0, 'gyro_lost': 0}
        self._zupt_cnt = 0
        self._stop_since = None         # t_us du debut de l'arret courant (settle anti-rampe)
        self._prev_vcmd = 0.0
        self._stall_t = 0.0
        self._was_stopped = True
    def feed_line(self, l, speed_pct=None):
        """Parse une ligne 'tl ...' et integre la pose. Retourne True si ok.
        Ancien format (12 champs) : tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz
        Nouveau format (15 champs) : ... gz <seq> <vbat> <temp_raw>  (ajouts en fin,
        retro-compatible : l'ancien parser ne lit que les 12 premiers)."""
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
        """Taux de rotation commande (rad/s) via la table rot_dps (fallback consigne)."""
        if speed_pct:
            # w_cmd = w_ch / (36 * speed/100) ; om = rot_rate_dps(speed) * w_cmd/100
            w_cmd = w * 100.0 / (36.0 * speed_pct) if speed_pct > 0 else 0.0
            return math.radians(rot_rate_dps(speed_pct)) * w_cmd / 100.0
        return w / MOT_MAX * WMAX
    def feed(self, t_us, c, imu, speed_pct=None, seq=None, vbat=None, temp=None):
        self.diag['n'] += 1
        if vbat is not None:
            self.vbat = vbat
        if temp is not None:
            self.temp = temp
        # --- anti-doublon / trame en retard : seq doit croitre ---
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
        # --- dt wrap-safe (arithmetique modulaire 32 bits) + bornes ---
        raw_dt = ((t_us - self._last_t) & 0xFFFFFFFF) / 1e6
        if raw_dt < 0.001:
            self.diag['dup'] += 1     # meme timestamp : on ignore sans casser la chaine
            return
        if raw_dt > 0.5:
            self.diag['bad_dt'] += 1  # trou TCP > 0.5 s : on gele le segment (pas d'integration)
            self._last_t = t_us
            return
        dt = raw_dt
        self._last_t = t_us
        # cinematique inverse (base Yahboom, negatif = avant)
        vx = -(c[0] + c[1] + c[2] + c[3]) / 4.0
        vy = (-c[0] + c[1] + c[2] - c[3]) / 4.0   # vy_ch = -vy_cmd
        w  = (-c[0] - c[1] + c[2] + c[3]) / 4.0
        vcmd = abs(vx / MOT_MAX * VMAX) + abs(vy / MOT_MAX * VMAX)
        cmd_all = vcmd + abs(w / MOT_MAX * WMAX)   # toute consigne (translation + rotation)
        stopped = cmd_all < 0.05
        # --- gyro Z : mediane-3 anti-pics I2C, biais, ZARU ---
        gz_corr = None
        amag = None
        anorm = None
        if imu is not None:
            ax = imu[0] / 4096.0 * 9.81
            ay = imu[1] / 4096.0 * 9.81
            az_g = imu[2] / 4096.0 * 9.81
            amag = math.hypot(ax, ay)
            anorm = math.hypot(ax, ay, az_g)   # norme totale : insensible a l'inclinaison
            self._gz_med.append(imu[5])
            gz_m = sorted(self._gz_med)[len(self._gz_med) // 2]
            if abs(gz_m) < 32000:      # sinon capteur sature (rail a 32767 = 250 dps)
                gz_corr = gz_m - self.gz_bias
            else:
                self.diag['gyro_lost'] += 1
        # --- calibration du biais au repos + ZARU ---
        # 3 conditions (sinon faux positif pendant la rampe descendante des moteurs,
        # consigne=0 mais roues encore lancees) : consigne nulle + IMU calme (amag, az~g)
        # + settle > 0.5 s ; le ZARU exige en plus le gyro calme (|gz_corrige| < 3 sigma).
        if stopped and imu is not None and anorm is not None and abs(anorm - 9.81) < 0.6:
            if self._stop_since is None:
                self._stop_since = t_us
            settle = ((t_us - self._stop_since) & 0xFFFFFFFF) / 1e6
            if settle > 0.5:
                self._zupt_cnt += 1
                if not self.gz_calibrated:
                    self._gz_cal.append(imu[5])
                    if len(self._gz_cal) >= 40:  # ~2 s a 20 Hz -> biais = moyenne
                        n = len(self._gz_cal)
                        self.gz_bias = sum(self._gz_cal) / n
                        self.gz_sigma = math.sqrt(sum((v - self.gz_bias) ** 2 for v in self._gz_cal) / n) or 1.0
                        self.gz_calibrated = True
                        self.th_gyro = self.th   # re-ancre le cap gyro (il cumulait le biais brut)
                elif self._zupt_cnt >= 3 and gz_corr is not None \
                        and abs(gz_corr) < max(3.0 * self.gz_sigma, 30.0):
                    self.gz_bias += 0.02 * (gz_m - self.gz_bias)   # EMA lente
                    self.diag['zupt'] += 1
        else:
            self._stop_since = None
            self._zupt_cnt = 0
        # --- cap : gyro (biais corrige, APRES calibration) sinon table rot_dps (fallback) ---
        # w>0 = virage a DROITE = horaire = th diminue (convention CCW+) ; idem gz>0
        th_old = self.th
        if self.use_gyro and self.gz_calibrated and gz_corr is not None:
            dth = math.radians(gz_corr / 131.0) * dt
            self.th_gyro -= dth
            self.th -= dth
        else:
            self.th -= self._om_cmd(w, speed_pct) * dt
        self.th = math.atan2(math.sin(self.th), math.cos(self.th))
        # --- distance : consigne moteur x VMAX x slip x compensation batterie ---
        V_DEAD = 0.03   # m/s : deadband moteur (en dessous, le rover ne bouge pas)
        k_bat = 1.0
        if vbat is not None and vbat > 0 and self.vbat_comp:
            k_bat = max(0.75, min(1.05, vbat / self.vbat_nom))
        if stopped:
            v = u = 0.0                      # ZUPT : a l'arret, aucune distance
            self._was_stopped = True
            self.slip = 1.0
            self._stall_t = 0.0
        else:
            v = vx / MOT_MAX * VMAX * self.slip * k_bat
            u = vy / MOT_MAX * VMAX * self.slip * k_bat
            if abs(v) < V_DEAD: v = 0.0      # deadband moteur
            if abs(u) < V_DEAD: u = 0.0
            # --- amortissement patinage / blocage ---
            if amag is not None:
                accel_cmd = abs(vcmd - self._prev_vcmd) / dt if dt > 0 else 0.0
                if self._was_stopped and cmd_all > 0.3 and amag < 0.3:
                    # demarrage depuis l'arret, consigne forte, IMU ne bouge pas :
                    # 0.3 = patinage, 0.0 si ca persiste > 0.5 s = bloque contre un mur
                    self._stall_t += dt
                    self.slip = 0.0 if self._stall_t > 0.5 else 0.3
                elif accel_cmd > 0.3 and amag < 0.6:
                    self.slip = 0.3          # patinage au demarrage
                    self._stall_t = 0.0
                else:
                    self.slip = 1.0           # croisiere normale
                    self._stall_t = 0.0
                if amag > 0.3:
                    self._was_stopped = False
            else:
                self.slip = 1.0
        # integration midpoint (2e ordre) avec le cap au milieu du pas
        th_mid = th_old - 0.5 * (th_old - self.th)
        self.x += (v * math.cos(th_mid) - u * math.sin(th_mid)) * dt
        self.y += (v * math.sin(th_mid) + u * math.cos(th_mid)) * dt
        self._prev_vcmd = vcmd
        # enregistre un point tous les 2 cm
        if not self.traj or math.hypot(self.x - self.traj[-1][0], self.y - self.traj[-1][1]) > 0.02:
            self.traj.append((self.x, self.y))
    def pose_line(self):
        g = ('gyro(biais %.0f LSB)' % self.gz_bias) if (self.use_gyro and self.gz_calibrated) else 'consigne'
        return 'pose x=%.3f y=%.3f th=%.3f slip=%.2f cap=%s (PC)' % (self.x, self.y, self.th, self.slip, g)
# ---------------------------------------------------------------- carte manuelle
MAP_SIZE = 10.0          # carte fixe 10 m x 10 m, origine au centre : x,y in [-5, 5]
STOP_D = 0.25            # m : mur/obstacle a moins de 25 cm -> translation bloquee
SLOW_D = 0.60            # m : entre 25 et 60 cm -> ralentissement lineaire
def _dist_point_seg(px, py, a, b):
    ax, ay = a; bx, by = b
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy
    if L2 == 0:
        return math.hypot(px - ax, py - ay), ax, ay
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / L2))
    qx, qy = ax + t * dx, ay + t * dy
    return math.hypot(px - qx, py - qy), qx, qy
class MapModel:
    """Murs (segments) + obstacles (cercles) ajoutes manuellement sur la carte."""
    def __init__(self):
        self.walls = []        # [((x1,y1),(x2,y2))]
        self.obstacles = []    # [(x, y, r)]
    def add_wall(self, p1, p2):
        self.walls.append((p1, p2))
    def add_obstacle(self, x, y, r=0.10):
        self.obstacles.append((x, y, r))
    def clear(self):
        self.walls.clear(); self.obstacles.clear()
    def elements(self):
        return bool(self.walls or self.obstacles)
    def nearest(self, x, y):
        """(distance, ex, ey) vers l'element le plus proche, ou (None,None,None)."""
        best = None
        for a, b in self.walls:
            d, qx, qy = _dist_point_seg(x, y, a, b)
            if best is None or d < best[0]:
                best = (d, qx, qy)
        for ox, oy, r in self.obstacles:
            d = max(0.0, math.hypot(x - ox, y - oy) - r)
            if best is None or d < best[0]:
                best = (d, ox, oy)
        return best if best else (None, None, None)
    def remove_near(self, x, y, tol=0.15):
        for i, (a, b) in enumerate(self.walls):
            d, _, _ = _dist_point_seg(x, y, a, b)
            if d < tol:
                del self.walls[i]; return True
        for i, (ox, oy, r) in enumerate(self.obstacles):
            if math.hypot(x - ox, y - oy) < tol + r:
                del self.obstacles[i]; return True
        return False
def collect_scan(r, t=30.0):
    """Lance scan_start, collecte 'pt angle cm' jusqu'a scan_end."""
    r.send('scan_start')
    pts = []
    end = time.time() + t
    while time.time() < end:
        l = r.line(0.5)
        if l is None:
            continue
        if l == 'scan_end':
            break
        if l.startswith('pt '):
            try:
                _, a, d = l.split()
                pts.append((float(a), float(d)))
            except ValueError:
                pass
    return pts
# ---------------------------------------------------------------- detecteur de choc
G_ACC = 9.81
LSB_ACC = 4096.0     # ±8g
LSB_GYR = 131.0      # ±250 dps
DT_TL = 0.05         # trame tl toutes les 50 ms
class CollisionDetector:
    """Detection de collision par l'accelerometre/gyro (voir diagnostic Actif 3/4) :
    mediane-3 + EMA, biais calibres au repos, gravite estimee (EMA lente),
    features amag / jerk / dot(unitaire) / |gz|, seuils adaptatifs a la consigne,
    confirmation 2 trames dans 3, masque 0.5 s apres changement de consigne,
    periode refractaire 2 s."""
    def __init__(self):
        self.bias_a = [0.0, 0.0, 0.0]
        self.bias_g = [0.0, 0.0, 0.0]
        self.calibrated = False
        self.g_est = [0.0, 0.0, LSB_ACC]   # vecteur gravite estime (LSB)
        self.med = [deque(maxlen=3) for _ in range(3)]
        self.a_f = [0.0, 0.0, 0.0]         # EMA accel (LSB)
        self.g_f = [0.0, 0.0, 0.0]         # EMA gyro (LSB)
        self._prev_alin = None
        self.hist = deque(maxlen=3)
        self.last_move = (0.0, 0.0, 0.0)
        self.mask_until = 0.0
        self.cooldown_until = 0.0
        self._cal_frames = []
    def calibrate_step(self, a, g):
        """Accumule des trames au repos (consigne nulle) pour calibrer les biais."""
        if self.calibrated:
            return
        self._cal_frames.append((a, g))
        if len(self._cal_frames) >= 40:   # ~2 s a 20 Hz
            n = len(self._cal_frames)
            ma = [sum(f[0][i] for f in self._cal_frames) / n for i in range(3)]
            mg = [sum(f[1][i] for f in self._cal_frames) / n for i in range(3)]
            axg = max(range(3), key=lambda i: abs(ma[i]))
            self.bias_a = ma[:]
            self.bias_a[axg] -= (LSB_ACC if ma[axg] > 0 else -LSB_ACC)
            self.bias_g = mg[:]
            self.g_est = [ma[i] - self.bias_a[i] for i in range(3)]
            # initialise les filtres avec les moyennes calibrees (sinon la gravite
            # apparait comme un faux choc pendant la convergence de l'EMA)
            self.a_f = ma[:]
            self.g_f = mg[:]
            for i in range(3):
                self.med[i].clear()
                for _ in range(3):
                    self.med[i].append(ma[i] - self.bias_a[i])
            self._prev_alin = [0.0, 0.0, 0.0]
            self.calibrated = True
    def on_move(self, vx, vy, w, now):
        prev = self.last_move
        self.last_move = (vx, vy, w)
        # masque 0.5 s apres tout changement de consigne > 10 %
        if math.dist((vx, vy, w), prev) > 0.10 * max(1.0, abs(vx), abs(vy), abs(w)):
            self.mask_until = now + 0.5
    def check(self, t_us, c, ax, ay, az, gx, gy, gz):
        """Retourne True si collision confirmee. c = consignes moteurs (4)."""
        now = t_us / 1e6
        a = [ax, ay, az]
        g = [gx, gy, gz]
        if not self.calibrated:
            if not any(self.last_move):
                self.calibrate_step(a, g)
            return False
        a = [a[i] - self.bias_a[i] for i in range(3)]
        g = [g[i] - self.bias_g[i] for i in range(3)]
        a_med = [0.0, 0.0, 0.0]
        for i in range(3):
            self.g_est[i] += 0.02 * (a[i] + self.bias_a[i] - self.g_est[i])  # EMA lente sur a brut
            self.med[i].append(a[i])
            a_med[i] = sorted(self.med[i])[len(self.med[i]) // 2]   # mediane 3
            self.a_f[i] += 0.25 * (a_med[i] - self.a_f[i])         # EMA alpha=0.25
            self.g_f[i] += 0.25 * (g[i] - self.g_f[i])
        # amag/jerk sur le signal MEDIAN (peu lisse, garde le front du choc) ;
        # a_lin (EMA) sert uniquement au dot
        a_lin_med = [a_med[i] - (self.g_est[i] - self.bias_a[i]) for i in range(3)]
        amag = math.sqrt(sum(x * x for x in a_lin_med)) / LSB_ACC * G_ACC   # m/s^2
        a_lin = [self.a_f[i] - (self.g_est[i] - self.bias_a[i]) for i in range(3)]
        gz_abs = abs(self.g_f[2]) / LSB_GYR                            # dps
        if self._prev_alin is not None:
            jerk = math.sqrt(sum(((a_lin_med[i] - self._prev_alin[i]) / LSB_ACC * G_ACC) ** 2
                                 for i in range(3))) / DT_TL            # m/s^3
        else:
            jerk = 0.0
        self._prev_alin = a_lin_med
        # consigne normalisee unitaire (repere corps) pour le dot
        vx, vy, w = self.last_move
        vnorm = math.hypot(vx, vy)
        dot = 0.0
        if vnorm > 1e-6:
            dot = ((a_lin[0] * vx + a_lin[1] * vy) / LSB_ACC * G_ACC) / vnorm  # m/s^2
        # seuils adaptatifs a la consigne
        cmean = sum(abs(x) for x in c) / 4.0
        A_TH = 5.0 + 0.004 * cmean          # m/s^2
        J_TH, D_TH, G_TH = 25.0, -3.0, 50.0
        trigger = ((jerk > J_TH and amag > A_TH)
                   or (dot < D_TH and amag > A_TH)
                   or (gz_abs > G_TH and amag > 0.5 * A_TH))
        self.hist.append(trigger)
        confirmed = sum(self.hist) >= 2
        if now < self.cooldown_until or now < self.mask_until:
            return False
        if confirmed:
            self.cooldown_until = now + 2.0
            self.hist.clear()
            return True
        return False
# ---------------------------------------------------------------- appli
class App:
    def __init__(self, root):
        self.root = root
        root.title('Rover Astra — tableau de bord')
        root.geometry('1200x800+40+40')
        if HAS_UI:
            THEME.apply_theme(root)
            self._C = THEME.COLORS
        else:
            self._C = {}
        root.configure(bg=self._C.get('bg', '#ffffff'))
        self.r = None
        self.pressed = set()
        self.pulse_timer = None
        self.mapper = Mapper()   # carte calculee cote PC depuis les "tl"
        self.last_move = (0, 0, 0)   # derniere consigne envoyee (recul collision)
        self._avoiding = False       # recul anti-collision en cours
        self.det = CollisionDetector()
        self.path = []            # waypoints [(x, y)] en metres (monde)
        self.path_idx = 0
        self.path_active = False
        self._gyro_th = 0.0          # cap gyro integre (arret des pivots, court terme)
        self._last_tl_t = None
        self._move_since = 0.0       # debut du mouvement courant (anti-faux-positif)
        self.map_model = MapModel()   # murs/obstacles manuels (securite cote PC)
        self.tool = 'view'            # outil carte : view | wall | obstacle | erase
        self.wall_start = None        # 1er clic d'un mur en cours
        self.map_size = 10.0          # taille de la carte en metres (2..20)
        self.btn = {}                 # compat: boutons du pave (rempli par build_drive)
        self.page = 'map'
        self._send_lock = threading.Lock()
        self.demo_stop = threading.Event()
        self.demo_thread = None
        self.demo_lbl = None
        self.demo_btns = {}             # page courante du shell (sidebar)
        self.nb = None                # compat : plus de Notebook avec le shell
        self._build_shell(root)
        self.build_map()
        self.build_drive()
        self.tab_mot.pack(fill='both', expand=True)
        self.build_motors()
        self.build_sensors()
        self.build_demos()
        self.tab_cli.pack(fill='both', expand=True)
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
        col = {'ok': C.get('ok', '#3ddc84'), 'err': C.get('err', '#ff5c6c'),
               'off': C.get('muted', '#8b98a9')}.get(state, C.get('muted', '#8b98a9'))
        led.itemconfigure(self._led_oval, fill=col)

    def show_page(self, key):
        """Affiche la page `key` du shell (appele par la Sidebar)."""
        self.page = key
        p = getattr(self, '_pages', {}).get(key)
        if p is not None:
            p.tkraise()

    def _page_is_map(self):
        if HAS_LAYOUT:
            return getattr(self, 'page', 'map') == 'map'
        try:
            return self.nb.index('current') == self.nb.index(self.tab_map)
        except Exception:
            return True

    def _build_shell(self, root):
        """Coque facon VS Code/Linear : TopBar + Sidebar + pages empilees + StatusBar.
        Fallback : ancien Notebook 3 onglets + barre de statut en haut."""
        if HAS_LAYOUT:
            C = dict(LAY.DEFAULT_COLORS)
            if HAS_UI:
                C.update(THEME.COLORS)
            self._C = C
            root.configure(bg=C['bg'])
            if HAS_UI:
                # widgets ttk par defaut couleur "card" (raised) pour fondre dans les cards
                st = ttk.Style(root)
                st.configure('TFrame', background=C['raised'])
                st.configure('TLabel', background=C['raised'], foreground=C['text'])
                for _s in ('ok', 'warn', 'err', 'off'):
                    st.configure('Status.' + _s + '.TLabel', background=C['sidebar'])
            # les cards LAY utilisent raised comme fond (contraste sur la page bg)
            C_card = dict(C)
            C_card['panel'] = C['raised']
            self._CARD = C_card
            # --- barre du haut : titre + IP + connexion + jauge batterie
            self.top = LAY.TopBar(root, title='Rover Astra', colors=C, height=52)
            self.top.pack(fill='x')
            ttk.Label(self.top.right, text='IP:').pack(side='left', padx=(0, 3))
            self.ip_var = tk.StringVar(value=IP)
            ttk.Entry(self.top.right, textvariable=self.ip_var, width=12).pack(side='left', padx=3)
            if HAS_UI:
                # LED de connexion (gris=off, vert=auth OK, rouge=perdue)
                self.conn_led = tk.Canvas(self.top.right, width=14, height=14,
                                          bg=C.get('sidebar', '#0a0e14'), highlightthickness=0)
                self._led_oval = self.conn_led.create_oval(2, 2, 12, 12, fill=C.get('muted', '#8b98a9'), outline='')
                self.conn_led.pack(side='left', padx=(0, 6))
                self.btn_connect = WDG.RoundButton(self.top.right, text='● Connecter', kind='accent',
                                                   command=self.connect)
                self.btn_connect.pack(side='left', padx=3)
                self.btn_disconnect = WDG.RoundButton(self.top.right, text='○ Déconnecter', kind='ghost',
                                                      command=self.disconnect)
                self.btn_disconnect.pack(side='left', padx=3)
                self.bat_gauge = WDG.BatteryGauge(self.top.right, width=96, height=32)
                self.bat_gauge.pack(side='left', padx=10)
                # STOP geant rouge, fixe, visible sur toutes les pages (ESPACe = idem)
                self.btn_stop = WDG.RoundButton(self.top.right, text='■ STOP', kind='danger',
                                                command=self.full_stop, font=('Segoe UI', 11, 'bold'))
                self.btn_stop.pack(side='left', padx=10)
            else:
                ttk.Button(self.top.right, text='Connecter', command=self.connect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='Deconnecter', command=self.disconnect).pack(side='left', padx=4)
                ttk.Button(self.top.right, text='■ STOP', command=self.full_stop).pack(side='left', padx=10)
                self.bat_gauge = None
                self.conn_led = None
            # --- corps : sidebar verticale + zone de pages empilees
            body = tk.Frame(root, bg=C['bg'])
            body.pack(fill='both', expand=True)
            self.sidebar = LAY.Sidebar(body,
                                       items=[('🗺', 'Carte', 'map'),
                                              ('🎮', 'Conduite', 'drive'),
                                              ('🔧', 'Capteurs', 'sens'), ('▶', 'Démos', 'demos')],
                                       on_select=self.show_page, colors=C)
            self.sidebar.pack(side='left', fill='y')
            main = tk.Frame(body, bg=C['bg'])
            main.pack(side='left', fill='both', expand=True)
            self.tab_map = tk.Frame(main, bg=C['bg'])
            self.tab_drive = tk.Frame(main, bg=C['bg'])
            self.tab_sens = tk.Frame(main, bg=C['bg'])
            self.tab_demos = tk.Frame(main, bg=C['bg'])
            self.tab_mot = ttk.Frame(self.tab_drive)
            self.tab_cli = ttk.Frame(self.tab_sens)
            self._pages = {'map': self.tab_map, 'drive': self.tab_drive, 'sens': self.tab_sens, 'demos': self.tab_demos}
            for p in self._pages.values():
                p.place(relx=0, rely=0, relwidth=1, relheight=1)
            self.show_page('map')
            # --- barre de statut en bas (facon VS Code)
            self.status = LAY.StatusBar(root, colors=C, height=30)
            self.status.pack(fill='x', side='bottom')
            self.conn_lbl = self.status.add_item('deconnecte')
            self._set_status(self.conn_lbl, 'err')
            self.bat_lbl = self.status.add_item('bat: -')
            self.st_pose = self.status.add_item('pose: —')
            self.st_cap = self.status.add_item('cap: —')
            self.st_diag = self.status.add_item('trames: —')
            if HAS_UI:
                self.rssi_gauge = WDG.RssiGauge(self.status)   # indicateur puissance WiFi
                self.rssi_gauge.pack(side='left', padx=10)
            else:
                self.rssi_gauge = None
            self.pose_card = self.cap_card = self.diag_card = None
            return
        # ---- fallback sans rover_ui_layout : Notebook 3 onglets + barre en haut
        self._build_statusbar(root)
        self.nb = ttk.Notebook(root)
        self.nb.pack(fill='both', expand=True, padx=8, pady=8)
        self.tab_map = ttk.Frame(self.nb)
        self.tab_drive = ttk.Frame(self.nb)
        self.tab_sens = ttk.Frame(self.nb)
        self.tab_mot = ttk.Frame(self.tab_drive)
        self.tab_cli = ttk.Frame(self.tab_sens)
        self.nb.add(self.tab_map, text='  🗺 Carte  ')
        self.nb.add(self.tab_drive, text='  🎮 Conduite & Moteurs  ')
        self.nb.add(self.tab_sens, text='  🔧 Capteurs & Console  ')
        self.tab_demos = ttk.Frame(self.nb)
        self.nb.add(self.tab_demos, text='  ▶ Démos  ')
        self.nb.select(self.tab_map)

    def _build_statusbar(self, root):
        """Barre de statut permanente : connexion, batterie (jauge), pose, cap, diag."""
        bar = ttk.Frame(root)
        bar.pack(fill='x', padx=8, pady=(8, 0))
        ttk.Label(bar, text='IP:').pack(side='left')
        self.ip_var = tk.StringVar(value=IP)
        ttk.Entry(bar, textvariable=self.ip_var, width=14).pack(side='left', padx=4)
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
    def connect(self):
        if self.r:
            return
        try:
            self.r = Rover(self.ip_var.get().strip(), self.log)
        except Exception as e:
            self.log('ERREUR connexion: %s' % e)
            return
        self.conn_lbl.configure(text='connecte (%r)' % self.r.banner)
        self._set_status(self.conn_lbl, 'ok')
        self._set_led('ok')
        self.send('speed %d' % self.speed_var.get())
        self.send('telemetry 1')     # demarre le flux de donnees brutes pour la carte
        self.root.after(300, self.poll_status)
    def disconnect(self):
        if self.r:
            self.r.send('stop')
            self.r.send('telemetry 0')
            self.r.close()
            self.r = None
        self.conn_lbl.configure(text='deconnecte')
        self._set_status(self.conn_lbl, 'err')
        self._set_led('off')
    def poll_status(self):
        if self.r and self.r.alive:
            self.send('bat')
            self.send('status')   # rssi/ssid/ip/lockout/ota pour la jauge WiFi
        self.root.after(2500, self.poll_status)
    def check_collision(self, l):
        """Alimente le CollisionDetector ; si choc confirme -> recul inverse 0.5 s."""
        if self._avoiding:
            return
        p = l.split()
        try:
            t_us = int(p[1])
            c = [int(p[2 + i]) for i in range(4)]
            imu = [int(p[6 + i]) for i in range(6)]
        except (ValueError, IndexError):
            return
        if self.det.check(t_us, c, imu[0], imu[1], imu[2], imu[3], imu[4], imu[5]):
            vx, vy, w = self.last_move
            self._avoiding = True
            self.log('COLLISION confirmee -> consigne inversee 0.5 s')
            self.send('move %d %d %d' % (-vx, -vy, -w))
            if hasattr(self, 'dir_lbl'):
                self.dir_lbl.configure(text='dir: COLLISION -> recul 0.5 s')
            if hasattr(self, 'coll_lbl'):
                self.coll_lbl.configure(text='⚠ COLLISION — recul 0,5 s')
                self._set_status(self.coll_lbl, 'err')
                self.root.after(1500, lambda: (self.coll_lbl.configure(text=''),
                                                self._set_status(self.coll_lbl, 'off')))
            def fin():
                self.send('stop')
                self._avoiding = False
                self.log('recul anti-collision termine')
            self.root.after(500, fin)
    # ================================================== onglet CONDUITE
    def build_drive(self):
        t = self.tab_drive
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        big = THEME.FONT_BIG if HAS_UI else ('TkDefaultFont', 10, 'bold')
        # ---- carte COMMANDE : pave directionnel
        c1, b1 = self._card(main, 'COMMANDE — maintenir ZQSD / A E, ESPACE = stop')
        c1.configure(width=340)
        c1.pack(side='left', padx=8, pady=8, fill='both')
        if HAS_UI:
            self.pad = WDG.DirectionPad(b1, on_press=self.key_down, on_release=self.key_up)
            self.pad.pack(padx=10, pady=10)
            self.btn = getattr(self.pad, 'buttons', {})
        else:
            pad = ttk.Frame(b1); pad.pack(padx=10, pady=10)
            self.btn = {}
            def mk(row, col, label, key):
                b = ttk.Button(pad, text=label, width=9)
                b.grid(row=row, column=col, padx=4, pady=4)
                b.bind('<ButtonPress-1>', lambda e, k=key: self.key_down(k))
                b.bind('<ButtonRelease-1>', lambda e, k=key: self.key_up(k))
                self.btn[key] = b
            mk(0, 1, 'Z\navancer', 'z'); mk(1, 0, 'Q\ngauche', 'q'); mk(1, 1, 'STOP', ' ')
            mk(1, 2, 'D\ndroite', 'd'); mk(2, 1, 'S\nreculer', 's')
            mk(0, 0, 'A\nrot G', 'a'); mk(0, 2, 'E\nrot D', 'e')
            self.btn[' '].bind('<ButtonPress-1>', lambda e: self.full_stop())
        # ---- colonne droite : vitesse, cap, pivots
        right = ttk.Frame(main); right.pack(side='left', fill='both', expand=True, padx=8, pady=8)
        c2, b2 = self._card(right, 'VITESSE')
        c2.pack(fill='x', pady=6)
        self.speed_var = tk.IntVar(value=25)
        ttk.Scale(b2, from_=15, to=40, orient='horizontal', length=260,
                  command=self.on_speed).pack(side='left', padx=8, pady=6)
        self.speed_lbl = ttk.Label(b2, text='25 %', font=big)
        self.speed_lbl.pack(side='left', padx=4)
        ttk.Button(b2, text='Appliquer', style='Accent.TButton' if HAS_UI else 'TButton',
                   command=lambda: self.send('speed %d' % self.speed_var.get())).pack(side='left', padx=8)
        c3, b3 = self._card(right, 'DIRECTION')
        c3.pack(fill='x', pady=6)
        self.dir_lbl = ttk.Label(b3, text='dir: —', font=big)
        self.dir_lbl.pack(side='left', padx=10)
        self.coll_lbl = ttk.Label(b3, text='', font=big)
        self.coll_lbl.pack(side='left', padx=10)
        c4, b4 = self._card(right, 'PIVOTS ASSERVIS (gyro)')
        c4.pack(fill='x', pady=6)
        if HAS_UI:
            WDG.RoundButton(b4, text='⟲ 90°', kind='panel', command=lambda: self.pivot(-90)).pack(side='left', padx=8, pady=6)
            WDG.RoundButton(b4, text='⟳ 90°', kind='panel', command=lambda: self.pivot(90)).pack(side='left', padx=8)
        else:
            ttk.Button(b4, text='⟲ 90°', command=lambda: self.pivot(-90)).pack(side='left', padx=8, pady=6)
            ttk.Button(b4, text='⟳ 90°', command=lambda: self.pivot(90)).pack(side='left', padx=8)
        # ---- jauges moteurs M1-M4 (consignes envoyees, lues depuis tl)
        c5, b5 = self._card(right, 'MOTEURS M1–M4 (consigne)')
        c5.pack(fill='x', pady=6)
        if HAS_UI:
            self.mot_bars = WDG.MotorBars(b5)
            self.mot_bars.pack(padx=8, pady=6)
        else:
            self.mot_bars = None
    def pivot(self, deg):
        """Rotation one-shot de deg degres, boucle fermee sur le gyro (mapper.th)."""
        rate = rot_rate_dps(self.speed_var.get())     # dps reel a w=100 (estimation)
        if rate <= 0:
            return
        dt = abs(deg) / rate
        w = 100 if deg > 0 else -100
        self.pressed.clear()
        self._pivot_th0 = self._gyro_th
        self._pivot_target = self._gyro_th - math.radians(deg)  # w>0 -> th diminue
        self.send_move(0, 0, w)
        self.dir_lbl.configure(text='dir: pivot %d°...' % deg)
        if self.pulse_timer:
            self.root.after_cancel(self.pulse_timer)
        self.pulse_timer = self.root.after(int(max(0.2, dt) * 2500), self.stop_mot)  # securite
        self.root.after(100, self._pivot_check)
    def _pivot_check(self):
        if not hasattr(self, '_pivot_target') or self._pivot_target is None:
            return
        th = self._gyro_th
        tgt, th0 = self._pivot_target, self._pivot_th0
        # anticipation de la deceleration apres le stop (~0.27 s de rampe)
        rate = rot_rate_dps(self.speed_var.get())          # dps
        anti = math.radians(rate * 0.27)                   # angle de coulee prevue
        tgt_eff = tgt + (anti if tgt < th0 else -anti)
        done = (th <= tgt_eff) if tgt < th0 else (th >= tgt_eff)
        if done:
            self.send('stop')
            self._pivot_target = None
            self.dir_lbl.configure(text='dir: pivot %.1f° OK' % math.degrees(th - th0))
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
                vx += a; vy += b; w += c
        return max(-100, min(100, vx)), max(-100, min(100, vy)), max(-100, min(100, w))
    def gate_move(self, vx, vy, w):
        """Barriere carte manuelle : si le rover approche d'un mur/obstacle,
        on ralentit (25..60 cm) puis on bloque la translation (< 25 cm)."""
        m = self.mapper
        if vx == 0 and vy == 0 or not self.map_model.elements():
            return vx, vy, w, None
        th = m.th
        # vy>0 = droite physique = -y monde ; vecteur vitesse monde :
        vwx = vx * math.cos(th) + vy * math.sin(th)
        vwy = vx * math.sin(th) - vy * math.cos(th)
        d, ex, ey = self.map_model.nearest(m.x, m.y)
        if d is None:
            return vx, vy, w, None
        # approche-t-on l'element le plus proche ?
        if (vwx * (ex - m.x) + vwy * (ey - m.y)) <= 0:
            return vx, vy, w, None
        if d < STOP_D:
            return 0, 0, w, 'STOP mur/obstacle a %.2f m' % d
        if d < SLOW_D:
            f = (d - STOP_D) / (SLOW_D - STOP_D)
            return int(vx * f), int(vy * f), w, 'ralenti (%.2f m)' % d
        return vx, vy, w, None
    def send_move(self, vx, vy, w):
        # compensation de derive : en ligne droite avant, on ajoute une rotation
        # qui annule la derive gyro mesuree (calibration rover_calib.json).
        # Inutile si le cap est asservi sur le gyro (mapper.use_gyro) : le gyro voit la derive.
        if vx != 0 and vy == 0 and w == 0:   # compensation derive avant/arriere (cap non asservi gyro)
            DRIFT = DRIFT_DPS if vx > 0 else DRIFT_DPS_BACK
            if DRIFT == 0:
                DRIFT = 0.0
            om = (self.speed_var.get() / 100.0) * WMAX      # rad/s pour w=100
            # w>0 -> th diminue (gyro negatif) : pour annuler une derive +dps (th qui
            # augmente), il faut w POSITIF
            if om > 0:
                w = w + int(round(math.radians(DRIFT) / om * 100))
                w = max(-100, min(100, w))
        gvx, gvy, gw, why = self.gate_move(vx, vy, w)
        self.det.on_move(gvx, gvy, gw, time.time())
        self.last_move = (gvx, gvy, gw)
        if why:
            self.log('CARTE: %s -> move gated (%d,%d,%d)' % (why, gvx, gvy, gw))
        if gvx == 0 and gvy == 0 and (vx != 0 or vy != 0):
            self.send('stop')
            self.dir_lbl.configure(text='dir: BLOQUE par la carte (%s)' % why)
        else:
            self.send('move %d %d %d' % (gvx, gvy, gw))
            self.dir_lbl.configure(text='dir: (%d,%d,%d) %s' % (gvx, gvy, gw, why or ''))
    def key_down(self, k):
        k = k.lower()
        if k in DIRS:
            self.pressed.add(k)
            vx, vy, w = self.compute_move()
            self.send_move(vx, vy, w)
        elif k == ' ':
            self.full_stop()
    def key_up(self, k):
        k = k.lower()
        if k in DIRS:
            self.pressed.discard(k)
            if self.pressed:
                vx, vy, w = self.compute_move()
                self.send_move(vx, vy, w)
            else:
                self.send('stop')
                self.dir_lbl.configure(text='dir: -')
    def on_key_press(self, e):
        self.key_down(e.char)
    def on_key_release(self, e):
        self.key_up(e.char)
    def full_stop(self):
        self.pressed.clear()
        self.demo_stop.set()
        self.send('stop')
        self.dir_lbl.configure(text='dir: STOP')
    # ================================================== page DEMOS
    def build_demos(self):
        t = self.tab_demos
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        c0, b0 = self._card(main, 'DÉMOS MÉCANUM — sol dégagé, vitesse forcée à 15 %')
        c0.pack(fill='x', pady=6)
        ttk.Label(b0, text='STOP géant / ESPACE = arrêt immédiat. Anti-collision actif.').pack(anchor='w', padx=6, pady=(2, 6))
        grid = tk.Frame(b0, bg=getattr(self, '_C', {}).get('raised', '#ffffff')); grid.pack(fill='x', padx=6, pady=4)
        for i, name in enumerate(DEMOS):
            b = ttk.Button(grid, text='▶ ' + name, command=lambda n=name: self.run_demo(n))
            b.grid(row=i // 2, column=i % 2, sticky='ew', padx=4, pady=3)
            grid.columnconfigure(i % 2, weight=1)
            self.demo_btns[name] = b
        c1, b1 = self._card(main, 'ÉTAT')
        c1.pack(fill='x', pady=6)
        self.demo_lbl = ttk.Label(b1, text='aucune démo en cours')
        self.demo_lbl.pack(anchor='w', padx=6, pady=4)

    def run_demo(self, name):
        if self.demo_thread is not None and self.demo_thread.is_alive():
            self.stop_demo()
            return
        if not (self.r and self.r.alive):
            self.log('DEMO: non connecté')
            return
        self.demo_stop.clear()
        self.log('DEMO: lancement "%s"' % name)
        if self.demo_lbl is not None:
            self.demo_lbl.configure(text='▶ %s en cours… (STOP pour interrompre)' % name)
        self.demo_thread = threading.Thread(target=self._demo_worker, args=(name,), daemon=True)
        self.demo_thread.start()

    def stop_demo(self):
        self.demo_stop.set()
        self.send('stop')
        self.log('DEMO: arrêt demandé')

    def _demo_worker(self, name):
        kind = DEMOS[name][0]
        try:
            prev_speed = self.speed_var.get()
        except Exception:
            prev_speed = None
        try:
            self.send('speed 15')
            if kind == 'seq':
                for (d, vx, vy, w) in DEMOS[name][1]:
                    if self.demo_stop.is_set():
                        break
                    self.send('move %d %d %d' % (vx, vy, w))
                    t0 = time.time()
                    while time.time() - t0 < d and not self.demo_stop.is_set():
                        time.sleep(0.05)
            elif kind == 'spirale':
                duree, w, v0, v1, rentrante = DEMOS[name][1:]
                t0 = time.time()
                while True:
                    t = time.time() - t0
                    if t >= duree or self.demo_stop.is_set():
                        break
                    f = t / duree
                    if rentrante:
                        f = 1.0 - f
                    vx = int(round(v0 + (v1 - v0) * f))
                    self.send('move %d 0 %d' % (vx, w))
                    time.sleep(0.05)   # 20 Hz comme demo_spirale.py
        finally:
            self.send('stop')
            if prev_speed:
                self.send('speed %d' % prev_speed)
            self.demo_thread = None
            def _fin():
                if self.demo_lbl is not None:
                    self.demo_lbl.configure(text='démo arrêtée' if self.demo_stop.is_set() else 'démo terminée')
            try:
                self.root.after(0, _fin)
            except Exception:
                pass

    # ================================================== onglet MOTEURS
    def build_motors(self):
        t = self.tab_mot
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        g = 'Ghost.TButton' if HAS_UI else 'TButton'
        # ---- puissance / duree
        c0, b0 = self._card(main, 'PUISSANCE & DUREE')
        c0.pack(fill='x', pady=6)
        ttk.Label(b0, text='Puissance:').pack(side='left', padx=6)
        self.pow_var = tk.IntVar(value=300)
        ttk.Scale(b0, from_=-3600, to=3600, orient='horizontal', length=220,
                  command=lambda v: self.pow_var.set(int(float(v)))).pack(side='left', padx=6)
        self.pow_lbl = ttk.Label(b0, text='300')
        self.pow_lbl.pack(side='left')
        ttk.Label(b0, text='  Duree (s):').pack(side='left', padx=(10, 0))
        self.dur_var = tk.DoubleVar(value=0.6)
        ttk.Scale(b0, from_=0.1, to=2.0, orient='horizontal', length=110,
                  command=lambda v: self.dur_var.set(round(float(v), 1))).pack(side='left', padx=4)
        self.dur_lbl = ttk.Label(b0, text='0.6')
        self.dur_lbl.pack(side='left')
        # ---- canaux
        c1, b1 = self._card(main, 'CANAUX MOTEURS (int16, clamp ±3600)')
        c1.pack(fill='x', pady=6)
        self.ch_vars = [tk.IntVar(value=0) for _ in range(4)]
        for i in range(4):
            f = ttk.LabelFrame(b1, text='M%d' % (i + 1))
            f.pack(side='left', padx=8, pady=6)
            ttk.Scale(f, from_=-3600, to=3600, orient='vertical', length=160,
                      command=lambda v, i=i: self.ch_vars[i].set(int(float(v)))).pack()
            ttk.Label(f, textvariable=self.ch_vars[i]).pack()
            bf = ttk.Frame(f); bf.pack()
            ttk.Button(bf, text='+', width=3, style=g, command=lambda i=i: self.ch_vars[i].set(abs(self.ch_vars[i].get()) or 300)).pack(side='left')
            ttk.Button(bf, text='-', width=3, style=g, command=lambda i=i: self.ch_vars[i].set(-abs(self.ch_vars[i].get()) or -300)).pack(side='left')
            ttk.Button(bf, text='0', width=3, style=g, command=lambda i=i: self.ch_vars[i].set(0)).pack(side='left')
        # ---- actions + presets
        c2, b2 = self._card(main, 'ACTIONS')
        c2.pack(fill='x', pady=6)
        if HAS_UI:
            WDG.RoundButton(b2, text='▶ ENVOYER (impulsion)', kind='accent', command=self.pulse).pack(side='left', padx=6, pady=6)
            WDG.RoundButton(b2, text='■ STOP', kind='danger', command=self.stop_mot).pack(side='left', padx=6)
            WDG.RoundButton(b2, text='0 Tout à 0', kind='ghost', command=lambda: [v.set(0) for v in self.ch_vars]).pack(side='left', padx=6)
        else:
            ttk.Button(b2, text='ENVOYER (impulsion)', command=self.pulse).pack(side='left', padx=6, pady=6)
            ttk.Button(b2, text='STOP', command=self.stop_mot).pack(side='left', padx=6)
            ttk.Button(b2, text='Tout à 0', command=lambda: [v.set(0) for v in self.ch_vars]).pack(side='left', padx=6)
        c3, b3 = self._card(main, 'PRESETS (impulsion)')
        c3.pack(fill='x', pady=6)
        for label, mv in [('▲ Avancer', (100, 0, 0)), ('▼ Reculer', (-100, 0, 0)),
                          ('◀ Gauche', (0, -100, 0)), ('▶ Droite', (0, 100, 0)),
                          ('⟲ Rot. G', (0, 0, -100)), ('⟳ Rot. D', (0, 0, 100))]:
            if HAS_UI:
                WDG.RoundButton(b3, text=label, kind='panel', command=lambda m=mv: self.preset_move(m)).pack(side='left', padx=4, pady=6)
            else:
                ttk.Button(b3, text=label, command=lambda m=mv: self.preset_move(m)).pack(side='left', padx=4, pady=6)
        ttk.Label(main, text='Securite : chaque essai = impulsion de la duree reglee puis stop auto (dead-man firmware 3 s).',
                  foreground=self._C.get('muted', '#666')).pack(pady=4)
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
    # ================================================== onglet CARTE (page principale)
    def build_map(self):
        t = self.tab_map
        C = getattr(self, '_C', {}) or {}
        bg = C.get('bg', '#ffffff')
        main = tk.Frame(t, bg=bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        # ---- panneau HUD a droite : pose + cadran de cap (packé AVANT pour garder sa place)
        hud, hudb = self._card(main, 'CAP & ÉTAT')
        hud.pack(side='right', fill='y', padx=(10, 0))
        left = tk.Frame(main, bg=bg); left.pack(side='left', fill='both', expand=True)
        # ---- barre d'outils (boutons arrondis)
        bar = tk.Frame(left, bg=bg); bar.pack(pady=(0, 8), fill='x')
        if HAS_UI:
            def rb(text, cmd, kind='ghost'):
                b = WDG.RoundButton(bar, text=text, command=cmd, kind=kind)
                b.pack(side='left', padx=3)
                return b
            rb('⟳ Rafraîchir', self.refresh_map)
            rb('✕ Reset traj', self.reset_map)
            rb('🧱 Effacer murs', self.clear_map_model)
            rb('💾 Exporter', self.export_traj)
            rb('🧭 Effacer chemin', self.clear_path)
            self.path_btn = rb('▶ Suivre chemin', self.toggle_path, kind='accent')
        else:
            for txt, cmd in [('Rafraichir', self.refresh_map), ('Reset traj', self.reset_map),
                             ('Effacer murs', self.clear_map_model), ('Exporter', self.export_traj),
                             ('Effacer chemin', self.clear_path)]:
                ttk.Button(bar, text=txt, command=cmd).pack(side='left', padx=3)
            self.path_btn = ttk.Button(bar, text='Suivre chemin', command=self.toggle_path)
            self.path_btn.pack(side='left', padx=6)
        # ---- outils en segmented control (look "vraie app") + reglage taille
        tools = tk.Frame(left, bg=bg); tools.pack(pady=(0, 8), fill='x')
        self.map_auto = tk.BooleanVar(value=True)
        ttk.Checkbutton(tools, text='auto 1 s', variable=self.map_auto).pack(side='left', padx=(0, 8))
        ttk.Label(tools, text='Taille (m):').pack(side='left', padx=(0, 2))
        self.size_var = tk.DoubleVar(value=self.map_size)
        sp = ttk.Spinbox(tools, from_=2, to=20, increment=1, width=4, textvariable=self.size_var,
                         command=self.on_map_size)
        sp.pack(side='left')
        sp.bind('<Return>', lambda e: self.on_map_size())
        sp.bind('<FocusOut>', lambda e: self.on_map_size())
        self.tool_var = tk.StringVar(value='view')
        if HAS_LAYOUT:
            self.seg_tools = LAY.SegmentedControl(
                tools, colors=C,
                options=[('view', '👁 Voir'), ('wall', '🧱 Mur'), ('obstacle', '🟠 Obstacle'),
                         ('erase', '✕ Suppr'), ('path', '🧭 Chemin')],
                on_change=lambda k: (setattr(self, 'tool', k), self.tool_var.set(k)))
            self.seg_tools.pack(side='left', padx=(16, 0))
            self.seg_tools.select('view')
        else:
            ttk.Label(tools, text='Outil :').pack(side='left')
            for label, tool in [('👁 Voir', 'view'), ('🧱 Mur (2 clics)', 'wall'),
                                ('🟠 Obstacle', 'obstacle'), ('✕ Suppr', 'erase'),
                                ('🧭 Chemin', 'path')]:
                ttk.Radiobutton(tools, text=label, variable=self.tool_var, value=tool,
                                command=lambda tt=tool: setattr(self, 'tool', tt)).pack(side='left', padx=6)
        # ---- carte dans une card arrondie (fond sombre façon éditeur)
        card, cb = self._card(left, 'CARTE')
        card.pack(fill='both', expand=True)
        self.CW = self.CH = 620
        mapbg = C.get('sidebar', C.get('bg', '#0a0e14')) if HAS_LAYOUT else self._C.get('bg', 'white')
        self.canvas = tk.Canvas(cb, width=self.CW, height=self.CH,
                                bg=mapbg, highlightthickness=0)
        self.canvas.pack(padx=4, pady=4, fill='both', expand=True)
        self.canvas.bind('<Button-1>', self.on_map_click)
        # ---- contenu du panneau HUD (card packe plus haut) : pose + cadran de cap
        panel_bg = C.get('raised', '#ffffff') if HAS_UI else '#ffffff'
        txt_fg = C.get('text', '#000000') if HAS_UI else '#000000'
        self.pose_lbl = tk.Label(hudb, text='pose: —', bg=panel_bg, fg=txt_fg,
                                 font=(THEME.FONT_BIG if HAS_UI else ('TkDefaultFont', 12, 'bold')))
        self.pose_lbl.pack(pady=(4, 2))
        if HAS_UI:
            self.dial = WDG.HeadingDial(hudb, size=190)
            self.dial.pack(padx=10, pady=8)
        self.root.after(1000, self.refresh_map)
    def on_map_size(self):
        try:
            self.map_size = max(2.0, min(20.0, float(self.size_var.get())))
        except ValueError:
            self.map_size = 10.0
        self.size_var.set(self.map_size)
        self.draw_map()
    # conversion monde (m, origine centre, [-map_size/2, map_size/2]) <-> canvas
    def w2c_x(self, x): return 10 + (x + self.map_size / 2) / self.map_size * (self.CW - 20)
    def w2c_y(self, y): return self.CH - 10 - (y + self.map_size / 2) / self.map_size * (self.CH - 20)
    def c2w(self, cx, cy):
        h = self.map_size / 2
        x = (cx - 10) / (self.CW - 20) * self.map_size - h
        y = (self.CH - 10 - cy) / (self.CH - 20) * self.map_size - h
        return (max(-h, min(h, x)), max(-h, min(h, y)))
    def clear_path(self):
        self.path = []
        self.path_active = False
        self.path_idx = 0
        self.path_btn.configure(text='Suivre chemin')
        self.log('chemin efface')
        self.refresh_map()
    def toggle_path(self):
        if self.path_active:
            self.path_active = False
            self.path_btn.configure(text='Suivre chemin')
            self.send('stop')
            self.log('suivi du chemin ARRETE')
            return
        if not self.path or not (self.r and self.r.alive):
            self.log('chemin vide ou non connecte')
            return
        self.path_active = True
        self.path_idx = 0
        self.path_btn.configure(text='Stop chemin')
        self.log('suivi du chemin: %d waypoints' % len(self.path))
        self.root.after(100, self.follow_tick)
    def follow_tick(self):
        """Go-to-goal a 10 Hz : cap vers le waypoint courant, avance si aligne."""
        if not self.path_active:
            return
        if not (self.r and self.r.alive):
            self.path_active = False
            self.path_btn.configure(text='Suivre chemin')
            return
        m = self.mapper
        if self.path_idx >= len(self.path):
            self.send('stop')
            self.path_active = False
            self.path_btn.configure(text='Suivre chemin')
            self.log('chemin TERMINE (pose %s)' % m.pose_line())
            return
        tx, ty = self.path[self.path_idx]
        dx, dy = tx - m.x, ty - m.y
        dist = math.hypot(dx, dy)
        if dist < 0.06:
            self.path_idx += 1
            self.log('waypoint %d atteint (dist %.2f m)' % (self.path_idx, dist))
            self.root.after(100, self.follow_tick)
            return
        th_des = math.atan2(dy, dx)
        e = th_des - m.th
        while e > math.pi: e -= 2 * math.pi
        while e < -math.pi: e += 2 * math.pi
        w = max(-100, min(100, int(-100 * e / (math.pi / 2))))   # e>0 = cible a gauche -> w<0
        sp = max(25, min(100, int(dist * 200)))  # ralentit pres du but (floor anti-deadband)
        if abs(e) > math.radians(60):
            vx, vy = 0, 0                         # tourne sur place d'abord
        else:
            vx = int(sp * math.cos(e))
            vy = -int(sp * math.sin(e))           # vy>0 = droite = -y
        self.send_move(vx, vy, w)
        self.root.after(100, self.follow_tick)
    def on_map_click(self, ev):
        x, y = self.c2w(ev.x, ev.y)
        if self.tool == 'wall':
            if self.wall_start is None:
                self.wall_start = (x, y)
                self.log('mur: 1er point (%.2f, %.2f) — cliquer le 2e' % (x, y))
            else:
                self.map_model.add_wall(self.wall_start, (x, y))
                self.log('mur ajoute: (%.2f,%.2f)-(%.2f,%.2f)' % (self.wall_start + (x, y)))
                self.wall_start = None
            self.refresh_map()
        elif self.tool == 'obstacle':
            self.map_model.add_obstacle(x, y)
            self.log('obstacle ajoute: (%.2f, %.2f) r=0.10 m' % (x, y))
            self.refresh_map()
        elif self.tool == 'path':
            self.path.append((x, y))
            self.log('waypoint %d: (%.2f, %.2f)' % (len(self.path), x, y))
            self.refresh_map()
        elif self.tool == 'erase':
            if self.map_model.remove_near(x, y):
                self.log('element supprime pres de (%.2f, %.2f)' % (x, y))
            self.refresh_map()
    def export_traj(self):
        import json
        data = {
            'pose': {'x': self.mapper.x, 'y': self.mapper.y, 'th': self.mapper.th,
                     'slip': self.mapper.slip},
            'traj': list(self.mapper.traj),
            'calib': {'drift_dps': DRIFT_DPS, 'drift_dps_back': DRIFT_DPS_BACK, 'vmax': VMAX, 'wmax': WMAX},
        }
        path = r'C:\temp\traj_export.json'
        with open(path, 'w') as f:
            json.dump(data, f)
        self.log('trajectoire exportee dans %s (%d pts)' % (path, len(data['traj'])))
    def clear_map_model(self):
        self.map_model.clear()
        self.wall_start = None
        self.log('murs/obstacles effaces')
        self.refresh_map()
    def reset_map(self):
        self.mapper.reset()
        self.draw_map()
        self.log('trajectoire reset (PC)')
    def refresh_map(self):
        self.pose_lbl.configure(text=self.mapper.pose_line())
        self.draw_map()
        if self.map_auto.get():
            self.root.after(1000, self.refresh_map)
    def draw_map(self):
        c = self.canvas
        C = self._C
        bg = C.get('bg', 'white'); grid = C.get('raised', '#eee'); axis = C.get('border', '#bbb')
        muted = C.get('muted', '#999'); accent = C.get('accent', 'blue')
        okc = C.get('ok', 'green'); warnc = C.get('warn', '#ff8800'); errc = C.get('err', 'red')
        c.delete('all')
        W, H = self.CW, self.CH
        c.create_rectangle(1, 1, W - 1, H - 1, outline=axis)
        # grille 1 m + axes (taille = self.map_size metres)
        n = int(self.map_size)
        small = ('TkDefaultFont', 7)
        for i in range(n + 1):
            gx = 10 + i / float(n) * (W - 20)
            c.create_line(gx, 10, gx, H - 10, fill=grid if i not in (0, n) else axis)
            gy = 10 + i / float(n) * (H - 20)
            c.create_line(10, gy, W - 10, gy, fill=grid if i not in (0, n) else axis)
            if i % 5 == 0 or n <= 6:
                c.create_text(gx, H - 6, text='%d' % (i - n // 2), fill=muted, font=small)
                c.create_text(6, gy, text='%d' % (n // 2 - i), fill=muted, font=small, anchor='w')
        c.create_line(self.w2c_x(0), 10, self.w2c_x(0), H - 10, fill=axis)
        c.create_line(10, self.w2c_y(0), W - 10, self.w2c_y(0), fill=axis)
        # murs et obstacles (carte manuelle)
        for a, b in self.map_model.walls:
            c.create_line(self.w2c_x(a[0]), self.w2c_y(a[1]), self.w2c_x(b[0]), self.w2c_y(b[1]),
                          fill=errc, width=5, capstyle='round')
        for ox, oy, r in self.map_model.obstacles:
            c.create_oval(self.w2c_x(ox - r), self.w2c_y(oy + r),
                          self.w2c_x(ox + r), self.w2c_y(oy - r), fill=warnc, outline=axis)
        # trajectoire (ligne + points)
        pts = list(self.mapper.traj)
        if len(pts) > 1:
            flat = []
            for x, y in pts:
                flat += [self.w2c_x(x), self.w2c_y(y)]
            c.create_line(*flat, fill=accent, width=3, capstyle='round')
        for x, y in pts:
            c.create_oval(self.w2c_x(x) - 2, self.w2c_y(y) - 2,
                          self.w2c_x(x) + 2, self.w2c_y(y) + 2, fill=accent, outline='')
        # chemin programme (waypoints + segments)
        if self.path:
            for i, (wx, wy) in enumerate(self.path):
                c.create_oval(self.w2c_x(wx) - 5, self.w2c_y(wy) - 5,
                              self.w2c_x(wx) + 5, self.w2c_y(wy) + 5,
                              fill=okc, outline=C.get('text', 'black'))
                c.create_text(self.w2c_x(wx) + 9, self.w2c_y(wy), text=str(i + 1), fill=okc)
            if len(self.path) > 1:
                flat = []
                for wx, wy in self.path:
                    flat += [self.w2c_x(wx), self.w2c_y(wy)]
                c.create_line(*flat, fill=okc, width=2, dash=(6, 4))
            if self.path_active and self.path_idx < len(self.path):
                wx, wy = self.path[self.path_idx]
                mm = self.mapper
                c.create_line(self.w2c_x(mm.x), self.w2c_y(mm.y), self.w2c_x(wx), self.w2c_y(wy),
                              fill=okc, width=1)
        # rover (fleche selon th)
        m = self.mapper
        rx, ry = self.w2c_x(m.x), self.w2c_y(m.y)
        L = 14
        tip = (rx + L * math.cos(m.th), ry - L * math.sin(m.th))
        left = (rx + 0.6 * L * math.cos(m.th + 2.5), ry - 0.6 * L * math.sin(m.th + 2.5))
        right = (rx + 0.6 * L * math.cos(m.th - 2.5), ry - 0.6 * L * math.sin(m.th - 2.5))
        c.create_polygon(tip, left, right, fill=errc, outline=C.get('text', 'black'))
        # 1er point de mur en cours
        if self.wall_start:
            c.create_oval(self.w2c_x(self.wall_start[0]) - 5, self.w2c_y(self.wall_start[1]) - 5,
                          self.w2c_x(self.wall_start[0]) + 5, self.w2c_y(self.wall_start[1]) + 5,
                          outline=okc, width=2)
        d, _, _ = self.map_model.nearest(m.x, m.y)
        info = '%d pts traj | %d murs, %d obstacles | %s' % (
            len(pts), len(self.map_model.walls), len(self.map_model.obstacles),
            ('proche: %.2f m' % d) if d is not None else 'aucun obstacle')
        c.create_text(W // 2, 10, text=info + '  —  carte %.0fx%.0f m' % (self.map_size, self.map_size),
                      fill=muted)
    # ================================================== onglet CAPTEURS
    def build_sensors(self):
        t = self.tab_sens
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        g = 'Ghost.TButton' if HAS_UI else 'TButton'
        big = THEME.FONT_BIG if HAS_UI else 'TkDefaultFont'
        # ---- cartes valeurs
        c0, b0 = self._card(main, 'CAPTEURS')
        c0.pack(fill='x', pady=6)
        self.imu_lbl = ttk.Label(b0, text='imu: —', font=big); self.imu_lbl.pack(side='left', padx=10, pady=6)
        self.dist_lbl = ttk.Label(b0, text='dist: —', font=big); self.dist_lbl.pack(side='left', padx=10)
        self.bat2_lbl = ttk.Label(b0, text='bat: —', font=big); self.bat2_lbl.pack(side='left', padx=10)
        self.diag_lbl = ttk.Label(b0, text='diag: —', font=big); self.diag_lbl.pack(side='left', padx=10)
        # ---- commandes
        c1, b1 = self._card(main, 'COMMANDES')
        c1.pack(fill='x', pady=6)
        cmds = [('imu', 'imu'), ('◌ bias (10 s, immobile !)', 'bias'), ('📏 dist', 'dist'),
                ('🔋 bat', 'bat'), ('🩺 diag', 'diag'), ('📍 pinscan', 'pinscan'), ('🔌 i2csc', 'i2csc'),
                ('📊 status', 'status'), ('🧭 odo', 'odo'), ('➡ go 1m', 'go 1'), ('⟳ turn 90', 'turn 90')]
        if HAS_UI:
            for txt, cmd in cmds:
                WDG.RoundButton(b1, text=txt, kind='ghost', command=lambda cc=cmd: self.send(cc)).pack(side='left', padx=4, pady=6)
            WDG.RoundButton(b1, text='📡 scan 0-180', kind='accent', command=self.do_scan).pack(side='left', padx=4)
            WDG.RoundButton(b1, text='■ scan_stop', kind='danger', command=lambda: self.send('scan_stop')).pack(side='left', padx=4)
        else:
            for txt, cmd in cmds:
                ttk.Button(b1, text=txt, command=lambda cc=cmd: self.send(cc)).pack(side='left', padx=4, pady=6)
            ttk.Button(b1, text='scan 0-180', command=self.do_scan).pack(side='left', padx=4)
            ttk.Button(b1, text='scan_stop', command=lambda: self.send('scan_stop')).pack(side='left', padx=4)
        # ---- trace du scan (polar plot si dispo)
        c2, b2 = self._card(main, 'SCAN ULTRASON (servo 0-180°, rayon 300 cm)')
        c2.pack(fill='both', expand=True, pady=6)
        if HAS_UI:
            self.scan_cv = WDG.ScanPlot(b2, width=700, height=200)
        else:
            self.scan_cv = tk.Canvas(b2, width=700, height=180, bg='white')
        self.scan_cv.pack(padx=8, pady=8)
    def do_scan(self):
        if not (self.r and self.r.alive):
            return
        threading.Thread(target=self._scan_worker, daemon=True).start()
    def _scan_worker(self):
        pts = collect_scan(self.r, 40.0)
        self.root.after(0, lambda: self.draw_scan(pts))
    def draw_scan(self, pts):
        if HAS_UI and hasattr(self.scan_cv, 'set_points'):
            self.scan_cv.set_points(pts)
            return
        c = self.scan_cv
        c.delete('all')
        W, H = 700, 180
        c.create_rectangle(1, 1, W - 1, H - 1, outline='#bbb')
        if not pts:
            c.create_text(W // 2, H // 2, text='scan vide', fill='gray')
            return
        import math
        cx, cy, R = W // 2, H - 10, H - 25
        c.create_line(cx, cy, cx, cy - R, outline='#ddd')
        for a, d in pts:
            if d < 0:
                continue
            r = min(d, 300.0) / 300.0 * R
            th = math.radians(90 - a)
            c.create_line(cx, cy, cx + r * math.cos(th), cy - r * math.sin(th), fill='orange')
        c.create_text(W // 2, 12, text='%d points (0-180 deg, rayon 300 cm)' % len(pts), fill='black')
    # ================================================== onglet CONSOLE
    def build_console(self):
        t = self.tab_cli
        _bg = getattr(self, '_C', {}).get('bg', '#ffffff')
        main = tk.Frame(t, bg=_bg); main.pack(fill='both', expand=True, padx=10, pady=10)
        bar = ttk.Frame(main); bar.pack(fill='x', pady=(0, 6))
        self.cli_var = tk.StringVar()
        e = ttk.Entry(bar, textvariable=self.cli_var, font=(THEME.FONT_MONO if HAS_UI else 'TkFixedFont'))
        e.pack(side='left', fill='x', expand=True, padx=4)
        e.bind('<Return>', lambda ev: self.cli_send())
        # historique des commandes (fleches haut/bas) + autocompletion (Tab)
        self.cli_hist = []
        self.cli_hist_idx = 0
        self.CLI_CMDS = ['ping', 'stop', 'speed', 'move', 'mot', 'telemetry', 'imu', 'dist',
                         'scan', 'scan_start', 'scan_stop', 'pinscan', 'i2csc', 'i2cr', 'bat',
                         'bias', 'diag', 'status', 'odo', 'odo reset', 'go', 'turn', 'stall',
                         'time', 'log start', 'log stop', 'log status', 'log dump', 'log erase',
                         'rec', 'play', 'macro', 'settoken', 'wifi list', 'wifi add', 'wifi del',
                         'set', 'get', 'conf save', 'conf reset', 'reboot', 'bootloader',
                         'flash', 'help', 'auth']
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
                    break
            return 'break'
        e.bind('<Up>', hist_up)
        e.bind('<Down>', hist_down)
        e.bind('<Tab>', tab_complete)
        if HAS_UI:
            WDG.RoundButton(bar, text='➤ Envoyer', kind='accent', command=self.cli_send).pack(side='left', padx=4)
            WDG.RoundButton(bar, text='🗑 Effacer', kind='ghost',
                            command=lambda: (self.log_pane.clear(), self.log('--- clear ---'))).pack(side='left', padx=4)
        else:
            ttk.Button(bar, text='Envoyer', command=self.cli_send).pack(side='left', padx=4)
            ttk.Button(bar, text='Effacer', command=lambda: self.log('--- clear ---')).pack(side='left', padx=4)
        if HAS_UI:
            self.log_pane = WDG.LogPane(main)
            self.log_pane.pack(fill='both', expand=True)
            self.log_txt = self.log_pane.text   # compat
        else:
            self.log_txt = tk.Text(main, height=24, state='disabled')
            self.log_txt.pack(fill='both', expand=True, padx=4, pady=4)
    def cli_send(self):
        c = self.cli_var.get().strip()
        if not c:
            return
        # double confirmation pour les commandes dangereuses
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
        if self.r:
            try:
                while True:
                    k, v = self.r.q.get_nowait()
                    if k == '__closed__':
                        self.conn_lbl.configure(text='CONNEXION PERDUE')
                        self._set_status(self.conn_lbl, 'err')
                        self._set_led('err')
                        self.r = None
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
                        # donnee brute telemetry -> integration carte cote PC
                        self.mapper.feed_line(v, self.speed_var.get())
                        self.check_collision(v)   # alimente le detecteur de choc
                        # cap gyro pour l'arret des pivots : celui integre par le Mapper
                        # (biais calibre au repos, mediane-3, wrap-safe) — plus de biais hardcode
                        self._gyro_th = self.mapper.th_gyro
                        if self.mapper.vbat:
                            self.bat_lbl.configure(text='bat: %.1f V' % self.mapper.vbat)
                            self.bat2_lbl.configure(text='bat: %.1f V' % self.mapper.vbat)
                            self._bat_check(self.mapper.vbat)
                        # jauges moteurs M1-M4 depuis la consigne de la trame tl
                        try:
                            pp = v.split()
                            cc = [int(pp[2 + i]) for i in range(4)]
                            if getattr(self, 'mot_bars', None) is not None:
                                self.mot_bars.set_levels(cc)
                        except (ValueError, IndexError):
                            pass
                        if hasattr(self, 'pose_lbl') and self._page_is_map():
                            self.pose_lbl.configure(text=self.mapper.pose_line())
                    elif v.startswith('pose '):
                        self.pose_lbl.configure(text=v)
                        self.log('<< ' + v)
                    elif v.startswith('imu '):
                        self.imu_lbl.configure(text=v)
                        self.log('<< ' + v)
                    elif v.startswith('dist '):
                        self.dist_lbl.configure(text=v)
                        self.log('<< ' + v)
                    elif v.startswith('diag '):
                        self.diag_lbl.configure(text=v)
                        self.log('<< ' + v)
                    elif v.startswith('status '):
                        # ligne status du firmware integration : parse rssi/ssid/ip/lockout/ota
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
                            self.log('!! LOCKOUT actif (bat_crit ou tilt) — commandes move bloquees')
                    elif v.startswith('warn '):
                        # alertes asynchrones firmware integration (bat_low/bat_crit/tilt/stall)
                        self.log('<< ' + v)
                        if v.startswith('warn bat_'):
                            self._bat_warned = True
                            self.bat_lbl.configure(foreground='red')
                            if self.bat_gauge:
                                self.bat_gauge.set_low(True)
                            self.log('!! ALERTE BATTERIE: ' + v + ' — stop 6.4 V / warn 6.8 V')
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
                self.log('!! BATTERIE BASSE %.1f V (2S) — risque de brownout, branche l USB ou charge' % vb)
                self.bat_lbl.configure(foreground='red')
            if not getattr(self, '_bat_stopped', False):
                self._bat_stopped = True
                if self.r and self.r.alive:
                    self.send('stop')   # STOP auto securite (firmware lockout aussi cote bat_crit)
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
            self.st_cap.configure(text='cap: %d° %s' % (round(math.degrees(m.th)) % 360, mode))
        if getattr(self, 'st_diag', None) is not None:
            d = m.diag
            rej = d['bad_dt'] + d['dup']
            self.st_diag.configure(text='%d tr / %d rej' % (d['n'], rej))
        if getattr(self, 'pose_card', None):
            self.pose_card.set('%.2f, %.2f' % (m.x, m.y))
        if getattr(self, 'cap_card', None):
            mode = 'gyro' if (m.use_gyro and m.gz_calibrated) else 'cmd'
            self.cap_card.set('%d° %s' % (round(math.degrees(m.th)) % 360, mode),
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
