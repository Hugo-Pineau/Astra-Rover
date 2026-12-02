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
app.mapper.reset()   # th=0
app.last_move = (100, 0, 0)   # avance devant

# 1) acceleration franche vers l'avant : ax positif (meme grand) -> PAS de collision
app.check_collision('tl 1000 0 0 0 0 %d 0 4096 0 0 0' % int(4.0 * LSB))  # a=+4 m/s^2
check('acceleration avant (+4 m/s^2) -> pas de recul', app._avoiding is False and sent == [], str(sent))

# 2) choc frontal : deceleration brutale opposee (ax = -4) -> collision + recul
app.check_collision('tl 2000 0 0 0 0 %d 0 4096 0 0 0' % int(-4.0 * LSB))
check('choc frontal (-4 m/s^2) -> recul', app._avoiding is True and sent and sent[0] == 'move -100 0 0', str(sent))
t0 = time.time()
while time.time() - t0 < 1.0 and len(sent) < 2:
    root.update(); time.sleep(0.05)
check('stop apres 0.5 s', len(sent) >= 2 and sent[-1] == 'stop', str(sent))

# 3) virage en cours (w seul) : choc lateral -> recul (inverse w)
sent.clear()
app.last_move = (0, 0, 100)
app.mapper.reset()
# mouvement de rotation : vitesse monde ~0 -> la detection translation ne s'applique pas;
# un choc en rotation se voit sur gz, on garde le seuil absolu sur |a| comme secondaire
app.check_collision('tl 3000 0 0 0 0 %d %d 4096 0 0 0' % (int(5.0 * LSB), int(5.0 * LSB)))
check('pic lateral fort en rotation -> recul', app._avoiding is True and sent and sent[0] == 'move 0 0 -100', str(sent))

root.destroy()
print('RESULTAT:', 'TOUS OK' if ok else 'ECHECS')
sys.exit(0 if ok else 1)
