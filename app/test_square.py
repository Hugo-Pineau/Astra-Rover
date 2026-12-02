import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

SPEED = 20
LEG = 0.3
r = A.Rover('192.168.1.59', lambda m: None)
r.send('ping'); assert r.line(2) == 'pong'
r.send('speed %d' % SPEED); r.line(2)
r.send('telemetry 1'); r.line(2)
m = A.Mapper()
for l in r.lines(0.4):
    if l.startswith('tl '):
        m.feed_line(l)
w_comp = int(round(math.radians(A.DRIFT_DPS) / ((SPEED/100.0)*A.WMAX) * 100))
print('drift_calib=%.2f dps -> w_comp=%d, vmax=%.3f' % (A.DRIFT_DPS, w_comp, A.VMAX))

def go(cmd_fn, stop_cond, max_t=15):
    t0 = last = time.time()
    while time.time() - t0 < max_t:
        if time.time() - last > 0.8:
            cmd_fn()
            last = time.time()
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
x0 = m.x
for leg in range(4):
    go(lambda: r.send('move 100 0 %d' % w_comp),
       lambda: abs(m.x - x0) >= LEG if leg % 2 == 0 else abs(m.y) >= LEG, 12)
    x0 = m.x if leg % 2 == 0 else x0
    # pivot 90 deg : duree = pi/2 / (speed/100*WMAX)
    dt90 = math.radians(90) / ((SPEED/100.0) * A.WMAX)
    go(lambda: r.send('move 0 0 100'), lambda: False, dt90)
    print('leg %d: pose %s' % (leg + 1, m.pose_line()))

print('fermeture: dx=%.3f dy=%.3f dth=%.1f deg (cible 0,0,0)' % (
    m.x, m.y, math.degrees(m.th)))
# distance totale parcourue vs 4*LEG
per = sum(math.hypot(m.traj[i][0]-m.traj[i-1][0], m.traj[i][1]-m.traj[i-1][1])
          for i in range(1, len(m.traj)))
print('perimetre trace: %.3f m (cible %.1f)' % (per, 4 * LEG))
r.send('telemetry 0'); r.line(2)
r.close()
