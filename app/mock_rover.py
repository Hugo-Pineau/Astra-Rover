#!/usr/bin/env python3
# mock_rover.py — simulation du firmware rover (TCP 4242) pour tests PC sans materiel.
# Emule fidelement : protocole texte, move_set (meme formule que src/motors.c),
# rampe 120/tick @100 Hz, clamp +/-3600, speed_pct, dead-man 3 s, core1 park ignore.
# Physique 2D : pose (x, y, theta), VMAX=0.5 m/s, WMAX=1.0 rad/s.
# Usage : py -3.12 C:\temp\mock_rover.py [port]   (defaut 4242)
import socket, sys, threading, time, math, struct, zlib, os
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4242
MOT_MAX = 3600
VMAX, WMAX = 0.5, 1.0
RAMPE = 30   # rampe ~0.3 s pour 900 (accel visible par l'echantillonnage tl a 50 ms)
DEADMAN = 3.0
# ---- meme formule que motors.c move_set ----
def move_channels(vx, vy, w, speed_pct):
    vx = max(-100, min(100, vx)); vy = max(-100, min(100, vy)); w = max(-100, min(100, w))
    vy = -vy   # meme inversion que motors.c (constatée sur le rover reel)
    s = 36 * speed_pct // 100
    if speed_pct > 0 and s == 0: s = 1
    c = [(-vx - vy - w) * s, (-vx + vy - w) * s, (-vx + vy + w) * s, (-vx - vy + w) * s]
    m = max(abs(v) for v in c)
    if m > MOT_MAX:
        c = [int(v * MOT_MAX / m) for v in c]
    return c
def clamp4(c):
    return [max(-MOT_MAX, min(MOT_MAX, v)) for v in c]
class Sim:
    def __init__(self):
        self.lock = threading.Lock()
        self.pose = [0.0, 0.0, 0.0]      # x, y, theta
        self.traj = []                  # carte: liste (x, y)
        self.traj_ref = (0.0, 0.0)      # origine de la carte (pose au map_reset)
        self.cons = [0, 0, 0, 0]
        self.cur = [0, 0, 0, 0]
        self.speed_pct = 25
        self.obstacle = -1.0   # -1 = pas de mesure
        self.telemetry = False
        # biais de derive simule (dps) quand le rover avance : MOCK_DRIFT_DPS=30
        self.drift = math.radians(float(os.environ.get('MOCK_DRIFT_DPS', '0')))
        self.acc = (0.0, 0.0)         # acceleration reelle (m/s^2, repere rover)
        self._pv = 0.0
        self._pu = 0.0
        self.last_move = time.time()
        self.last_pwm = [0, 0, 0, 0]     # dernier write reg 0x07 (pour i2cr 0x07)
        self.gz_bias_lsb = 0.0           # biais corrige dans tl APRES commande 'bias' (comme le firmware)
        self.tl_seq = 0
        self.vbat = float(os.environ.get('MOCK_VBAT', '7.4'))
        self.running = True
        threading.Thread(target=self._physics, daemon=True).start()
    def _physics(self):
        last = time.time()
        while self.running:
            time.sleep(0.01)
            now = time.time()
            dt = now - last; last = now
            with self.lock:
                # rampe
                for i in range(4):
                    if self.cur[i] < self.cons[i]:
                        self.cur[i] = min(self.cons[i], self.cur[i] + RAMPE)
                    elif self.cur[i] > self.cons[i]:
                        self.cur[i] = max(self.cons[i], self.cur[i] - RAMPE)
                # dead-man
                if any(self.cons) and now - self.last_move > DEADMAN:
                    self.cons = [0, 0, 0, 0]
                c = self.cur
                self.last_pwm = c[:]
                # cinematique inverse (base Yahboom : fwd=(-1,-1,-1,-1), right=(-1,1,1,-1), rot=(-1,-1,1,1))
                vx = -(c[0] + c[1] + c[2] + c[3]) / 4.0
                vy = (-c[0] + c[1] + c[2] - c[3]) / 4.0
                w = (-c[0] - c[1] + c[2] + c[3]) / 4.0
                v = vx / MOT_MAX * VMAX
                u = vy / MOT_MAX * VMAX    # vy_ch = -vy_cmd ; droite (vy_cmd>0) -> y diminue (comme le PC)
                om = w / MOT_MAX * WMAX
                if vx > 0:
                    om += self.drift   # derive reelle simulee en marche avant
                # acceleration reelle (repere rover) pour l'IMU synthetique
                self.acc = ((v - self._pv) / dt if dt > 0 else 0.0,
                            (u - self._pu) / dt if dt > 0 else 0.0)
                self._pv, self._pu = v, u
                x, y, th = self.pose
                lx, ly = (self.traj[-1] if self.traj else self.traj_ref)
                x += (v * math.cos(th) - u * math.sin(th)) * dt
                y += (v * math.sin(th) + u * math.cos(th)) * dt
                th -= om * dt   # w>0 = droite = horaire
                self.pose = [x, y, th]
                if (x - lx) ** 2 + (y - ly) ** 2 > 0.02 ** 2 and len(self.traj) < 512:
                    self.traj.append((x, y))
    def cmd(self, line):
        """Traite une commande texte, retourne la liste des reponses (sans \n)."""
        parts = line.split()
        if not parts:
            return []
        c = parts[0]
        with self.lock:
            if c == 'ping':
                return ['pong']
            if c == 'state':
                x, y, th = self.pose
                return ['state x=%.4f y=%.4f th=%.4f c=%d,%d,%d,%d speed=%d' %
                        (x, y, th, self.cur[0], self.cur[1], self.cur[2], self.cur[3], self.speed_pct)]
            if c == 'reset':
                self.pose = [0.0, 0.0, 0.0]; self.cons = [0]*4; self.cur = [0]*4
                return ['reset ok']
            if c == 'speed':
                if len(parts) >= 2:
                    try:
                        p = int(parts[1])
                    except ValueError:
                        return ['err bad_args']
                    self.speed_pct = max(15, min(40, p))   # clamp [15..40] comme le firmware
                return ['speed %d' % self.speed_pct]
            if c == 'obstacle':
                try:
                    self.obstacle = float(parts[1])
                except (ValueError, IndexError):
                    return ['err bad_args']
                return ['obstacle %.1f' % self.obstacle]
            if c == 'move' and len(parts) >= 4:
                try:
                    vx, vy, w = int(parts[1]), int(parts[2]), int(parts[3])
                except ValueError:
                    return ['err bad_args']
                # anti-collision (meme regles que sensors.c collision_gate_move)
                d = self.obstacle
                if d >= 0:
                    if d < 15.0:
                        return ['err obstacle']
                    if vx > 0:
                        if d < 25.0:
                            vx = 0
                            if vy == 0 and w == 0:
                                return ['err obstacle']
                        elif d < 60.0:
                            f = (d - 25.0) / (60.0 - 25.0)
                            vx = int(vx * f); vy = int(vy * f); w = int(w * f)
                self.cons = clamp4(move_channels(vx, vy, w, self.speed_pct))
                self.last_move = time.time()
                return []
            if c == 'mot' and len(parts) >= 5:
                try:
                    m = [int(parts[i+1]) for i in range(4)]
                except ValueError:
                    return ['err bad_args']
                d = self.obstacle
                if d >= 0 and d < 25.0 and sum(m) < 0:   # composante avant, obstacle proche
                    return ['err obstacle']
                self.cons = clamp4(m)
                self.last_move = time.time()
                return ['mot ok']
            if c == 'stop':
                self.cons = [0]*4; self.cur = [0]*4
                self.last_move = time.time()
                return []
            if c == 'bat':
                return ['bat 7.4']
            if c == 'imu':
                return ['imu 0 0 4096 0 0 0 0']
            if c == 'bias':
                # emule la calibration firmware : le vrai biais du mock est -23 LSB sur gz
                self.gz_bias_lsb = -23.0
                return ['bias 0 0 -23 0 0 0 0.2 0.2 0.4 0.2 0.2 0.2 0.4 -2220.0 30.0 ok']
            if c == 'dist':
                return ['dist 42']
            if c == 'diag':
                return ['diag wd=0 ota_code=0 magic=ffffffff len=4294967295 crc=ffffffff slotB_crc=00000000 match=0']
            if c == 'status':
                return ['status uptime_s=123 wifi=sta ssid=MockNet ip=192.168.1.59 rssi=-52 bat=7.4 temp_c=25.0 tilt=0 lockout=0 ota=none']
            if c == 'i2cr' and len(parts) >= 3:
                try:
                    adr = int(parts[1], 16); reg = int(parts[2], 0); ln = int(parts[3]) if len(parts) >= 4 else 4
                except ValueError:
                    return ['err bad_args']
                if not (0x08 <= adr <= 0x77 and 0 <= reg <= 0xFF and 1 <= ln <= 16):
                    return ['err bad_args']
                if adr == 0x26 and reg == 0x07:
                    b = bytes([0x07]) + b''.join(struct.pack('>h', v) for v in self.last_pwm)
                    data = b[1:9]
                elif adr == 0x26 and reg == 0x08:
                    data = struct.pack('>H', 74)   # 7.4 V
                else:
                    data = b'\xff' * ln
                return ['i2cr %02x %02x: %s' % (adr, reg, ' '.join('%02x' % x for x in data[:ln]))]
            if c == 'scan':
                out = ['scan_begin'] + ['pt %d 42' % a for a in range(0, 181, 10)] + ['scan_end']
                return out
            if c in ('scan_start',):
                return ['scan_begin']
            if c in ('scan_stop',):
                return ['scan_end']
            if c == 'telemetry':
                on = len(parts) >= 2 and parts[1] == '1'
                self.telemetry = on
                return ['telemetry on' if on else 'telemetry off']
            if c == 'reboot':
                return ['bye']
            if c == 'bootloader':
                return ['bootloader']
            if c == 'flash' and len(parts) >= 2:
                return ['__flash__', parts[1]]   # mode binaire gere par le serveur
            return ['err unknown']
def handle_client(conn):
    conn.sendall(b'hello\n')
    buf = b''
    flash_left = 0
    flash_crc = 0   # convention firmware (ota.c) : ok <crc> = zlib.crc32(data) standard
    stop_tl = threading.Event()
    def tl_loop():
        # flux brut 50 ms. Nouveau format 15 champs (MOCK_OLD_TL=1 -> ancien 12 champs) :
        # "tl <t_us> c0 c1 c2 c3 ax ay az gx gy gz <seq> <vbat> <temp_raw>"
        old_tl = os.environ.get('MOCK_OLD_TL', '') == '1'
        while not stop_tl.is_set():
            time.sleep(0.05)
            if sim.telemetry:
                t_us = int(time.time() * 1e6) & 0xFFFFFFFF
                with sim.lock:
                    c = sim.cur[:]
                    w = (-c[0] - c[1] + c[2] + c[3]) / 4.0
                    vx = -(c[0] + c[1] + c[2] + c[3]) / 4.0
                    sim.tl_seq += 1
                    seq = sim.tl_seq
                    gz_bias = sim.gz_bias_lsb
                    vbat = sim.vbat
                om = w / MOT_MAX * WMAX
                if vx > 0:
                    om += sim.drift
                gz = om / math.pi * 180.0 * 131.0 - 23 - gz_bias   # biais reel -23 LSB, corrige si 'bias'
                # imu synthetique : az=1g, gz = rotation reelle (+ bruit)
                with sim.lock:
                    acx, acy = sim.acc
                ax_lsb = int(acx / 9.81 * 4096)
                ay_lsb = int(acy / 9.81 * 4096)
                temp_raw = int((30.0 - 36.53) * 340)   # T=30 C
                if old_tl:
                    line = 'tl %d %d %d %d %d %d %d 4096 0 0 %d' % (t_us, c[0], c[1], c[2], c[3],
                                                                   ax_lsb, ay_lsb, int(gz))
                else:
                    line = 'tl %d %d %d %d %d %d %d 4096 0 0 %d %d %.1f %d' % (
                        t_us, c[0], c[1], c[2], c[3], ax_lsb, ay_lsb, int(gz), seq, vbat, temp_raw)
                try:
                    conn.sendall((line + '\n').encode())
                except OSError:
                    break
    threading.Thread(target=tl_loop, daemon=True).start()
    try:
        while True:
            data = conn.recv(4096)
            if not data:
                break
            if flash_left > 0:
                take = min(len(data), flash_left)
                chunk = data[:take]
                flash_crc = zlib.crc32(chunk, flash_crc)
                flash_left -= take
                if flash_left == 0:
                    conn.sendall(('ok %08x\n' % (~flash_crc & 0xFFFFFFFF)).encode())
                if len(data) > take:
                    buf += data[take:]
                continue
            buf += data
            while b'\n' in buf:
                line, buf = buf.split(b'\n', 1)
                line = line.decode(errors='replace').strip()
                if line.endswith('\r'): line = line[:-1]
                if not line: continue
                resp = sim.cmd(line)
                for r in resp:
                    if r == '__flash__':
                        flash_left = int(resp[1])
                        flash_crc = 0xFFFFFFFF
                        conn.sendall(b'ready\n')
                    else:
                        conn.sendall((r + '\n').encode())
                if resp == ['bye'] or resp == ['bootloader']:
                    conn.close(); return
    except OSError:
        pass
    stop_tl.set()
    try: conn.close()
    except Exception: pass
sim = Sim()
srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(('0.0.0.0', PORT))
srv.listen(4)
print('mock_rover up port %d' % PORT, flush=True)
while True:
    c, a = srv.accept()
    print('client', a, flush=True)
    threading.Thread(target=handle_client, args=(c,), daemon=True).start()
