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

def spin(speed, w, dur):
    r.send('speed %d' % speed); r.line(2)
    m = A.Mapper()
    for l in r.lines(0.3):
        if l.startswith('tl '):
            m.feed_line(l)
    m.reset()
    t0 = last = time.time()
    while time.time() - t0 < dur:
        if time.time() - last > 0.7:
            r.send('move 0 0 %d' % w)
            last = time.time()
        for l in r.lines(0.1):
            if l.startswith('tl '):
                m.feed_line(l)
    r.send('stop')
    for l in r.lines(0.8):
        if l.startswith('tl '):
            m.feed_line(l)
    th = math.degrees(m.th)
    rate = abs(th) / dur
    return th, rate

for speed in (20, 40):
    th, rate = spin(speed, 100, 2.0)
    wmax = math.radians(rate) * 100.0 / speed
    print('speed %d: th=%.1f deg en 2 s -> rate=%.0f dps -> wmax=%.2f rad/s' % (speed, th, rate, wmax))
r.send('telemetry 0'); r.line(2)
r.close()
