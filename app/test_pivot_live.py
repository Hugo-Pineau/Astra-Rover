import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

r = A.Rover('192.168.1.59', lambda m: None)
r.send('ping'); assert r.line(2) == 'pong'
r.send('speed 30'); r.line(2)
r.send('telemetry 1'); r.line(2)
m = A.Mapper()

def spin(duree):
    r.send('move 0 0 100')
    t0 = time.time()
    while time.time() - t0 < duree:
        for l in r.lines(0.2):
            if l.startswith('tl '):
                m.feed_line(l)
    r.send('stop')
    for l in r.lines(0.8):
        if l.startswith('tl '):
            m.feed_line(l)

# duree estimee pour 90 deg a speed 30 : om = 0.30*WMAX
dt90 = math.radians(90) / (0.30 * A.WMAX)
print('duree estimee pour 90 deg: %.2f s' % dt90)
spin(dt90)
print('pivot 90 -> th = %.1f deg  (cible 90)' % math.degrees(m.th))
ok = abs(math.degrees(m.th) - 90) < 25
spin(dt90)  # ~180 au total
print('pivot 180 -> th = %.1f deg (cible ~180)' % math.degrees(m.th))
ok = ok and abs(math.degrees(m.th) - 180) < 40
r.send('telemetry 0'); r.line(2)
r.close()
print('RESULTAT:', 'OK' if ok else 'A AJUSTER')
