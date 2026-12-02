import sys, math
sys.path.insert(0, r'C:\temp')
import tkinter as tk
import rover_app as A

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

# --- MapModel seul
mm = A.MapModel()
mm.add_wall((1.0, -5.0), (1.0, 5.0))     # mur vertical x=1
mm.add_obstacle(-2.0, 0.0, 0.10)
d, ex, ey = mm.nearest(0.0, 0.0)
check('nearest = mur a 1.0 m', abs(d - 1.0) < 1e-9, 'd=%.3f' % d)
d, _, _ = mm.nearest(-1.5, 0.0)
check('nearest = obstacle a 0.4 m', abs(d - 0.4) < 1e-9, 'd=%.3f' % d)
check('remove_near', mm.remove_near(-2.0, 0.0) and len(mm.obstacles) == 0)
mm.clear(); check('clear', not mm.elements())

# --- gate_move via App (Tk dispo)
root = tk.Tk()
app = A.App(root)
app.map_model.add_wall((1.0, -5.0), (1.0, 5.0))
app.mapper.reset()

# rover en (0,0) th=0, avance (vx=100) : mur a 1.0 m -> pas de gating (>0.6)
vx, vy, w, why = app.gate_move(100, 0, 0)
check('loin: pas de gate', vx == 100 and why is None, str((vx, why)))

# rover en (0.5,0) : d=0.5 -> ralenti
app.mapper.x = 0.5
vx, vy, w, why = app.gate_move(100, 0, 0)
f = (0.5 - 0.25) / (0.6 - 0.25)
check('ralenti a 0.5 m', vx == int(100 * f) and why and 'ralenti' in why, str((vx, why)))

# rover en (0.85,0) : d=0.15 -> bloque
app.mapper.x = 0.85
vx, vy, w, why = app.gate_move(100, 0, 0)
check('stop a 0.15 m', vx == 0 and vy == 0 and 'STOP' in why, str((vx, vy, w, why)))

# rotation seule autorisee meme proche du mur
vx, vy, w, why = app.gate_move(0, 0, 100)
check('rotation libre pres du mur', w == 100, str((vx, vy, w)))

# recul (s'eloigne du mur) : pas de gate
vx, vy, w, why = app.gate_move(-100, 0, 0)
check('recul libre', vx == -100 and why is None, str((vx, why)))

# mur de l'autre cote + rotation 180 deg : avancer (vx=100, th=pi) va vers -x
app.map_model.clear()
app.map_model.add_wall((-1.0, -5.0), (-1.0, 5.0))
app.mapper.reset(); app.mapper.x = -0.5; app.mapper.th = math.pi
vx, vy, w, why = app.gate_move(100, 0, 0)
check('th=pi : avance vers le mur en -x -> gate', why is not None and vx != 100, str((vx, why)))

# obstacle circulaire
app.map_model.clear()
app.map_model.add_obstacle(0.5, 0.0, 0.10)
app.mapper.reset(); app.mapper.x = 0.0; app.mapper.th = 0.0
d, _, _ = app.map_model.nearest(0.0, 0.0)
check('obstacle: d = 0.5-0.1 = 0.4', abs(d - 0.4) < 1e-9, 'd=%.3f' % d)
vx, vy, w, why = app.gate_move(100, 0, 0)
check('obstacle a 0.4 m -> ralenti', why and 'ralenti' in why and 0 < vx < 100, str((vx, why)))

# conversion monde<->canvas
app.CW = app.CH = 620
app.map_size = 10.0
x, y = app.c2w(app.w2c_x(3.0), app.w2c_y(-2.0))
check('w2c/c2w aller-retour', abs(x - 3.0) < 1e-6 and abs(y + 2.0) < 1e-6, '(%.3f, %.3f)' % (x, y))
# taille de carte réglable
app.map_size = 4.0
x, y = app.c2w(app.w2c_x(1.5), app.w2c_y(-1.5))
check('map_size=4 : coins a ±2 m', abs(x - 1.5) < 1e-6 and abs(y + 1.5) < 1e-6, '(%.3f, %.3f)' % (x, y))
x, y = app.c2w(10, 10)
check('map_size=4 : clamp au coin (-2,-2)... x=-2', abs(x + 2.0) < 1e-6, 'x=%.3f' % x)
app.map_size = 10.0
# sens gauche/droite : q=gauche -> vy=-100, d=droite -> vy=+100 (firmware: vy>0 = droite)
check('DIRS q=gauche vy<0', A.DIRS['q'][1] < 0, str(A.DIRS['q']))
check('DIRS d=droite vy>0', A.DIRS['d'][1] > 0, str(A.DIRS['d']))
# gate lateral : rover en (0,0) th=0, obstacle en (0,-0.5) (a droite physique), move droite (vy=100)
app.map_model.clear()
app.map_model.add_obstacle(0.0, -0.5, 0.10)
app.mapper.reset()
vx, vy, w, why = app.gate_move(0, 100, 0)   # droite -> monde -y -> vers l'obstacle
check('droite vers obstacle -> gate', why is not None and vy != 100, str((vx, vy, w, why)))
vx, vy, w, why = app.gate_move(0, -100, 0)  # gauche -> s'eloigne
check('gauche (loin de l obstacle) -> libre', vy == -100 and why is None, str((vy, why)))
# Mapper fallback consigne (imu=None) : droite (vy_cmd=+100) -> canaux (900,-900,-900,900) -> y diminue
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
m.feed(100000, [900, -900, -900, 900], None)
check('fallback: droite -> y diminue', m.y < 0, 'y=%.4f' % m.y)
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
m.feed(100000, [-900, 900, 900, -900], None)
check('fallback: gauche -> y augmente', m.y > 0, 'y=%.4f' % m.y)
# Mapper distance = consigne x VMAX : canaux -900 (vx_ch=900) x 1 s -> x = 900/3600*VMAX
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
m.feed(100000, [-900] * 4, [int(0.8 * (4096.0 / 9.81)), 0, 4096, 0, 0, 0])  # 1er pas avec mouvement
for i in range(2, 11):   # puis croisiere
    m.feed(i * 100000, [-900] * 4, [0, 0, 4096, 0, 0, 0])
x_attendu = 900 / 3600.0 * A.VMAX * 0.97   # 1er pas a slip ~1 apres mouvement
check('distance consigne: x=%.3f attendu %.3f' % (m.x, x_attendu), abs(m.x - x_attendu) < 0.05, 'x=%.3f' % m.x)
# slip en acceleration : 1er pas brutal, IMU ne suit pas -> slip 0.3
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
m.feed(100000, [-900] * 4, [0, 0, 4096, 0, 0, 0])
check('demarrage brutal sans accel IMU -> slip 0.3', m.slip == 0.3, 'slip=%.2f' % m.slip)
# croisiere (consigne constante) -> slip 1.0 meme si accel IMU nulle
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
m.feed(100000, [-900] * 4, [int(0.8 * (4096.0/9.81)), 0, 4096, 0, 0, 0])  # 1er pas: mouvement
for i in range(2, 11):
    m.feed(i * 100000, [-900] * 4, [0, 0, 4096, 0, 0, 0])  # croisiere
check('croisiere: slip reste 1.0', m.slip == 1.0, 'slip=%.2f x=%.3f' % (m.slip, m.x))
# rotation via consigne : w_ch=900 -> om = 900/3600*WMAX, 0.4 s
m2 = A.Mapper()
m2.feed(0, [0, 0, 0, 0], None)
m2.feed(400000, [-900, -900, 900, 900], [0, 0, 4096, 0, 0, 0])
cible = -900 / 3600.0 * A.WMAX * 0.4
check('Mapper: rotation consigne 0.4 s -> th=%.4f rad (cible %.4f)' % (m2.th, cible), abs(m2.th - cible) < 0.005, 'th=%.4f' % m2.th)

root.destroy()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
