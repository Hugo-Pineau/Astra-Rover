import subprocess, sys, time
sys.path.insert(0, r'C:\temp')
import rover_app as A

proc = subprocess.Popen([sys.executable, r'C:\temp\mock_rover.py', '4243'],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(1.2)

log = []
r = A.Rover('127.0.0.1', log.append, port=4243)
print('banner:', r.banner)
ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

r.send('ping'); check('ping', r.line(2) == 'pong')
r.send('speed 25'); r.line(2)
r.send('telemetry 1')
tl = r.line(2)
check('telemetry on', tl == 'telemetry on', str(tl))
# recupere le flux tl pendant le mouvement
r.send('move 100 0 0')
time.sleep(2.5)
r.send('stop')
r.send('telemetry 0')
lines = r.lines(1.5)
m = A.Mapper()
n_tl = 0
for l in lines:
    if l.startswith('tl '):
        n_tl += 1
        m.feed_line(l)
check('flux tl recu (>20 lignes)', n_tl > 20, '%d lignes tl' % n_tl)
check('pose avance (x>0.02)', m.x > 0.02, m.pose_line())
check('traj enregistree (>=2 pts)', len(m.traj) >= 2, '%d pts, fin=%s' % (len(m.traj), m.traj[-1] if m.traj else None))
# rotation
r.send('telemetry 1'); r.line(2)
r.send('move 0 0 100'); time.sleep(1.5); r.send('stop'); r.send('telemetry 0')
for l in r.lines(1.5):
    if l.startswith('tl '):
        m.feed_line(l)
check('rotation (|th|>0.05, droite -> th<0)', abs(m.th) > 0.05 and m.th < 0, m.pose_line())
# reset carte
m.reset()
check('reset', m.x == 0 and m.y == 0 and m.th == 0 and len(m.traj) == 0)
r.send('map'); check('map -> err unknown (plus sur le rover)', r.line(2) == 'err unknown')
r.close()
proc.terminate()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
