import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A
print('calib: drift=%.2f dps vmax=%.2f wmax=%.2f' % (A.DRIFT_DPS, A.VMAX, A.WMAX))
r = A.Rover('192.168.1.59', lambda m: None)
r.send('ping'); assert r.line(2) == 'pong'
r.send('speed 20'); r.line(2)
r.send('telemetry 1'); r.line(2)
m = A.Mapper()
def run(trim):
    m.reset()
    r.send('move 100 0 %d' % trim)
    t0 = time.time()
    while time.time() - t0 < 1.5:
        for l in r.lines(0.2):
            if l.startswith('tl '):
                m.feed_line(l)
    r.send('stop')
    for l in r.lines(0.8):
        if l.startswith('tl '):
            m.feed_line(l)
    return m.th, math.hypot(m.x, m.y)
# trim calcule comme dans l'app : w_comp = -drift / (speed/100*WMAX) * 100
speed = 20
w_comp = int(round(-math.radians(A.DRIFT_DPS) / ((speed/100.0)*A.WMAX) * 100))
print('w_comp =', w_comp)
th0, d0 = run(0)
th1, d1 = run(w_comp)
print('sans trim: dth=%+.2f deg  dist=%.3f m' % (math.degrees(th0), d0))
print('avec trim: dth=%+.2f deg  dist=%.3f m' % (math.degrees(th1), d1))
r.send('telemetry 0'); r.line(2)
r.close()
ok = abs(th1) < abs(th0) or abs(math.degrees(th1)) < 3
print('RESULTAT:', 'OK - roule droit avec trim' if ok else 'A AJUSTER')
