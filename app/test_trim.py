import sys, time, math
sys.path.insert(0, r'C:\temp')
import tkinter as tk
import rover_app as A
print('calib chargee: drift_dps=%.2f vmax=%.2f wmax=%.2f' % (A.DRIFT_DPS, A.VMAX, A.WMAX))
A.WMAX = 1.0   # le mock a WMAX=1.0 (le vrai rover ~6.9) : on simule avec la constante du mock
A.VMAX = 0.5
A.DRIFT_DPS = 8.0   # mock lance avec MOCK_DRIFT_DPS=8

root = tk.Tk()
app = A.App(root)
orig = A.Rover.__init__
A.Rover.__init__ = lambda self, ip, log, port=4242: orig(self, ip, log, port=4243)
app.ip_var.set('127.0.0.1')
app.connect()
root.update(); time.sleep(0.5); root.update()
assert app.r and app.r.alive
app.send('telemetry 1')
app.speed_var.set(20)
app.send('speed 20')

# run SANS trim : th derive
t0 = m0 = app.mapper.th
app.send('move 100 0 0')
while time.time() - t0 < 1.5:
    root.update(); time.sleep(0.05)
app.send('stop')
time.sleep(0.5)
for l in app.r.lines(0.5):
    if l.startswith('tl '):
        app.mapper.feed_line(l)
th_sans = app.mapper.th - m0
print('sans trim : dth = %+.1f deg' % math.degrees(th_sans))

# run AVEC trim (send_move applique la compensation)
app.mapper.reset()
t0 = time.time()
app.send_move(100, 0, 0)   # applique DRIFT_DPS
while time.time() - t0 < 1.5:
    root.update(); time.sleep(0.05)
app.send('stop')
for l in app.r.lines(0.8):
    if l.startswith('tl '):
        app.mapper.feed_line(l)
th_avec = app.mapper.th
print('avec trim : dth = %+.1f deg' % math.degrees(th_avec))
ok = abs(math.degrees(th_sans)) > 8 and abs(math.degrees(th_avec)) < abs(math.degrees(th_sans)) * 0.2
print('RESULTAT:', 'OK' if ok else 'ECHEC')
app.disconnect(); root.destroy()
sys.exit(0 if ok else 1)
