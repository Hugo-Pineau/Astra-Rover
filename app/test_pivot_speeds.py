import sys, time, math, json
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

def pivot_and_measure(speed):
    r.send('speed %d' % speed); r.line(2)
    rate = A.rot_rate_dps(speed)
    dt = 90.0 / rate
    lines = []
    r.send('move 0 0 100')
    t0 = last = time.time()
    while time.time() - t0 < dt:
        if time.time() - last > 0.7:
            r.send('move 0 0 100'); last = time.time()
        lines += [l for l in r.lines(0.1) if l.startswith('tl ')]
    r.send('stop')
    lines += [l for l in r.lines(1.0) if l.startswith('tl ')]
    th = 0.0; lastt = None
    for l in lines:
        p = l.split(); t = int(p[1]); gz = int(p[11])
        if lastt is not None:
            d = (t - lastt) / 1e6
            if d < 0: d += 2**32 / 1e6
            if 0 < d <= 1.0:
                th += math.radians((gz + 23) / 131.0) * d
        lastt = t
    return dt, math.degrees(th)

for speed in (20, 40):
    dt, th = pivot_and_measure(speed)
    print('speed %d: duree %.2f s -> angle reel (gyro) = %.1f deg (cible 90)' % (speed, dt, abs(th)))
r.send('telemetry 0'); r.line(2)
r.close()
