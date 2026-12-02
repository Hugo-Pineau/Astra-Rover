import sys, math
sys.path.insert(0, r'C:\temp')
from collections import deque
import rover_app as A

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

M = A.LSB_ACC / A.G_ACC   # LSB par m/s^2
G = A.G_ACC

def frame(t_us, c, a=(0, 0, 4096), g=(0, 0, 0)):
    return (t_us, list(c), list(a), list(g))

def run_scenario(det, events):
    """events: list of (t_us, c, a, g). Returns list of triggers."""
    trig = []
    for t_us, c, a, g in events:
        if det.check(t_us, c, a[0], a[1], a[2], g[0], g[1], g[2]):
            trig.append(t_us)
    return trig

# --- calibration au repos (2 s, consigne nulle)
det = A.CollisionDetector()
ev = [frame(i * 50000, [0, 0, 0, 0], a=(30, -20, 4096), g=(5, -3, -23)) for i in range(40)]
run_scenario(det, ev)
check('calibration biais apres 2 s au repos', det.calibrated, 'bias_a=%s' % det.bias_a)

# --- 1) acceleration franche commandee : consigne passe a -900, ax positif croissant
t = 3000000
ev = []
for i in range(20):
    t += 50000
    c = [-900] * 4 if i >= 2 else [0] * 4
    det.on_move(100 if i >= 2 else 0, 0, 0, t / 1e6)
    a = (int(3.0 * M), 0, 4096) if i >= 2 else (30, -20, 4096)
    ev.append(frame(t, c, a=a))
trig = run_scenario(det, ev)
check('acceleration franche -> AUCUN choc', trig == [], str(trig))

# --- 2) freinage commande (consigne avant -> arret) : decel negative mais masque 0.5 s
t += 50000
det.on_move(0, 0, 0, t / 1e6)
ev = [frame(t + (i + 1) * 50000, [0] * 4, a=(int(-2.0 * M), 0, 4096)) for i in range(6)]
trig = run_scenario(det, ev)
check('freinage commande (masque 0.5 s) -> aucun choc', trig == [], str(trig))

# --- 3) pic de vibration isole (1 trame a 8 m/s^2) en mouvement etabli
t = 6000000
det.on_move(100, 0, 0, t / 1e6)
ev = []
for i in range(20):
    t += 50000
    a = (int(8.0 * M), 0, 4096) if i == 10 else (int(0.5 * M), 0, 4096)
    ev.append(frame(t, [-900] * 4, a=a))
trig = run_scenario(det, ev)
check('pic vibration isole -> aucun choc (mediane/confirmation)', trig == [], str(trig))

# --- 4) vrai choc : jerk enorme + amag > seuil, 3 trames consecutives
t = 8000000
ev = []
for i in range(10):
    t += 50000
    if i in (4, 5, 6):
        a = (int(-12.0 * M), 0, 4096)   # choc frontal : -12 m/s^2
    else:
        a = (int(0.5 * M), 0, 4096)
    ev.append(frame(t, [-900] * 4, a=a))
trig = run_scenario(det, ev)
check('vrai choc frontal -> detecte', len(trig) == 1, str(trig))

# --- 5) refractaire : un 2e choc juste apres -> ignore
t = trig[0] if trig else 8000000
ev = []
for i in range(6):
    t += 50000
    a = (int(-12.0 * M), 0, 4096) if i in (1, 2, 3) else (int(0.5 * M), 0, 4096)
    ev.append(frame(t, [-900] * 4, a=a))
trig2 = run_scenario(det, ev)
check('choc pendant refractaire 2 s -> ignore', trig2 == [], str(trig2))

print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
