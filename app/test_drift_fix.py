import sys, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

# 1) cap = consigne moteur : rotation pure w_ch=900 -> om = 900/3600*WMAX
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
th0 = m.th
for i in range(1, 9):   # 0.4 s de rotation pure
    m.feed(i * 50000, [-900, -900, 900, 900], [0, 0, 4096, 0, 0, 0])
dth = math.degrees(m.th - th0)
cible = math.degrees(-900 / 3600.0 * A.WMAX * 0.4)
check('rotation consigne: th=%.2f deg (cible %.2f)' % (dth, cible), abs(dth - cible) < 0.5, 'th=%.3f' % dth)
# au repos, th ne bouge pas
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
for i in range(1, 21):
    m.feed(i * 50000, [0, 0, 0, 0], [0, 0, 4096, 0, 0, -23])
check('th = 0 au repos', abs(m.th) < 0.001, 'th=%.4f' % m.th)

# 2) distance = consigne x VMAX (retour premiere idee), slip uniquement en acceleration
m3 = A.Mapper()
m3.feed(0, [0, 0, 0, 0], None)
m3.feed(100000, [-900] * 4, [int(0.8 * (4096.0/9.81)), 0, 4096, 0, 0, 0])  # demarrage avec mouvement
for i in range(2, 11):
    m3.feed(i * 100000, [-900] * 4, [0, 0, 4096, 0, 0, 0])  # croisiere
x_att = 900 / 3600.0 * A.VMAX
check('croisiere: x=consigne (slip 1.0)', m3.slip == 1.0 and abs(m3.x - x_att) < 0.05,
      'slip=%.2f x=%.3f attendu %.3f' % (m3.slip, m3.x, x_att))
m4 = A.Mapper()
m4.feed(0, [0, 0, 0, 0], None)
m4.feed(100000, [-900] * 4, [0, 0, 4096, 0, 0, 0])   # 1er pas brutal, a=0
check('patinage au demarrage -> slip 0.3', m4.slip == 0.3, 'slip=%.2f' % m4.slip)

print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
