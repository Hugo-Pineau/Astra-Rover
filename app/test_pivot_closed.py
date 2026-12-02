import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

r = A.Rover('192.168.1.59', lambda m: None)
r.send('telemetry 0')
for l in r.lines(0.6):
    pass
for _ in range(5):
    r.send('ping')
    if r.line(2) == 'pong':
        break
r.send('telemetry 1'); r.line(2)

def pivot_closed(speed):
    """Replique l'algo de l'app: move w=100, stop quand le gyro atteint 90 deg."""
    r.send('speed %d' % speed); r.line(2)
    th = 0.0; lastt = None
    r.send('move 0 0 100')
    t0 = last = time.time()
    while time.time() - t0 < 5.0:
        if time.time() - last > 0.7:
            r.send('move 0 0 100'); last = time.time()
        for l in r.lines(0.08):
            if l.startswith('tl '):
                p = l.split(); t = int(p[1]); gz = int(p[11])
                if lastt is not None:
                    d = (t - lastt) / 1e6
                    if d < 0: d += 2**32 / 1e6
                    if 0 < d <= 1.0:
                        th += math.radians((gz + 23) / 131.0) * d
                lastt = t
        rate = A.rot_rate_dps(speed)
        if abs(math.degrees(th)) >= 90 - rate * 0.27:
            break
    r.send('stop')
    for l in r.lines(0.8):
        p = l.split()
        if l.startswith('tl '):
            t = int(p[1]); gz = int(p[11])
            if lastt is not None:
                d = (t - lastt) / 1e6
                if d < 0: d += 2**32 / 1e6
                if 0 < d <= 1.0:
                    th += math.radians((gz + 23) / 131.0) * d
            lastt = t
    return math.degrees(th)

for speed in (20, 30, 40):
    th = pivot_closed(speed)
    print('pivot ferme gyro speed %d -> %.1f deg (cible 90)' % (speed, abs(th)))
r.send('telemetry 0'); r.line(2)
r.close()
