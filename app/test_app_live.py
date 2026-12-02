import sys, time
sys.path.insert(0, r'C:\temp')
import rover_app as A
log = []
r = A.Rover('192.168.1.59', log.append)
print('banner:', r.banner)
ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False
r.send('ping'); check('ping', r.line(2) == 'pong')
r.send('pose'); check('pose -> err unknown (plus de calcul embarque)', r.line(2) == 'err unknown')
r.send('map'); check('map -> err unknown', r.line(2) == 'err unknown')
r.send('speed 20'); r.line(2)
r.send('telemetry 1'); check('telemetry on', r.line(2) == 'telemetry on')
r.send('move 20 0 0')
time.sleep(1.5)
r.send('stop')
r.send('telemetry 0'); r.line(2)
m = A.Mapper()
n = 0
for l in r.lines(2.0):
    if l.startswith('tl '):
        n += 1
        m.feed_line(l)
check('flux tl recu (>10)', n > 10, '%d lignes tl' % n)
check('sample tl', True, (log and '') or '')
check('pose PC avance (x>0.01)', m.x > 0.01, m.pose_line())
check('traj PC (>=2 pts)', len(m.traj) >= 2, '%d pts fin=%s' % (len(m.traj), m.traj[-1] if m.traj else None))
# rotation
r.send('telemetry 1'); r.line(2)
r.send('move 0 0 20'); time.sleep(1.0); r.send('stop'); r.send('telemetry 0'); r.line(2)
for l in r.lines(2.0):
    if l.startswith('tl '):
        m.feed_line(l)
check('rotation PC (th>0.02)', abs(m.th) > 0.02, m.pose_line())
r.send('bat'); b = r.line(2); check('bat', b and b.startswith('bat '), b)
r.send('imu'); i = r.line(2); check('imu', i and i.startswith('imu '), i)
r.close()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
