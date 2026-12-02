import sys, time
sys.path.insert(0, r'C:\temp')
import tkinter as tk
import rover_app as A

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

root = tk.Tk()
app = A.App(root)

# calibration du detecteur : 45 trames au repos (~2.25 s a 20 Hz, consigne nulle)
for i in range(45):
    app.check_collision('tl %d 0 0 0 0 100 50 4096 0 0 0' % (1000 * (i + 1)))

# pas de collision au repos / faible accel
app.last_move = (100, 0, 0)
app.check_collision('tl 100000 0 0 0 0 100 50 4096 0 0 0')   # a = 0.14 m/s^2
check('pas de collision sous le seuil', app._avoiding is False)

# pic d'accel pendant mouvement -> recul inverse 0.5 s (2 trames pour confirmer)
# choc frontal = deceleration brutale opposee a la consigne (dot < seuil)
sent = []
app.send = lambda c: sent.append(c) or True
app.det.last_move = (100, 0, 0)   # comme det.on_move pendant la conduite
for t in (200000, 200050, 200100):
    app.check_collision('tl %d 0 0 0 0 -12000 0 4096 0 0 0' % t)  # a = -29 m/s^2
check('collision detectee', app._avoiding is True)
check('consigne inversee envoyee', sent and sent[0] == 'move -100 0 0', str(sent))
# stop apres 0.5 s (simule le timer)
root.update()
t0 = time.time()
while time.time() - t0 < 1.0 and len(sent) < 2:
    root.update(); time.sleep(0.05)
check('stop apres 0.5 s', len(sent) >= 2 and sent[-1] == 'stop', str(sent))
check('flag avoidance remis', app._avoiding is False)

# double pic pendant le recul -> pas de retrigger
sent.clear()
app._avoiding = True
app.check_collision('tl 3000 0 0 0 0 12000 0 4096 0 0 0')
check('pas de retrigger pendant le recul', sent == [], str(sent))

# signe th : virage droite (w_ch>0) -> th negatif
m = A.Mapper()
m.feed(0, [0, 0, 0, 0], None)
m.feed(400000, [-900, -900, 900, 900], None)
check('virage droite -> th < 0', m.th < 0, 'th=%.4f' % m.th)
m2 = A.Mapper()
m2.feed(0, [0, 0, 0, 0], None)
m2.feed(400000, [900, 900, -900, -900], None)
check('virage gauche -> th > 0', m2.th > 0, 'th=%.4f' % m2.th)

root.destroy()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
