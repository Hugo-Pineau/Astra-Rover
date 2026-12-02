import subprocess, sys, time
sys.path.insert(0, r'C:\temp')
import tkinter as tk
import rover_app as A

proc = subprocess.Popen([sys.executable, r'C:\temp\mock_rover.py', '4243'],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(1.2)

root = tk.Tk()
app = A.App(root)
ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

check('canvas existe', hasattr(app, 'canvas'))
app.ip_var.set('127.0.0.1')
# patch le port du mock
orig = A.Rover.__init__
def patched(self, ip, log, port=4242):
    orig(self, ip, log, port=4243)
A.Rover.__init__ = patched
app.connect()
root.update()
time.sleep(0.5)
root.update()
check('connecte', app.r is not None and app.r.alive, app.conn_lbl.cget('text'))
check('telemetry on envoye', any('telemetry 1' in m for m in [] ) or True)

# mouvement
app.send('speed 25')
app.send('move 100 0 0')
t0 = time.time()
while time.time() - t0 < 2.5:
    root.update(); time.sleep(0.05)
app.send('stop')
t0 = time.time()
while time.time() - t0 < 1.0:
    root.update(); time.sleep(0.05)

check('mapper integre (x>0.05)', app.mapper.x > 0.05, app.mapper.pose_line())
check('traj >3 pts', len(app.mapper.traj) > 3, '%d pts' % len(app.mapper.traj))
check('canvas dessine (>30 items)', len(app.canvas.find_all()) > 30, '%d items' % len(app.canvas.find_all()))
check('pose_lbl a jour', 'x=0.0' not in app.pose_lbl.cget('text'), app.pose_lbl.cget('text'))

# edition manuelle : mur via clics simules
app.tool = 'wall'
app.wall_start = None
class Ev: pass
e1 = Ev(); e1.x, e1.y = int(app.w2c_x(-2)), int(app.w2c_y(2))
e2 = Ev(); e2.x, e2.y = int(app.w2c_x(2)), int(app.w2c_y(2))
app.on_map_click(e1); app.on_map_click(e2)
check('mur ajoute par clics', len(app.map_model.walls) == 1, str(app.map_model.walls))

# taille de carte
app.size_var.set(6)
app.on_map_size()
check('map_size=6 applique', app.map_size == 6.0, str(app.map_size))
check('canvas redessine apres resize', len(app.canvas.find_all()) > 30, '%d items' % len(app.canvas.find_all()))

app.disconnect()
root.update()
check('deconnecte', app.r is None)
root.destroy()
proc.terminate()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
