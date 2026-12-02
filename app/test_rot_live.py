import sys, time, math
sys.path.insert(0, r'C:\temp')
import rover_app as A

r = A.Rover('192.168.1.59', lambda m: None)
r.send('ping'); assert r.line(2) == 'pong'
r.send('speed 30'); r.line(2)
r.send('telemetry 1'); print('telemetry:', r.line(2))

for w, duree in [(60, 2.0), (100, 3.0)]:
    r.send('move 0 0 %d' % w)
    t0 = time.time()
    gzs = []
    while time.time() - t0 < duree:
        for l in r.lines(0.3):
            if l.startswith('tl '):
                gzs.append(int(l.split()[11]))
    r.send('stop')
    time.sleep(0.3)
    r.lines(0.5)
    th = 0.0
    # re-integre proprement depuis le flux collecte
    print('w=%d duree=%.0fs: %d samples tl, gz min=%d max=%d moy=%.0f' % (
        w, duree, len(gzs), min(gzs) if gzs else 0, max(gzs) if gzs else 0,
        sum(gzs)/len(gzs) if gzs else 0))
r.send('telemetry 0'); r.line(2)

# integration complete avec Mapper
r.send('telemetry 1'); r.line(2)
m = A.Mapper()
r.send('move 0 0 100')
t0 = time.time()
while time.time() - t0 < 3.0:
    for l in r.lines(0.2):
        if l.startswith('tl '):
            m.feed_line(l)
r.send('stop')
for l in r.lines(1.0):
    if l.startswith('tl '):
        m.feed_line(l)
r.send('telemetry 0'); r.line(2)
print('spin 3 s w=100 speed 30 -> th = %.1f deg (attendu ~%.0f deg si WMAX=1.5 rad/s)' % (
    math.degrees(m.th), math.degrees(1.0 * 0.30 * 1.5 * 3)))
r.close()
