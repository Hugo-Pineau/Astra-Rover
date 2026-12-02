import subprocess, sys, time, math
sys.path.insert(0, r'C:\temp')
import tkinter as tk
import rover_app as A

proc = subprocess.Popen([sys.executable, r'C:\temp\mock_rover.py', '4245'],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(1.2)

root = tk.Tk()
app = A.App(root)
orig = A.Rover.__init__
A.Rover.__init__ = lambda self, ip, log, port=4242: orig(self, ip, log, port=4245)
app.ip_var.set('127.0.0.1')
app.connect()
root.update(); time.sleep(0.4); root.update()
assert app.r and app.r.alive, 'pas connecte'
app.send('telemetry 1')
app.send('speed 25'); app.send('speed 25')

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

# chemin : 0.3 m devant puis 0.3 m a droite (y-)
app.path = [(0.3, 0.0), (0.3, -0.3)]
app.path_idx = 0
app.path_active = True
app.path_btn.configure(text='Stop chemin')
root.after(100, app.follow_tick)

t0 = time.time()
while app.path_active and time.time() - t0 < 60:
    root.update()
    for l in list(app.r.q.queue):
        pass
    # draine les tl pour le mapper
    try:
        while True:
            k, v = app.r.q.get_nowait()
            if k == 'line' and v.startswith('tl '):
                app.mapper.feed_line(v, app.speed_var.get())
    except Exception:
        pass
    time.sleep(0.02)
root.update()
m = app.mapper
print('pose finale:', m.pose_line())
check('chemin termine', not app.path_active)
check('waypoint final ~atteint (0.3, -0.3)', math.hypot(m.x - 0.3, m.y + 0.3) < 0.12,
      'dist=%.3f' % math.hypot(m.x - 0.3, m.y + 0.3))
check('2 waypoints passes', app.path_idx >= 2, 'idx=%d' % app.path_idx)

app.disconnect()
root.destroy()
proc.terminate()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
