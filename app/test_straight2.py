import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A
r = A.Rover('192.168.1.59', lambda m: None)
r.send('ping'); assert r.line(2) == 'pong'
r.send('speed 20'); r.line(2)
r.send('telemetry 1'); r.line(2)
m = A.Mapper()
for l in r.lines(0.4):
    if l.startswith('tl '):
        m.feed_line(l)

SPEED = 20
w_comp = int(round(math.radians(A.DRIFT_DPS) / ((SPEED/100.0)*A.WMAX) * 100))
print('drift=%.2f dps -> w_comp=%d' % (A.DRIFT_DPS, w_comp))

def run(w):
    m.reset()
    last = 0
    t0 = time.time()
    while time.time() - t0 < 0.8:
        if time.time() - last > 0.8:
            r.send('move 100 0 %d' % w)
            last = time.time()
        for l in r.lines(0.15):
            if l.startswith('tl '):
                m.feed_line(l)
    r.send('stop')
    for l in r.lines(0.6):
        if l.startswith('tl '):
            m.feed_line(l)
    return math.degrees(m.th), math.hypot(m.x, m.y)

sans = [run(0) for _ in range(2)]
avec = [run(w_comp) for _ in range(2)]
ms = sum(x[0] for x in sans) / len(sans)
ma = sum(x[0] for x in avec) / len(avec)
print('sans trim: dth = %s  moy=%+.2f' % (['%+.1f' % x[0] for x in sans], ms))
print('avec trim: dth = %s  moy=%+.2f' % (['%+.1f' % x[0] for x in avec], ma))
print('dist run ~%.3f m' % (sum(x[1] for x in sans + avec) / 8))
r.send('telemetry 0'); r.line(2)
r.close()
ok = abs(ma) < abs(ms)
print('RESULTAT:', 'OK trim ameliore (%.2f -> %.2f deg)' % (abs(ms), abs(ma)) if ok else 'trim inefficace (%.2f -> %.2f)' % (abs(ms), abs(ma)))
