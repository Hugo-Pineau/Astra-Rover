import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

SPEED = 20
LEG = 0.3
r = A.Rover('192.168.1.59', lambda m: None)
r.send('telemetry 0')
for l in r.lines(0.8):
    pass
for _ in range(5):
    r.send('ping')
    if r.line(2) == 'pong':
        break
r.send('speed %d' % SPEED); r.line(2)
r.send('telemetry 1'); r.line(2)
m = A.Mapper()
for l in r.lines(0.4):
    if l.startswith('tl '):
        m.feed_line(l)
w_comp = int(round(math.radians(A.DRIFT_DPS) / ((SPEED/100.0)*A.WMAX) * 100))
print('drift_calib=%.2f dps -> w_comp=%d  vmax=%.3f' % (A.DRIFT_DPS, w_comp, A.VMAX))

def go(send, stop_cond, max_t):
    t0 = last = time.time()
    while time.time() - t0 < max_t:
        if time.time() - last > 0.8:
            send(); last = time.time()
        for l in r.lines(0.12):
            if l.startswith('tl '):
                m.feed_line(l)
        if stop_cond():
            break
    r.send('stop')
    for l in r.lines(0.6):
        if l.startswith('tl '):
            m.feed_line(l)

m.reset()
go(lambda: r.send('move 100 0 %d' % w_comp), lambda: m.x >= LEG, 12)
print('leg1 (avant 0.3 m): %s' % m.pose_line())
dt90 = math.radians(90) / ((SPEED/100.0) * A.WMAX) * 0.9
go(lambda: r.send('move 0 0 100'), lambda: False, dt90)
print('pivot 90:          %s' % m.pose_line())
go(lambda: r.send('move 100 0 %d' % w_comp), lambda: abs(m.y) >= LEG or m.x < 0, 12)
print('leg2 (0.3 m):      %s' % m.pose_line())
print('L attendu: x=%.2f y=-%.2f th=-90deg' % (LEG, LEG))
print('erreur: dx=%+.3f dy=%+.3f dth=%+.1f deg' % (m.x - LEG, m.y + LEG, math.degrees(m.th) + 90))
r.send('telemetry 0'); r.line(2)
r.close()
