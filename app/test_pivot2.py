import sys, time, math, json
sys.path.insert(0, r'C:\temp')
import rover_app as A

SPEED = 20
r = A.Rover('192.168.1.59', lambda m: None)
r.send('telemetry 0')
for l in r.lines(0.6):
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

# pivot 90 deg avec la duree estimee courante
dt90 = math.radians(90) / ((SPEED/100.0) * A.WMAX)
print('duree estimee: %.2f s (wmax=%.2f)' % (dt90, A.WMAX))
t0 = last = time.time()
while time.time() - t0 < dt90:
    if time.time() - last > 0.8:
        r.send('move 0 0 100')
        last = time.time()
    for l in r.lines(0.12):
        if l.startswith('tl '):
            m.feed_line(l)
r.send('stop')
for l in r.lines(1.0):
    if l.startswith('tl '):
        m.feed_line(l)
th = math.degrees(m.th)
print('pivot: th = %.1f deg (cible -90 si w>0 = droite)' % th)
# correction wmax : l'angle reel mesure vient du gyro ; la duree envoyee etait dt90.
# si le rover a vraiment tourne de th deg en dt90 s a speed 20 :
wmax_mes = abs(math.radians(th)) / dt90 * 100.0 / SPEED
print('wmax mesure = %.2f (calib %.2f)' % (wmax_mes, A.WMAX))
json.dump({'pose': {'x': m.x, 'y': m.y, 'th': m.th}, 'traj': list(m.traj),
           'calib': {'drift_dps': A.DRIFT_DPS, 'vmax': A.VMAX, 'wmax': A.WMAX},
           'th_deg': th, 'wmax_mes': wmax_mes},
          open(r'C:\temp\traj_export.json', 'w'), indent=2)
print('export ecrit')
r.send('telemetry 0'); r.line(2)
r.close()
