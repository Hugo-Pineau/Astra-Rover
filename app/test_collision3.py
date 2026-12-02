import sys, time, math
sys.path.insert(0, r'C:\temp')
import tkinter as tk
import rover_app as A

ok = True
def check(name, cond, info=''):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' ' + name, info)
    if not cond: ok = False

LSB = 4096.0 / 9.81
root = tk.Tk()
app = A.App(root)
sent = []
app.send = lambda c: sent.append(c) or True
app.mapper.reset()

# demarrage d'un mouvement : send_move pose _move_since
app.send_move(100, 0, 0)
sent.clear()
check('mouvement demarre', app._move_since > 0, 'last=%s' % (app.last_move,))

# choc pendant les 0.3 premieres secondes -> IGNORE
app.check_collision('tl 1000 0 0 0 0 %d 0 4096 0 0 0' % int(-4.0 * LSB))
check('choc a t<0.3 s -> ignore', app._avoiding is False and sent == [], str(sent))

# choc apres 0.35 s -> detecte
time.sleep(0.35)
app.check_collision('tl 2000 0 0 0 0 %d 0 4096 0 0 0' % int(-4.0 * LSB))
check('choc a t>0.3 s -> recul', app._avoiding is True and sent and sent[0].startswith('move -100 0 -'), str(sent))
t0 = time.time()
while time.time() - t0 < 1.0 and len(sent) < 2:
    root.update(); time.sleep(0.05)
check('stop 0.5 s apres', len(sent) >= 2 and sent[-1] == 'stop', str(sent))

# acceleration franche apres 0.3 s -> toujours pas de collision (directionnelle)
sent.clear()
app._avoiding = False
app.send_move(100, 0, 0)
sent.clear()
time.sleep(0.35)
app.check_collision('tl 3000 0 0 0 0 %d 0 4096 0 0 0' % int(4.0 * LSB))
check('accel +4 m/s^2 apres 0.3 s -> pas de recul', app._avoiding is False and sent == [], str(sent))

root.destroy()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
