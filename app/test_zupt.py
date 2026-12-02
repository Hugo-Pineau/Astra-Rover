import sys, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

LSB = 4096.0 / 9.81
# 1) ZUPT : a l'arret (consigne 0), aucune distance integree meme avec bruit accel
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
for i in range(1, 11):
    m.feed(i * 50000, [0, 0, 0, 0], [int(0.5 * LSB), int(-0.4 * LSB), 4096, 0, 0, -23])
check('ZUPT: x,y figes a l arret', m.x == 0 and m.y == 0, 'x=%.4f y=%.4f' % (m.x, m.y))
check('imu present mais gyro ignore (cap = consigne)', m.th == 0, 'th=%.4f' % m.th)

# 2) deadband : petite consigne -> pas de mouvement
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
# vx_ch = 100 -> v = 100/3600*VMAX ~ 0.035 < V_DEAD? VMAX=1.27 -> 0.035 > 0.03... prenons 50
for i in range(1, 11):
    m.feed(i * 100000, [-50] * 4, [0, 0, 4096, 0, 0, 0])
v_att = 50 / 3600.0 * A.VMAX
check('deadband: v=%.3f < 0.03 -> x=0' % v_att, m.x == 0, 'x=%.4f' % m.x)

# 3) stall : consigne forte, accel ~0 -> slip 0 apres 0.3 s, distance reduite
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
for i in range(1, 11):   # 1 s a vx_ch=900, accel 0
    m.feed(i * 100000, [-900] * 4, [0, 0, 4096, 0, 0, 0])
x_slip = m.x
v_full = 900 / 3600.0 * A.VMAX
# attendu: 0.3 s a slip 1.0 puis 0.7 s a slip 0 -> x = v*(0.3 + 0.7*0) = 0.3*v... (1er pas slip 0.3 aussi)
print('stall: x=%.3f, v_full=%.3f, slip=%.2f' % (x_slip, v_full, m.slip))
check('stall: slip passe a 0 et x reduit', m.slip == 0.0 and x_slip < v_full * 0.5, 'x=%.3f < %.3f' % (x_slip, v_full * 0.5))

# 4) croisiere normale : consigne constante, accel mesuree -> slip 1.0, distance pleine
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
for i in range(1, 11):
    m.feed(i * 100000, [-900] * 4, [int(0.8 * LSB), 0, 4096, 0, 0, 0])  # accel mesuree
check('croisiere avec accel: slip 1.0', m.slip == 1.0, 'slip=%.2f' % m.slip)
check('croisiere: x pleine (~v)', abs(m.x - v_full) < 0.06, 'x=%.3f attendu %.3f' % (m.x, v_full))

print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
