"""Interface web v2 « Command Deck » servie en local par rover_app — opérationnelle, honnête, sans crash.

Lancement (depuis VS Code : tâche "▶ Lancer Astra-Rover (interface web)", ou terminal) :
    py app\\rover_app.py                 # serveur local http://127.0.0.1:8765 + navigateur (DÉFAUT, stable)
    py app\\rover_app.py --port=9000     # autre port
    py app\\rover_app.py --webview       # fenêtre PyWebView embarquée (optionnel ; si WebView2 plante,
                                         #   fallback auto sur serveur+navigateur)
    py app\\rover_app.py --tk            # ancienne interface tkinter (legacy)

UI : webapp_v2.html (racine projet) = copie conforme de mockup_interface.html.
Le serveur sert cette page en la SANITISANT (plus aucune valeur fictive codée en dur :
pas de "CONNECTÉ", pas de "7,62 V" initiaux) et en y injectant BRIDGE_JS.

Règle d'honnêteté : tant que /api/status ne répond pas alive:true -> pastille
"DÉCONNECTÉ ⚠", vidéo "NO SIGNAL", radar/carte en attente, console vide, AUCUNE
animation démo, et /api/send renvoie ok:false (aucune commande fantôme).
La démo animée ne tourne que si on ouvre le fichier HTML directement (file://, sans serveur).

API HTTP :
    GET /  /frame.jpg  /api/status  /api/send?cmd=  /api/cmd?cmd=&t=  /api/connect?host=&port=&token=
    /api/disconnect  /api/default_host  /api/profiles  /api/video  /api/events (SSE tl/warn/err)
"""

import json
import math
import os
import queue
import sys
import threading
import time
import traceback
import urllib.request
import webbrowser
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

ICI = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(ICI)
HTML_PATH = os.path.join(ROOT, 'webapp_v2.html')
DEFAULT_PORT = int(os.environ.get('ROVER_WEBUI_PORT', 8765))

sys.path.insert(0, ICI)
from rover_app import Rover, PushReader, PORT  # noqa: E402
import rover_conn  # noqa: E402


# ================================================================ Bridge
class Bridge:
    """Pont rover <-> UI, indépendant du transport (HTTP ou pywebview)."""

    def __init__(self):
        self.r = None
        self.window = None
        self._lock = threading.Lock()
        self._cmd_lock = threading.Lock()   # 1 seul consommateur cmd a la fois (sinon les cmd/status/odo se volent les reponses)
        self._log = deque(maxlen=300)
        self._push = None
        self._sse_cond = threading.Condition()
        self._sse_lines = deque(maxlen=500)
        # cache Tailscale : un thread dédié rafraîchit toutes les 5 s, /api/tailscale répond instantanément
        self._ts_lock = threading.Lock()
        self._ts_cache = json.dumps({'ok': False, 'erreur': 'init'}, ensure_ascii=False)
        # watchdog : True apres un /api/disconnect VOLONTAIRE -> le keepalive ne
        # rebranche pas (sinon il bataillerait avec l'utilisateur). Retombe a
        # False des qu'une connexion est demandee (auto ou /api/connect).
        self._manual_disc = False
        # anti-vol de reponses : pose par cmd() le temps de lire SA reponse
        # (le _pump s'abstient de drainer le flux pendant ce fenetre)
        self._cmd_busy = False
        # speed courant vu par le pont (pour la correction de derive des 'move') :
        # demarre a la valeur par defaut du firmware, maj a chaque 'speed N'.
        self._speed_pct = 25
        # poignee de mains cmd()/_pump : le _pump signale ici qu'il est au
        # point sur (hors drain). cmd() attend cet event au lieu d'un sleep
        # fixe de 0.16 s -> synchro typique 0-50 ms au lieu de 160 ms par cmd.
        self._pump_safe = threading.Event()
        self._pump_safe.set()

    def log(self, m):
        self._log.append(str(m))

    def log_dump(self):
        return '\n'.join(self._log)

    def profiles(self):
        try:
            return rover_conn.charger()
        except Exception as e:
            return {'erreur': str(e)}

    def default_host(self):
        try:
            cfg = rover_conn.charger()
            for nom in getattr(rover_conn, 'PROFILS', ('tailnet', 'local', 'relais')):
                try:
                    h = rover_conn.resoudre(cfg, nom)
                    if isinstance(h, (tuple, list)):
                        h = h[0] if h else None
                    if h:
                        return str(h)
                except Exception:
                    continue
        except Exception:
            pass
        return ''

    def connect(self, host, port=PORT, token=None):
        self._manual_disc = False   # une demande de connexion annule un /api/disconnect
        with self._lock:
            self._close_locked()
            try:
                r = Rover(str(host), self.log, port=int(port or PORT), token=(token or None))
            except Exception as e:
                return {'ok': False, 'erreur': str(e)}
            self.r = r
            ok = bool(getattr(r, 'alive', False))
            if ok:
                try:
                    # SECURITE : stop en PREMIER apres (re)connexion — le rover ne
                    # doit jamais rester sur la consigne d'un lien precedent.
                    r.send('stop', quiet=True)
                    r.send('telemetry 1', quiet=True)
                except Exception:
                    pass
            return {'ok': ok, 'host': str(host), 'port': int(port or PORT)}

    def disconnect(self):
        self._manual_disc = True    # le keepalive ne doit pas rebrancher tout seul
        with self._lock:
            self._close_locked()
        return True

    def _close_locked(self):
        if self.r is not None:
            try:
                self.r.close()
            except Exception:
                pass
            self.r = None

    def send(self, cmd):
        """Commande brute. False si non connecte - aucune commande fantome.

        PAS de correction de derive ici : elle est centralisee dans
        Rover.send (rover_app._apply_drift), donc appliquee aussi bien
        au /api/send web qu'au /api/cmd et au Tk -> aucun chemin oublie.
        """
        with self._lock:
            r = self.r
        if r is not None and getattr(r, 'alive', False):
            return bool(r.send(cmd))
        return False

    def cmd(self, cmd, timeout=2.0):
        """Envoie une commande et draine SA reponse — sans voler les autres.

        - _cmd_lock : un SEUL consommateur cmd a la fois (les pollers
          status/odo/dist/scan ne se cambriolent plus mutuellement, et le
          _pump SSE recupere toujours ses tl/warn/err).
        - stop_on : sortie ANTICIPEE de lines() des que la reponse arrive
          (avant : on attendait le timeout PLEIN -> latence artificielle).
        - les lignes 'tl ' recues ici sont remises dans la file : elles
          appartiennent au _pump (telemetry), pas a cette commande.
        """
        cmd = str(cmd)
        with self._lock:
            r = self.r
        if r is None or not getattr(r, 'alive', False):
            return ''
        mot = cmd.split(' ', 1)[0].strip() or 'ok'
        with self._cmd_lock:
            # ANTI-VOL : le _pump tourne en boucle et son lines(0.15) prend la
            # 1re ligne non-'tl ' (reponse directe) -> il VOLAIT le 'pong' /
            # 'ok status' de ce cmd() avant qu'il ne le voie. On pose le drapeau
            # _cmd_busy puis on attend que le _pump atteigne son POINT SUR
            # (event _pump_safe, pose a chaque tour de boucle hors drain) :
            # synchro typique 0-50 ms au lieu du sleep fixe de 0.16 s.
            self._cmd_busy = True
            self._pump_safe.wait(0.2)
            try:
                r.send(cmd, quiet=True)
                try:
                    brut = r.lines(float(timeout), stop_on=mot)
                except Exception as e:
                    return 'err ' + str(e)
            finally:
                self._cmd_busy = False
        out = []
        for l in brut:
            if l.startswith('tl '):
                try:
                    r.q.put(('line', l))    # rend la telemetry au _pump
                except Exception:
                    pass
            else:
                out.append(l)
                # verdict d'erreur (err rate / err obstacle / ...) : il doit
                # TOUJOURS apparaitre dans la console UI, meme quand c'est ce
                # cmd() qui l'a recue au lieu du _pump -> on le pousse en SSE.
                if l.startswith('err'):
                    try:
                        with self._sse_cond:
                            self._sse_lines.append(l)
                            self._sse_cond.notify_all()
                    except Exception:
                        pass
        return '\n'.join(out)

    def status(self):
        """JSON avec 'alive' réel — seule source de vérité pour l'état CONNECTÉ."""
        raw = self.cmd('status', 2.0)
        out = {}
        for tok in raw.replace('\n', ' ').split():
            if '=' in tok:
                k, v = tok.split('=', 1)
                try:
                    out[k] = int(v) if v.lstrip('-').isdigit() else float(v)
                except ValueError:
                    out[k] = v
        out['alive'] = bool(self.r is not None and getattr(self.r, 'alive', False))
        return json.dumps(out, ensure_ascii=False)

    def tailscale(self):
        """Renvoie le cache (rafraîchi en arrière-plan) : jamais d'appel bloquant côté requête HTTP."""
        with self._ts_lock:
            return self._ts_cache

    def _tailscale_refresh_loop(self):
        while True:
            try:
                out = self._tailscale_compute()
            except Exception as e:
                out = {'ok': False, 'erreur': str(e)}
            try:
                with self._ts_lock:
                    self._ts_cache = json.dumps(out, ensure_ascii=False)
            except Exception:
                pass
            time.sleep(5)

    def _tailscale_compute(self):
        """État Tailscale du PC : backend, peers online, et ping du rover via le tailnet."""
        import shutil
        import subprocess
        if shutil.which('tailscale') is None:
            return {'ok': False, 'erreur': 'tailscale CLI absent sur ce PC'}
        try:
            r = subprocess.run(['tailscale', 'status', '--json'], capture_output=True, text=True, timeout=5)
            data = json.loads(r.stdout) if r.stdout.strip().startswith('{') else {}
            backend = data.get('BackendState', '?')
            me = data.get('Self', {}) or {}
            peers = []
            for k, p in (data.get('Peer') or {}).items():
                ca = p.get('CurAddr') or ''
                if ca.startswith('['):
                    ca_host = ca[1:ca.find(']')] if ']' in ca else ca
                elif ca.count(':') > 1:      # IPv6 nu : addr:port
                    ca_host = ca.rsplit(':', 1)[0]
                else:
                    ca_host = ca.split(':')[0] if ca else ''
                peers.append({'name': p.get('HostName'), 'ips': p.get('TailscaleIPs') or [],
                              'online': bool(p.get('Online')), 'direct': bool(p.get('CurAddr')),
                              'curaddr': ca_host, 'relay': p.get('Relay') or ''})
            out = {'ok': backend == 'Running', 'backend': backend,
                   'moi': {'name': me.get('HostName'), 'ips': me.get('TailscaleIPs') or []},
                   'peers': peers}
            try:
                pr = subprocess.run(['tailscale', 'ping', '--timeout', '2s', '10.194.178.52'],
                                    capture_output=True, text=True, timeout=3)
                txt = (pr.stdout or '') + (pr.stderr or '')
                out['ping_rover'] = txt.strip().splitlines()[-1] if txt.strip() else 'timeout'
            except Exception as e:
                out['ping_rover'] = 'err %s' % e
            return out
        except Exception as e:
            return {'ok': False, 'erreur': str(e)}

    def ping_rtt(self):
        """RTT réel en ms : envoie 'ping', attend 'pong' (sinon -1 si non connecté)."""
        with self._lock:
            r = self.r
        if r is None or not getattr(r, 'alive', False):
            return -1
        t0 = time.time()
        out = self.cmd('ping', 1.0)
        if str(out).strip() == 'pong':
            return int((time.time() - t0) * 1000)
        return -1

    def start_video(self, port=9090):
        try:
            if self._push is None:
                self._push = PushReader(int(port), self.log)
                self._push.start()
                self.log('video push: écoute :%d' % int(port))
            return True
        except Exception as e:
            self.log('start_video err: %s' % e)
            return False

    def frame_stats(self):
        if self._push is None:
            return None
        try:
            return self._push.stats()
        except Exception:
            return None

    def latest_frame(self):
        if self._push is None:
            return None
        f = self._push.latest()
        if f is not None and hasattr(f, 'save'):
            import io
            b = io.BytesIO()
            f.save(b, format='JPEG')
            return b.getvalue()
        return f

    def _pump(self):
        """Pousse tl/warn/err vers SSE (/api/events) et vers la webview si présente.

        Draine par petites tranches (0.15 s + sortie anticipée quand la file
        était vide) : une réponse à une commande /api/cmd n'est volée que
        ~0.15 s au pire avant d'être remise dans la file.
        """
        while True:
            try:
                # point sur : signale a cmd() qu'aucun drain n'est en cours.
                # (l'event est remis a chaque tour ; cmd() l'attend apres avoir
                # pose _cmd_busy, au lieu de dormir 0.16 s fixe)
                self._pump_safe.set()
                if getattr(self, '_cmd_busy', False):
                    time.sleep(0.02)      # un cmd() attend SA reponse : on ne draine pas
                    continue
                self._pump_safe.clear()  # on entre dans le drain : cmd() attend la fin
                with self._lock:
                    r = self.r
                if r is None or not getattr(r, 'alive', False):
                    time.sleep(0.4)
                    continue
                for l in r.lines(0.15):
                    if l.startswith(('tl ', 'warn ', 'err ')):
                        with self._sse_cond:
                            self._sse_lines.append(l)
                            self._sse_cond.notify_all()
                        w = self.window
                        if w is not None:
                            try:
                                w.evaluate_js('if(window.astra)astra.onLine(%s);' % json.dumps(l))
                            except Exception:
                                pass
                    else:
                        # 'ok move', 'pong', 'ok status'... : réponses orphelines
                        # (fire-and-forget du pilotage web). AVANT on les REMETTAIT
                        # en file à chaque tour -> la file grossissait à l'infini et
                        # chaque cmd()/drain devait la retraverser (0.02 s/ligne)
                        # -> latence qui se dégrade jusqu'à plusieurs secondes.
                        # On les CONSOMME : la file reste vide, cmd() reste rapide.
                        # Les acquittements haute fréquence ('ok move' à 10 Hz en
                        # conduite...) ne sont pas poussés en SSE (spam console).
                        if not l.startswith(('ok move', 'ok mot', 'ok stop', 'pong')):
                            with self._sse_cond:
                                self._sse_lines.append(l)
                                self._sse_cond.notify_all()
                        w = self.window
                        if w is not None:
                            try:
                                w.evaluate_js('if(window.astra)astra.onLine(%s);' % json.dumps(l))
                            except Exception:
                                pass
            except Exception:
                time.sleep(0.4)


def _profil_actif():
    """(host, port) du profil ACTIF de rover_conn.json — 'ble' par defaut
    (pont 127.0.0.1:14243). Retourne ('', 0) si rien d'exploitable."""
    cfg = rover_conn.charger()
    nom = cfg.get('actif') or ''
    host, port = rover_conn.resoudre(cfg, nom)
    if not host:
        return '', 0
    try:
        return str(host), int(port or PORT)
    except (TypeError, ValueError):
        return str(host), PORT


def _auto_connect(bridge, delai=1.0):
    try:
        time.sleep(delai)
        # Profil ACTIF de rover_conn.json (memorise par le profil 'ble' : pont BLE
        # 127.0.0.1:14243). L'ancienne version prenait le PREMIER profil non vide
        # ('local' = hotspot WiFi du telephone, mort en mode 100% BLE) et le port
        # par defaut 4242 : la connexion auto echouait systematiquement.
        host, port = _profil_actif()
        if not host:
            host = bridge.default_host()
            port = PORT
        if not host:
            print('[rover_webui] aucun profil dans rover_conn.json — connexion manuelle: /api/connect?host=...')
            return
        # retries : le relais PC / le service Android / le rover peuvent demarrer
        # APRES le webui. On force la connexion BLE jusqu'a ce que le pont reponde.
        for tentative in range(1, 31):
            res = bridge.connect(host, int(port or PORT), None)
            print('[rover_webui] connexion auto (%d/30) %s:%s -> %s' % (tentative, host, port, res))
            if res.get('ok'):
                return
            time.sleep(5.0)
        print('[rover_webui] connexion auto abandonnee apres 30 essais — manuel: /api/connect?host=%s&port=%s' % (host, port))
    except Exception:
        print('[rover_webui] auto_connect a planté :')
        traceback.print_exc()


def _keepalive_loop(bridge, periode=5.0):
    """Watchdog de reconnexion FORCEE : tant que l'utilisateur n'a pas demande
    /api/disconnect, verifie le lien toutes les `periode` secondes et rebranche
    au profil actif s'il est tombe (chute BLE, relais redemarre, rover
    reinitialise...). Le pont complet se retablit seul, sans intervention."""
    while True:
        try:
            time.sleep(periode)
            if bridge._manual_disc:
                continue
            with bridge._lock:
                r = bridge.r
            if r is not None and getattr(r, 'alive', False):
                continue
            host, port = _profil_actif()
            if not host:
                continue
            res = bridge.connect(host, port, None)
            if res.get('ok'):
                print('[rover_webui] keepalive -> reconnexion %s:%s OK' % (host, port))
        except Exception:
            time.sleep(periode)


# ================================================================ sanitisation du HTML servi
# Supprime les valeurs fictives codées en dur dans la maquette AVANT injection du pont.
SANITIZE = [
    ('<title>Astra-Rover Command Deck — Maquette</title>',
     '<title>Astra-Rover Command Deck — LIVE (serveur local)</title>'),
    ('<span id="conn-state">CONNECTÉ</span> 10.194.178.52 · tailnet · RTT <span id="h-rtt" class="mono">23</span> ms',
     '<span id="conn-state" style="color:var(--danger)">DÉCONNECTÉ ⚠</span> · RTT <span id="h-rtt" class="mono">--</span> ms'),
    ('id="g-bat">7,62 V', 'id="g-bat">--'),
    ('id="g-rssi">-52 dBm', 'id="g-rssi">--'),
    ('id="g-rtt">23 ms', 'id="g-rtt">--'),
    ('id="g-temp">41,2 °C', 'id="g-temp">--'),
    ('id="g-tilt">1,2°', 'id="g-tilt">--'),
    ('id="g-conso">4,8 W', 'id="g-conso">--'),
    ('id="g-eta" style="color:var(--ok)">1 h 24 min', 'id="g-eta">--'),
    ('id="p-bat">7,62', 'id="p-bat">--'),
    ('id="p-rssi">-52', 'id="p-rssi">--'),
    ('id="h-fps">15', 'id="h-fps">--'),
    ('id="h-v">0,42', 'id="h-v">--'),
    ('id="h-cap">127', 'id="h-cap">--'),
    ('id="h-dist">38', 'id="h-dist">--'),
    ('id="h-x">1,24', 'id="h-x">--'),
    ('id="h-y">0,67', 'id="h-y">--'),
]


def sanitize_page(html):
    for old, new in SANITIZE:
        html = html.replace(old, new)
    return html


# ================================================================ page servie (jamais périmée)
_PAGE_LOCK = threading.Lock()
_PAGE_CACHE = {}          # {'key': (mtime_ns, size), 'page': str}


def page_servie(html_path):
    """Page sanitizée (+ emplacement du pont), RELUE dès que le fichier change.

    Bug corrigé : la page était lue UNE SEULE FOIS au démarrage du serveur. Une
    instance déjà lancée resservait donc indéfiniment l'ancienne page (démo,
    faux « CONNECTÉ ») alors que les correctifs étaient bien sur le disque — et
    comme un port occupé fait basculer sur le port suivant, le navigateur
    pouvait atterrir sur cette copie périmée. Ici : mtime+taille → relecture
    immédiate, donc plus aucune page figée en RAM.
    """
    try:
        st = os.stat(html_path)
        key = (st.st_mtime_ns, st.st_size)
    except OSError:
        key = None
    with _PAGE_LOCK:
        if key is not None and _PAGE_CACHE.get('key') == key:
            return _PAGE_CACHE['page']
        with open(html_path, 'r', encoding='utf-8') as f:
            page = sanitize_page(f.read())
        if '</body>' in page:
            page = page.replace('</body>',
                                '<script>' + 'BRIDGE_JS_PLACEHOLDER' + '</script></body>')
        if key is not None:
            _PAGE_CACHE['key'] = key
            _PAGE_CACHE['page'] = page
        return page


# ================================================================ serveur HTTP
def make_handler(bridge, html_path):

    class H(BaseHTTPRequestHandler):
        disable_nagle_algorithm = True   # TCP_NODELAY sur chaque réponse (évite les stalls Nagle 40-200 ms sur /frame.jpg et l'API)
        def log_message(self, *a):
            pass

        def _json(self, obj, code=200):
            body = json.dumps(obj, ensure_ascii=False).encode('utf-8')
            self.send_response(code)
            self.send_header('Content-Type', 'application/json; charset=utf-8')
            self.send_header('Cache-Control', 'no-store')
            self.send_header('Access-Control-Allow-Origin', '*')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def _text(self, txt, code=200, ctype='text/plain; charset=utf-8'):
            body = txt.encode('utf-8')
            self.send_response(code)
            self.send_header('Content-Type', ctype)
            self.send_header('Cache-Control', 'no-store')
            self.send_header('Access-Control-Allow-Origin', '*')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            u = urlparse(self.path)
            q = parse_qs(u.query)
            p = u.path
            try:
                if p in ('/', '/index.html'):
                    body = page_servie(html_path).replace('BRIDGE_JS_PLACEHOLDER', BRIDGE_JS).encode('utf-8')
                    self.send_response(200)
                    self.send_header('Content-Type', 'text/html; charset=utf-8')
                    self.send_header('Cache-Control', 'no-store')
                    self.send_header('Content-Length', str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                elif p == '/api/status':
                    self._text(bridge.status(), ctype='application/json; charset=utf-8')
                elif p == '/api/ping':
                    self._json({'rtt': bridge.ping_rtt()})
                elif p == '/api/drift':
                    # reglage LIVE de la correction de derive (slider dev) :
                    # ?dps=N -> applique sur le Rover courant + persiste dans rover_calib.json
                    dps = q.get('dps', [None])[0]
                    with bridge._lock:
                        r = bridge.r
                    if dps is not None and r is not None:
                        try:
                            r.set_drift(float(dps))
                        except (ValueError, TypeError):
                            pass
                        try:
                            path = os.path.join(ICI, 'rover_calib.json')
                            d = {}
                            if os.path.exists(path):
                                try:
                                    with open(path) as f:
                                        d = json.load(f)
                                except Exception:
                                    d = {}
                            d['drift_dps'] = float(dps)
                            with open(path, 'w') as f:
                                json.dump(d, f, ensure_ascii=False, indent=1)
                        except Exception:
                            pass
                    cur = getattr(r, 'drift_dps', None) if r is not None else None
                    self._json({'drift_dps': cur})
                elif p == '/api/tailscale':
                    self._text(bridge.tailscale(), ctype='application/json; charset=utf-8')
                elif p == '/api/send':
                    self._json({'ok': bridge.send(q.get('cmd', [''])[0])})
                elif p == '/api/cmd':
                    self._text(bridge.cmd(q.get('cmd', [''])[0], float(q.get('t', ['2'])[0])))
                elif p == '/api/connect':
                    self._json(bridge.connect(q.get('host', [''])[0],
                                              q.get('port', [str(PORT)])[0],
                                              q.get('token', [None])[0]))
                elif p == '/api/disconnect':
                    self._json({'ok': bridge.disconnect()})
                elif p == '/api/default_host':
                    self._text(bridge.default_host())
                elif p == '/api/profiles':
                    self._json(bridge.profiles())
                elif p == '/api/version':
                    # empreinte de la page RÉELLEMENT servie : permet à une 2e
                    # instance de détecter qu'elle tourne avec du code périmé.
                    try:
                        st = os.stat(html_path)
                        info = {'page_mtime': round(st.st_mtime, 3), 'page_size': st.st_size}
                    except OSError:
                        info = {}
                    info.update({'app': 'astra-webui', 'pid': os.getpid()})
                    self._json(info)
                elif p == '/api/video':
                    self._json({'ok': bridge.start_video(int(q.get('port', ['9090'])[0]))})
                elif p == '/frame.jpg':
                    f = bridge.latest_frame()
                    # ne servir QUE des JPEG complets (SOI FFD8 ... EOI FFD9) : une frame
                    # partielle servie au navigateur s'affiche verte/violette -> 204 sinon
                    if f is None or len(f) < 4 or f[:2] != b'\xff\xd8' or f[-2:] != b'\xff\xd9':
                        self.send_response(204)
                        self.end_headers()
                        return
                    self.send_response(200)
                    self.send_header('Content-Type', 'image/jpeg')
                    self.send_header('Cache-Control', 'no-store')
                    st = bridge.frame_stats() or {}
                    if st:
                        self.send_header('X-Frame-Seq', str(st.get('seq', 0)))
                        self.send_header('X-Frame-Age-Ms', str(int((time.time() - st.get('t_last', time.time())) * 1000)))
                        self.send_header('X-Frame-Fps', str(round(st.get('fps', 0.0), 1)))
                    self.send_header('Content-Length', str(len(f)))
                    self.end_headers()
                    self.wfile.write(f)
                elif p == '/api/events':   # SSE
                    self.send_response(200)
                    self.send_header('Content-Type', 'text/event-stream')
                    self.send_header('Cache-Control', 'no-store')
                    self.send_header('Access-Control-Allow-Origin', '*')
                    self.end_headers()
                    idx = len(bridge._sse_lines)
                    while True:
                        with bridge._sse_cond:
                            if len(bridge._sse_lines) > idx:
                                line = bridge._sse_lines[idx]
                                idx += 1
                            else:
                                bridge._sse_cond.wait(15)
                                continue
                        try:
                            self.wfile.write(('data: ' + line + '\n\n').encode('utf-8'))
                            self.wfile.flush()
                        except Exception:
                            return
                else:
                    self._text('404', 404)
            except Exception:
                traceback.print_exc()
                try:
                    self._text('err', 500)
                except Exception:
                    pass

        def do_OPTIONS(self):
            self.send_response(204)
            self.send_header('Access-Control-Allow-Origin', '*')
            self.send_header('Access-Control-Allow-Headers', '*')
            self.send_header('Access-Control-Allow-Methods', 'GET,OPTIONS')
            self.end_headers()

    return H


def _sonde_instance(url, timeout=1.5):
    """Décrit l'instance Astra déjà présente sur `url`, None si ce n'est pas elle.

    /api/version donne l'empreinte de la page servie (ajoutée avec ce correctif) ;
    les instances ANTÉRIEURES n'ont pas cette route : on les reconnaît quand même
    à /api/status, avec une empreinte inconnue, pour pouvoir prévenir au lieu de
    laisser le navigateur atterrir sur une vieille page sans rien dire.
    """
    try:
        with urllib.request.urlopen(url + 'api/version', timeout=timeout) as r:
            info = json.loads(r.read(4096).decode('utf-8', 'replace'))
        if isinstance(info, dict) and info.get('app') == 'astra-webui':
            return info
    except Exception:
        pass
    try:
        with urllib.request.urlopen(url + 'api/status', timeout=timeout) as r:
            body = r.read(4096).decode('utf-8', 'replace')
        if 'alive' in body:
            return {'app': 'astra-webui', 'pid': '?', 'page_mtime': None, 'page_size': None}
    except Exception:
        pass
    return None


def lancer_serveur(bridge, html_path=None, port=DEFAULT_PORT, ouvrir=True):
    html_path = html_path or HTML_PATH
    # PAS de SO_REUSEADDR : un port déjà lié = une autre instance tourne déjà.
    class NoReuseHTTPServer(ThreadingHTTPServer):
        allow_reuse_address = False

    try:
        st_disque = os.stat(html_path)
        disque_key = (round(st_disque.st_mtime, 3), st_disque.st_size)
    except OSError:
        disque_key = None

    httpd = None
    for p in range(port, port + 20):
        try:
            httpd = NoReuseHTTPServer(('127.0.0.1', p), make_handler(bridge, html_path))
            port = p
            break
        except OSError:
            # Port occupé : on ne démarre PAS un doublon muet (c'était la cause
            # du « l'UI affiche encore la démo » : une 2e instance servait une
            # page figée en RAM sur le port suivant et le navigateur s'y ouvrait).
            url_existante = 'http://127.0.0.1:%d/' % p
            info = _sonde_instance(url_existante)
            if info is None:
                continue          # occupé par autre chose -> port suivant
            a_jour = (disque_key is not None and info.get('page_mtime') is not None
                      and (info.get('page_mtime'), info.get('page_size')) == disque_key)
            if a_jour:
                print('[rover_webui] instance déjà active sur %s (pid %s) — réutilisée, '
                      'aucun 2e serveur lancé.' % (url_existante, info.get('pid')))
                if ouvrir:
                    try:
                        webbrowser.open(url_existante)
                    except Exception:
                        pass
                return None, url_existante
            if info.get('pid') == '?':
                print('[rover_webui] ATTENTION : ancienne instance Astra sur %s (sans /api/version) : '
                      'elle sert une page peut-être PÉRIMÉE (démo, faux « CONNECTÉ »).'
                      % url_existante)
                print('[rover_webui]            fermez sa fenêtre/console pour la libérer, '
                      'sinon cette instance démarre à côté avec le code à jour.')
            else:
                print('[rover_webui] ATTENTION : instance PÉRIMÉE sur %s (pid %s, page de %s octets) '
                      'alors que le disque en fait %s : elle sert une ANCIENNE page.'
                      % (url_existante, info.get('pid'), info.get('page_size'),
                         disque_key[1] if disque_key else '?'))
                print('[rover_webui]            arrêtez-la puis relancez :  '
                      'Stop-Process -Id %s' % info.get('pid'))
            continue              # page périmée -> on démarre à côté (code à jour)
    if httpd is None:
        raise RuntimeError('ports %d-%d tous occupés' % (port, port + 19))
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    url = 'http://127.0.0.1:%d/' % port
    print('[rover_webui] UI servie sur %s' % url)
    if ouvrir:
        try:
            webbrowser.open(url)
        except Exception:
            pass
    return httpd, url


# ================================================================ pywebview (optionnel)
def _ensure_pywebview():
    try:
        import webview
        return webview
    except ImportError:
        return None


# Script injecté dans la page servie (et en mode webview). AUCUN changement visuel.
# Règle d'honnêteté : si le pont est présent, AUCUNE donnée démo n'est montrée/animée.
# file:// pur (sans serveur, sans webview) = démo complète, c'est le seul cas « démo ».
BRIDGE_JS = r"""
(function(){
  try {
  var isPy = !!(window.pywebview && pywebview.api);
  var api;
  if (isPy){
    var p = pywebview.api;
    var w = function(fn){ return function(){ try { return Promise.resolve(fn.apply(null, arguments)); } catch(e){ return Promise.reject(e); } }; };
    api = { send: w(p.send.bind(p)), cmd: w(p.cmd.bind(p)), status: w(p.status.bind(p)),
            connect: w(p.connect.bind(p)), disconnect: w(p.disconnect.bind(p)),
            default_host: w(p.default_host.bind(p)), ping: w(p.ping_rtt.bind(p)), tailscale: w(p.tailscale.bind(p)),
            start_video: function(){ return w(p.start_video.bind(p))(9090, 8899); } };
  } else {
    var j = function(r){ return r.json(); };
    api = {
      send: function(c){ return fetch('/api/send?cmd=' + encodeURIComponent(c)).then(j).then(function(o){ return o.ok; }); },
      cmd: function(c, t){ return fetch('/api/cmd?cmd=' + encodeURIComponent(c) + '&t=' + (t || 2)).then(function(r){ return r.text(); }); },
      status: function(){ return fetch('/api/status').then(function(r){ return r.text(); }); },
      ping: function(){ return fetch('/api/ping').then(j).then(function(o){ return o.rtt; }); },
      drift: function(v){ return fetch('/api/drift?dps=' + encodeURIComponent(v)).then(j); },
      tailscale: function(){ return fetch('/api/tailscale').then(j); },
      connect: function(h, po, tk){ return fetch('/api/connect?host=' + encodeURIComponent(h) + '&port=' + (po || 4242) + (tk ? '&token=' + encodeURIComponent(tk) : '')).then(j); },
      disconnect: function(){ return fetch('/api/disconnect').then(j); },
      default_host: function(){ return fetch('/api/default_host').then(function(r){ return r.text(); }); },
      start_video: function(){ return fetch('/api/video').then(j).then(function(o){ return o.ok ? '/frame.jpg' : ''; }); }
    };
  }
  window.astraApi = api;
  var log = function(m, cls){ if (window.pushLogText) pushLogText(m, cls || 'c-info'); };

  // --- marqueur VISIBLE : si le titre ne contient pas "PONT ACTIF", la page tourne en pur démo ---
  document.title = '🛰️ ASTRA-ROVER — PONT ACTIF';
  console.log('[astra] pont actif, mode=' + (isPy ? 'pywebview' : 'http') + ' — Dev: 5 clics logo ou "d" x3');

  // --- purge des logs/console de démo déjà affichés au chargement ---
  var c0 = document.getElementById('console'); if (c0) c0.innerHTML = '';
  var m0 = document.getElementById('mlog'); if (m0) m0.innerHTML = '';
  // --- plus aucun log fictif ensuite ---
  window.pushLog = function(){};
  // --- plus de progression mission fictive ---
  if (typeof S !== 'undefined'){
    ['prog','surf','tsec','obs'].forEach(function(k){
      try { Object.defineProperty(S, k, { configurable:true, get:function(){ return S['_' + k] !== undefined ? S['_' + k] : 0; }, set:function(v){ S['_' + k] = v; } }); } catch(e){}
    });
    // S.offline reflète l'état live réel (l'animation démo de la page suit cet état)
    try { Object.defineProperty(S, 'offline', { configurable:true, get:function(){ return !(window.astra && astra.live); }, set:function(v){} }); } catch(e){ S.offline = true; }
    // bloc démo de la page PERMANENTMENT gelé quand le pont est présent (S.stopped forcé à true)
    try { Object.defineProperty(S, 'stopped', { configurable:true, get:function(){ return true; }, set:function(v){} }); } catch(e){ S.stopped = true; }
  }
  // état initial honnête
  var cs0 = document.getElementById('conn-state');
  if (cs0){ cs0.textContent = 'DÉCONNECTÉ ⚠'; cs0.style.color = 'var(--danger)'; }
  var cd0 = document.getElementById('conn-dot');
  if (cd0){ cd0.style.background = 'var(--danger)'; cd0.style.boxShadow = '0 0 6px var(--danger)'; }

  window.astra = {
    live: false, video: false, isPy: isPy,
    send: function(c){ return api.send(c).catch(function(){ return false; }); },
    cmd: function(c, t){ return api.cmd(c, t).catch(function(){ return ''; }); },
    onLine: function(l){
      if (typeof S === 'undefined') return;
      var p = String(l).split(' ');
      if (p[0] === 'tl' && p.length >= 15){
        S.roues = [+p[2], +p[3], +p[4], +p[5]];
        if (p[13] && p[13] !== '-') S.bat = parseFloat(p[13]);
        if (p[14] && p[14] !== '-') S.temp = parseFloat(p[14]);
        return;
      }
      // balayage ultrason (servo + SRF05) : alimente le radar, sans spam console
      if (p[0] === 'pt'){
        if (p[2] && p[2] !== 'None'){ if (!S.scanPts) S.scanPts = []; S.scanPts.push([parseFloat(p[1]), parseFloat(p[2])]); }
        return;
      }
      if (p[0] === 'scan_begin'){ S.scanPts = []; return; }
      if (p[0] === 'scan_end'){ return; }
      log(l, p[0] === 'err' ? 'c-err' : (p[0] === 'warn' ? 'c-warn' : 'c-info'));
    }
  };
  // SSE : télémétrie live (mode serveur)
  if (!isPy && window.EventSource){
    try { var es = new EventSource('/api/events'); es.onmessage = function(ev){ astra.onLine(ev.data); }; } catch(e){}
  }

  // ---- slider de correction de derive (onglet dev, reglage LIVE) ----
  var ds = document.getElementById('drift-slider');
  if (ds){
    ds.addEventListener('input', function(){
      var v = parseFloat(ds.value);
      var lbl = document.getElementById('drift-val'); if (lbl) lbl.textContent = v.toFixed(1);
      api.drift(v).then(function(o){ if (o && o.drift_dps !== null && o.drift_dps !== undefined) log('drift_dps = ' + o.drift_dps, 'c-ok'); }).catch(function(){});
    });
  }

  // ---- STOP réel ----
  // stopRush : rafale de n 'stop' espacés de 50 ms. Le firmware rate-limit
  // (~20 cmd/s) rejette un stop unique qui suit une rafale de move ('err rate')
  // -> le rover continuait. 3 stop espacés garantissent qu'au moins un passe.
  function stopRush(n){
    n = n || 3;
    for (var i = 0; i < n; i++){
      setTimeout(function(){ astra.send('stop'); }, i * 50);
    }
  }
  var _fakeStop = window.fakeStop;
  window.fakeStop = function(){ stopRush(3); keys = {}; if (_fakeStop) _fakeStop(); };
  // ---- console dev réelle ----
  var _devSend = window.devSend;
  window.devSend = function(c){
    var v = String(c || (document.getElementById('dev-cmd') || {}).value || '').trim();
    if (v.indexOf('connect ') === 0){
      var a = v.split(/\s+/);
      api.connect(a[1], +(a[2] || 4242), a[3] || null).then(function(r){
        log('connect -> ' + JSON.stringify(r), r && r.ok ? 'c-ok' : 'c-err');
        if (r && r.ok){ api.send('telemetry 1'); astra.live = true; }
      });
    } else if (v === 'video' || v === 'video push'){
      startVideoSmart();
    } else if (v === 'video off' || v === 'stopvideo'){
      if (typeof VP !== 'undefined') VP.userStopped = true;   // bloque le démarrage auto
      stopVideo(); log('vidéo arrêtée (retour NO SIGNAL)', 'c-info');
    } else if (v.indexOf('fps ') === 0){
      // règle le plafond de fps du serveur vidéo du téléphone (?fps= sur l'URL du pull courant)
      if (v === 'fps help'){ log('fps 5..60 — ex: "fps 30" (max ~30 = limite preview caméra)', 'c-info'); }
      else {
        var n = parseInt(v.slice(4), 10);
        if (n >= 5 && n <= 60){
          var base = VP.lastPullUrl || '';
          if (!base){ log('pas de flux pull actif — lance d\'abord "pull" ou un bouton SD/HD/FULL', 'c-warn'); }
          else {
            var u2 = base.replace(/[?&]fps=\d+/, '');
            u2 += (u2.indexOf('?') >= 0 ? '&' : '?') + 'fps=' + n;
            log('fps=' + n + ' -> reconnexion pull: ' + u2, 'c-info');
            doPullTry([u2], 0);
          }
        } else log('fps invalide (5-60)', 'c-warn');
      }
    } else if (v === 'pull' || v.indexOf('pull ') === 0){
      var a = v.split(/\s+/).filter(Boolean);
      if (a[1] === 'help'){
        log('pull [sd|hd|full] [url] — sd=320x240 q55 (défaut, low-latence) · hd=640x480 q75 · full=1280x720 q80 · autofocus continu côté téléphone', 'c-info');
      } else {
        var preset = (typeof PRESETS !== 'undefined' && PRESETS[a[1]]) ? a[1] : null;
        var url = (a[1] && a[1].indexOf('http') === 0) ? a.slice(1).join(' ') : null;
        startVideoPull(url, preset);
      }
    } else if (v){
      // envoi + on affiche la VRAIE réponse du rover (pong, ok, err...)
      api.cmd(v, 2).then(function(r){ if (r) log('< ' + String(r).replace(/\n/g, ' | '), 'c-ok'); });
    }
    if (_devSend) _devSend(c);
  };
  // ---- clavier ZQSD / A E / flèches / ESPACE (signes = DIRS tkinter) ----
  var DIRS = { z:[100,0,0], s:[-100,0,0], q:[0,-100,0], d:[0,100,0], a:[0,0,-100], e:[0,0,100],
               arrowup:[100,0,0], arrowdown:[-100,0,0], arrowleft:[0,-100,0], arrowright:[0,100,0] };
  var keys = {};
  // une touche de conduite (ou le joystick) est-elle active ? -> les pollers
  // odo/status/dist/scan se taisent en mouvement (budget 25 -> ~20 cmd/s)
  function driveActive(){
    for (var k in keys){ if (keys[k] && DIRS[k]) return true; }
    try { if (typeof joyL !== 'undefined' && joyL && (Math.abs(joyL.x) > 0.08 || Math.abs(joyL.y) > 0.08)) return true; } catch(e){}
    return false;
  }
  document.addEventListener('keydown', function(e){
    if (e.repeat) return;              // anti-rebond : Windows répète ~31 evt/s
    var k = e.key.toLowerCase();
    if (k === ' '){ e.preventDefault(); window.fakeStop(); return; }
    if (DIRS[k]){ e.preventDefault(); keys[k] = true; }
  });
  document.addEventListener('keyup', function(e){ var k = e.key.toLowerCase(); if (DIRS[k]) keys[k] = false; });
  window.addEventListener('blur', function(){ keys = {}; stopRush(3); });
  document.addEventListener('visibilitychange', function(){
    if (document.hidden){ keys = {}; stopRush(3); }   // onglet masqué : plus personne ne pilote -> stop
  });
  // ---- move à 20 Hz, uniquement si connecté ----
  var wasMoving = false;
  setInterval(function(){
    if (typeof S === 'undefined') return;
    var vx = 0, vy = 0, w = 0, active = false;
    for (var k in keys){ if (keys[k] && DIRS[k]){ vx += DIRS[k][0]; vy += DIRS[k][1]; w += DIRS[k][2]; active = true; } }
    if (typeof joyL !== 'undefined' && joyL && (Math.abs(joyL.x) > 0.08 || Math.abs(joyL.y) > 0.08)){ vx = Math.round(joyL.x * 100); vy = Math.round(-joyL.y * 100); active = true; }
    vx = Math.max(-100, Math.min(100, vx)); vy = Math.max(-100, Math.min(100, vy)); w = Math.max(-100, Math.min(100, w));
    if (active && astra.live){ astra.send('move ' + vx + ' ' + vy + ' ' + w); wasMoving = true; }
    else if (wasMoving){ stopRush(3); wasMoving = false; }
  }, 100);
  // ---- slider vitesse ----
  var sp = document.getElementById('speed');
  if (sp) sp.addEventListener('input', function(){ astra.send('speed ' + sp.value); });
  // ---- odo / dist / scan réels (désactivés pendant un mouvement : le budget
  //      rate-limit du firmware est réservé aux move/stop, ~20 cmd/s) ----
  setInterval(function(){
    if (typeof S === 'undefined' || !astra.live) return;
    if (driveActive()) return;
    astra.cmd('odo', 1).then(function(o){
      if (!o) return;
      var mx = /x=(-?[\d.]+)/.exec(o), my = /y=(-?[\d.]+)/.exec(o), mt = /(?:th|cap|h)=(-?[\d.]+)/.exec(o);
      if (mx && my){
        var nx = parseFloat(mx[1]), ny = parseFloat(my[1]);
        if (S._lt){ var dt = (Date.now() - S._lt) / 1000; if (dt > 0.1) S.v = Math.round(Math.hypot(nx - S._lx, ny - S._ly) / dt * 100) / 100; }
        S._lx = nx; S._ly = ny; S._lt = Date.now();
        S.x = nx; S.y = ny;
      }
      if (mt) S.cap = ((parseFloat(mt[1]) % 360) + 360) % 360;
    });
  }, 500);
  // ---- type de lien vers le téléphone (direct / relais DERP), pour le HUD ----
  // Voyant HONNÊTE : on choisit le peer qui correspond au ROVER (IP du profil
  // actif, ou HostName contenant 'rover'), pas le premier peer venu (peers[0]
  // pouvait être n'importe quelle machine du tailnet).
  if (window.astra) astra.link = null;
  var roverHost = null;
  try { api.default_host().then(function(h){ roverHost = String(h || '').trim(); }).catch(function(){}); } catch(e){}
  function refreshLink(){
    if (!window.astra) return;
    api.tailscale().then(function(t){
      var list = [];
      try { list = t.peers || []; } catch(e){}
      var p = null;
      list.forEach(function(x){
        if (!x || !x.online || p) return;
        var nm = String(x.name || '').toLowerCase();
        var addrs = (x.ips || []).slice();
        if (x.curaddr) addrs.push(x.curaddr);
        if (roverHost && addrs.indexOf(roverHost) >= 0) p = x;          // IP du rover (profil actif)
        else if (nm.indexOf('rover') >= 0) p = x;                       // HostName ~ 'rover'
      });
      if (!p){ list.forEach(function(x){ if (x && x.online && !p) p = x; }); }   // fallback honnête : peer en ligne
      if (!p){ astra.link = { txt: 'téléphone hors ligne', direct: false }; return; }
      if (p.direct) astra.link = { txt: 'direct' + (p.curaddr ? ' ' + p.curaddr : ''), direct: true };
      else astra.link = { txt: 'relai DERP "' + (p.relay || '?') + '"', direct: false };
    }).catch(function(){});
  }
  setTimeout(refreshLink, 1500);
  setInterval(refreshLink, 5000);
  // ---- HUD vidéo (au-dessus du flux live) : fps réel, REC/LIVE, source MJPEG, lien, croix rouge si obstacle < 25 cm ----
  setInterval(function(){
    if (typeof S === 'undefined' || !window.astra) return;
    S.fps = astra.video ? (VP.frames || 0) : null; VP.frames = 0;
    if (!astra.live) S.v = null;
    var hud = document.getElementById('hud'); if (!hud) return;
    hud.style.zIndex = 2;
    var tr = hud.querySelector('.tr');
    if (tr){ tr.textContent = astra.video ? '● LIVE' : '○ NO SIGNAL'; tr.style.color = astra.video ? 'var(--danger)' : 'var(--dim)'; }
    var tl = hud.querySelector('.tl');
    if (tl && tl.childNodes.length >= 3){
      tl.childNodes[0].textContent = (astra.video ? '● REC ' : '○ REC ');
      var linkTxt = (astra.link ? astra.link.txt : 'lien ?');
      tl.childNodes[2].textContent = ' fps · MJPEG ' + (VP.mode === 'push' ? 'push :9090' : 'pull ' + (VP.pullHost || ':8081')) + ' · 🔗 ' + linkTxt;
      tl.style.color = (astra.link && astra.link.direct) ? 'var(--ok)' : (astra.link ? 'var(--warn, #FACC15)' : 'var(--ok)');
    }
    var cr = hud.querySelector('.cross');
    if (cr){ var d = (S.dist === null || S.dist === undefined) ? 999 : S.dist; cr.style.color = d < 25 ? 'var(--danger)' : 'var(--ok)'; }
  }, 1000);
  setInterval(function(){
    if (typeof S === 'undefined' || !astra.live) return;
    if (driveActive()) return;         // en mouvement : le budget cmd/s va aux move/stop
    astra.cmd('dist', 1).then(function(d){
      var m = /([\d.]+)/.exec(d || '');
      if (m) S.dist = Math.round(parseFloat(m[1]));
    });
  }, 100);   // actualisation distance toutes les 0,1 s
  setInterval(function(){
    if (typeof S === 'undefined' || !astra.live) return;
    if (driveActive()) return;         // en mouvement : le budget cmd/s va aux move/stop
    // scan one-shot en fire-and-forget : le rover répond "ok scan" puis streame
    // "pt <angle> <cm>" ... "scan_end" -> reçus en SSE, traités par onLine (S.scanPts)
    // astra.send('scan');   // DÉSACTIVÉ : relançait un balayage servo toutes les 3 s
  }, 3000);

  // ---- radar : 3 modes — pas de pont = démo ; pont non live = grille seule ; live = vrais points ----
  function radarBase(x, w, h){
    var cx = w/2, cy = h - 12, R = Math.min(w/2 - 10, h - 26);
    x.fillStyle = '#05080C'; x.fillRect(0, 0, w, h);
    [['#F87171',25],['#1F2937',50],['#1F2937',100],['#1F2937',200]].forEach(function(a){
      x.strokeStyle = a[0]; x.lineWidth = a[1] === 25 ? 1.5 : 1;
      x.beginPath(); x.arc(cx, cy, R * a[1] / 220, Math.PI, 2 * Math.PI); x.stroke();
    });
    x.fillStyle = '#9CA3AF'; x.font = '8px monospace';
    x.fillText('25', cx + R * 25 / 220 + 3, cy - R * 25 / 220 + 3);
    x.fillText('200 cm', cx - R + 4, cy - R + 10);
    return [cx, cy, R];
  }
  var _drawRadar = window.drawRadar;
  window.drawRadar = function(){
    var c = document.getElementById('radar'); if (!c || !c.width) return;
    if (!window.astra){ if (_drawRadar) _drawRadar(); return; }          // pur démo file://
    var x = c.getContext('2d'), w = c.width, h = c.height;
    var g = radarBase(x, w, h), cx = g[0], cy = g[1], R = g[2];
    if (!astra.live){
      x.fillStyle = '#9CA3AF'; x.font = '11px monospace';
      x.fillText('— en attente de connexion au rover —', 8, 14);
      return;
    }
    S.sweep += 0.08;
    var a = Math.PI + (S.sweep % Math.PI);
    var gr = x.createRadialGradient(cx, cy, 0, cx, cy, R);
    gr.addColorStop(0, 'rgba(74,222,128,0.30)'); gr.addColorStop(1, 'rgba(74,222,128,0)');
    x.fillStyle = gr; x.beginPath(); x.moveTo(cx, cy); x.arc(cx, cy, R, Math.PI, a); x.closePath(); x.fill();
    x.strokeStyle = '#4ADE80'; x.beginPath(); x.moveTo(cx, cy); x.lineTo(cx + R * Math.cos(a), cy + R * Math.sin(a)); x.stroke();
    var pts = (S.scanPts && S.scanPts.length) ? S.scanPts : [];
    var minD = 999;
    pts.forEach(function(pt){
      var ang = (pt[0] - 90) * Math.PI / 180, d = Math.min(pt[1], 220);
      if (pt[1] < minD) minD = pt[1];
      x.fillStyle = pt[1] < 25 ? '#F87171' : pt[1] < 40 ? '#FACC15' : '#4ADE80';
      x.beginPath(); x.arc(cx + Math.sin(ang) * R * d / 220, cy - Math.cos(ang) * R * d / 220, 3, 0, 7); x.fill();
    });
    if (!pts.length) minD = S.dist;
    x.fillStyle = minD < 25 ? '#F87171' : minD < 40 ? '#FACC15' : '#4ADE80';
    x.font = 'bold 13px monospace';
    x.fillText(pts.length ? ('scan ' + pts.length + ' pts · min ' + minD + ' cm') : ('dist ' + S.dist + ' cm'), 8, 14);
  };

  // ---- carte : pas de pont = démo ; pont non live = grille seule ; live = pose réelle ----
  var _drawMap = window.drawMap;
  window.drawMap = function(c, big){
    if (!window.astra){ if (_drawMap) _drawMap(c, big); return; }
    if (!c || !c.width) return;
    var x = c.getContext('2d'), w = c.width, h = c.height;
    x.fillStyle = '#05080C'; x.fillRect(0, 0, w, h);
    x.strokeStyle = '#131c28';
    for (var gx = 0; gx < w; gx += 36){ x.beginPath(); x.moveTo(gx, 0); x.lineTo(gx, h); x.stroke(); }
    for (var gy = 0; gy < h; gy += 36){ x.beginPath(); x.moveTo(0, gy); x.lineTo(w, gy); x.stroke(); }
    var cx = w/2, cy = h/2, sc = big ? 26 : 40;
    x.fillStyle = '#FACC15'; x.font = '16px sans-serif'; x.fillText('★', cx - 60, cy + 50);
    x.fillStyle = '#9CA3AF'; x.font = '9px monospace'; x.fillText('BASE', cx - 66, cy + 62);
    if (!astra.live){
      x.fillStyle = '#9CA3AF'; x.font = '12px monospace';
      x.fillText('— en attente de connexion au rover —', 12, 20);
      return;
    }
    // live : trajectoire réelle + rover réel (S.x/S.y/S.cap mis à jour par odo)
    x.strokeStyle = 'rgba(56,189,248,0.7)'; x.lineWidth = 2; x.beginPath();
    (typeof trail !== 'undefined' ? trail : []).forEach(function(p, i){
      var px = cx + p.x * sc, py = cy - p.y * sc;
      i ? x.lineTo(px, py) : x.moveTo(px, py);
    });
    x.stroke();
    var rx = cx + S.x * sc, ry = cy - S.y * sc, a = -S.cap * Math.PI / 180;
    x.save(); x.translate(rx, ry); x.rotate(a);
    x.fillStyle = '#4ADE80';
    x.beginPath(); x.moveTo(10, 0); x.lineTo(-7, -7); x.lineTo(-7, 7); x.closePath(); x.fill();
    x.restore();
  };

  // ---- vidéo : pas de pont = démo ; pont sans flux = NO SIGNAL ; flux = <img> réel ----
  var _drawVideo = window.drawVideo;
  window.drawVideo = function(){
    if (!window.astra){ if (_drawVideo) _drawVideo(); return; }
    if (astra.video) return;
    var c = document.getElementById('video'); if (!c || !c.width) return;
    var x = c.getContext('2d');
    x.fillStyle = '#05080C'; x.fillRect(0, 0, c.width, c.height);
    x.fillStyle = '#F87171'; x.font = 'bold 15px monospace'; x.textAlign = 'center';
    x.fillText('NO SIGNAL', c.width / 2, c.height / 2 - 8);
    x.fillStyle = '#9CA3AF'; x.font = '11px monospace';
    x.fillText('push vidéo depuis le téléphone, ou "video" dans l\'onglet Dev/Test', c.width / 2, c.height / 2 + 14);
    x.textAlign = 'left';
  };
  // ---- vidéo live : pompe de frames (fetch -> blob -> <img>) ; push (:9090) ou pull (MJPEG téléphone) ----
  var VP = { img: null, mode: null, timer: null, abort: null, seq: -1, lastSeqT: 0, misses: 0, userStopped: false, frames: 0, pullHost: '', lastFrameT: 0, cands: null, candIdx: 0, lastPullUrl: '', gen: 0 };
  function vpImg(){
    if (VP.img && document.getElementById('astra-vid')) return VP.img;
    var img = document.createElement('img'); img.id = 'astra-vid';
    img.onerror = function(){ VP.errs = (VP.errs || 0) + 1; };   // frame non décodable : on garde l'affichage courant, la suivante remplacera
    img.style.cssText = 'position:absolute;inset:6px;width:calc(100% - 12px);height:calc(100% - 12px);object-fit:cover;border-radius:8px;z-index:1;background:#05080C';
    var panel = document.querySelector('.video-wrap .panel');
    if (panel) panel.appendChild(img);
    var hud0 = document.getElementById('hud'); if (hud0) hud0.style.zIndex = 2;   // HUD au-dessus de la vidéo live
    VP.img = img; return img;
  }
  function vpShow(blob){
    var img = vpImg();
    var u = URL.createObjectURL(blob);
    var old = img.dataset.url || null;
    img.dataset.url = u; img.src = u;   // chaque frame reçue remplace la précédente : image toujours animée
    if (old){ try { URL.revokeObjectURL(old); } catch(e){} }   // révoque l'ANCIEN blob APRES avoir posé le nouveau src (sinon course revoke/decode)
    VP.frames++;
    VP.lastFrameT = Date.now();
  }
  function vpIdx(buf, pat, from){
    for (var i = from; i + pat.length <= buf.length; i++){
      var ok = true;
      for (var k = 0; k < pat.length; k++){ if (buf[i + k] !== pat[k]){ ok = false; break; } }
      if (ok) return i;
    }
    return -1;
  }
  // Walk des marqueurs JPEG depuis le SOI en i : indice de fin (exclusif) du VRAI EOI, ou -1 si
  // frame incomplète. Immune aux FFD9 embarqués avant le vrai EOI (miniature EXIF, tables DQT/DHT)
  // : l'ancien code coupait au 1er FFD9 trouvé -> frame tronquée servie -> affichage vert/violet.
  function vpJpegEnd(b, i){
    var p = i + 2, n = b.length;
    while (p + 1 < n){
      if (b[p] !== 0xFF){ p++; continue; }
      var m = b[p + 1];
      if (m === 0xFF){ p++; continue; }
      if (m === 0x00 || m === 0x01 || (m >= 0xD0 && m <= 0xD7)){ p += 2; continue; }   // stuffing FF00 / TEM / RST
      if (m === 0xD8){ p += 2; continue; }                                             // SOI
      if (m === 0xD9) return p + 2;                                                    // EOI
      if (p + 4 > n) return -1;
      if (m === 0xDA){                                                                 // SOS : header (longueur) puis scan entropique
        p += 2 + ((b[p + 2] << 8) | b[p + 3]);
        while (p + 1 < n){
          if (b[p] === 0xFF){
            var m2 = b[p + 1];
            if (m2 === 0x00 || (m2 >= 0xD0 && m2 <= 0xD7)){ p += 2; continue; }            // stuffing/RST dans le scan
            break;                                                                       // vrai marker (EOI, SOS suivant...)
          }
          p++;
        }
        continue;
      }
      p += 2 + ((b[p + 2] << 8) | b[p + 3]);                                           // segment avec longueur
    }
    return -1;
  }
  function stopVideo(){
    if (VP.timer){ clearInterval(VP.timer); VP.timer = null; }
    if (VP.abort){ try { VP.abort.abort(); } catch(e){} VP.abort = null; }
    if (VP.img){ if (VP.img.dataset.url){ try { URL.revokeObjectURL(VP.img.dataset.url); } catch(e){} } VP.img.remove(); VP.img = null; }
    VP.mode = null; VP.seq = -1; VP.lastSeqT = 0; VP.misses = 0;
    if (window.astra) astra.video = false;
  }
  var PRESETS = { sd: 'w=320&h=240&q=55', hd: 'w=640&h=480&q=75', full: 'w=1280&h=720&q=80',
                 relayhd: 'w=640&h=480&q=70&fps=12', relaysd: 'w=480&h=270&q=60&fps=8' };   // relais DERP : qualité/fps réduits = moins de freeze
  // adresses candidates du téléphone : CurAddr (direct, low-latence) d'abord, puis IPs Tailscale, IPv6 entre crochets
  function phoneCandidates(){
    return api.tailscale().then(function(t){
      var cands = [];
      try {
        (t.peers || []).forEach(function(p){
          if (!p.online) return;
          var hosts = [];
          if (p.curaddr) hosts.push(p.curaddr);
          (p.ips || []).forEach(function(ip){ hosts.push(ip); });
          hosts.forEach(function(h){
            if (!h) return;
            var hh = (h.indexOf(':') >= 0 && h.charAt(0) !== '[') ? '[' + h + ']' : h;
            var u = 'http://' + hh + ':8081/video';
            if (cands.indexOf(u) < 0) cands.push(u);
          });
        });
      } catch(e){}
      if (!cands.length) cands.push('http://100.75.57.23:8081/video');
      // dernier recours : IP LAN connue du téléphone (même WiFi, Tailscale coupé) — l'app la affiche dans sa ligne de statut
      var lan = 'http://10.32.196.220:8081/video';
      if (cands.indexOf(lan) < 0) cands.push(lan);
      return cands;
    }).catch(function(){ return ['http://100.75.57.23:8081/video', 'http://10.32.196.220:8081/video']; });
  }
  function startVideoPull(u, preset){
    stopVideo();
    VP.userStopped = false;
    var q = (typeof PRESETS !== 'undefined' && PRESETS[preset]) ? PRESETS[preset] : '';
    var withQ = function(url){ return q ? url + (url.indexOf('?') >= 0 ? '&' : '?') + q : url; };
    if (u){ doPullTry([withQ(u)], 0); return; }
    phoneCandidates().then(function(cands){ doPullTry(cands.map(withQ), 0); });
  }
  function doPullTry(cands, i){
    if (typeof VP === 'undefined' || VP.userStopped) return;
    if (!cands || i >= cands.length){ stopVideo(); log('PULL impossible sur toutes les adresses essayées', 'c-err'); return; }
    doPull(cands[i], cands, i);
  }
  function pullFail(e){
    var c = VP.cands || [], i = VP.candIdx || 0;
    stopVideo();
    if (i + 1 < c.length){
      log('PULL ' + (i + 1) + '/' + c.length + ' échoué (' + e.message + ') -> adresse suivante…', 'c-warn');
      setTimeout(function(){ doPullTry(c, i + 1); }, 600);
    } else {
      log('PULL impossible (' + e.message + ') — app téléphone au 1er plan ?', 'c-err');
    }
  }
  function doPull(u, cands, i){
    stopVideo();   // tue l'éventuelle pompe précédente (sinon 2 flux se superposent sur la même <img>)
    var gen = (VP.gen = (VP.gen || 0) + 1);   // génération : toute pompe d'une génération antérieure est ignorée
    astra.video = true; VP.mode = 'pull';
    VP.pullHost = u.replace(/^https?:\/\//, '').replace(/\/.*$/, '');
    VP.cands = cands || [u]; VP.candIdx = i || 0; VP.lastPullUrl = u;
    log('video PULL <- ' + u + ' (app téléphone au 1er plan)', 'c-ok');
    VP.abort = new AbortController();
    fetch(u, { signal: VP.abort.signal, cache: 'no-store' }).then(function(r){
      if (!r.ok || !r.body) throw new Error('HTTP ' + r.status);
      var reader = r.body.getReader();
      var buf = new Uint8Array(0);
      var SOI = [0xFF, 0xD8], EOI = [0xFF, 0xD9];
      (function pump(){
        reader.read().then(function(d){
          if (VP.mode !== 'pull' || VP.gen !== gen) return;   // pompe morte (reconnexion) : on ignore
          if (d.done) throw new Error('stream fermé par le téléphone');
          var nb = new Uint8Array(buf.length + d.value.length);
          nb.set(buf, 0); nb.set(d.value, buf.length); buf = nb;
          for (;;){
            var i = vpIdx(buf, SOI, 0);
            if (i < 0){ buf = buf.slice(-1); break; }
            var e = vpJpegEnd(buf, i);   // vrai EOI via walk des marqueurs (pas le 1er FFD9 venu)
            if (e < 0){ if (i > 0) buf = buf.slice(i); break; }   // frame incomplète : attendre la suite (buffer élagué depuis le SOI)
            var fr = buf.slice(i, e);
            if (fr.length >= 4 && fr[fr.length - 2] === 0xFF && fr[fr.length - 1] === 0xD9) vpShow(new Blob([fr], { type: 'image/jpeg' }));
            // sinon frame invalide -> on la saute, l'image précédente reste affichée (fallback)
            buf = buf.slice(e);
          }
          if (buf.length > 4000000) buf = buf.slice(-2000000);
          pump();
        }).catch(function(e){
          if (VP.mode !== 'pull' || VP.gen !== gen) return;
          pullFail(e);
        });
      })();
    }).catch(function(e){
      if (VP.mode !== 'pull' || VP.gen !== gen) return;
      pullFail(e);
    });
  }
  // watchdog anti-stall : seuil ADAPTATIF — 4 s en lien direct, 10 s en relais DERP (test longue durée : relais stable mais jitter ~400 ms, ne jamais couper avant 10 s)
  setInterval(function(){
    if (!window.astra || !astra.video || VP.mode !== 'pull' || !VP.lastFrameT) return;
    var th = (astra.link && astra.link.direct) ? 4000 : 10000;
    var stale = Date.now() - VP.lastFrameT;
    if (stale > th){
      log('stream PULL stallé depuis ' + Math.round(stale / 1000) + ' s (seuil ' + (th / 1000) + ' s ' + ((astra.link && astra.link.direct) ? 'direct' : 'relais') + ') -> reconnexion', 'c-warn');
      var c = (VP.cands && VP.cands.length) ? VP.cands : [VP.lastPullUrl];
      doPullTry(c, ((VP.candIdx || 0) + 1) % c.length);
    }
  }, 2000);
  function startVideoPush(){
    stopVideo();
    VP.userStopped = false;
    astra.video = true; VP.mode = 'push'; VP.seq = -1; VP.lastSeqT = Date.now(); VP.misses = 0;
    log('video PUSH <- /frame.jpg (écoute :9090)', 'c-ok');
    VP.timer = setInterval(function(){
      if (VP.mode !== 'push') return;
      fetch('/frame.jpg?_=' + Date.now(), { cache: 'no-store' }).then(function(r){
        if (VP.mode !== 'push') return;
        if (r.status === 204){
          VP.misses++;
          if (VP.misses > 100){ log('aucune frame push depuis ~7 s -> bascule auto PULL', 'c-warn'); startVideoPull(); }
          return;
        }
        if (!r.ok) return;
        var seq = parseInt(r.headers.get('X-Frame-Seq') || '-1', 10);
        r.blob().then(function(b){
          if (VP.mode !== 'push') return;
          vpShow(b);
          if (seq >= 0 && seq !== VP.seq){ VP.seq = seq; VP.lastSeqT = Date.now(); }
          else if (VP.seq >= 0 && Date.now() - VP.lastSeqT > 2500){
            log('frame push périmée (seq inchangé depuis 2,5 s) -> bascule auto PULL', 'c-warn');
            startVideoPull();
          }
        });
      }).catch(function(){});
    }, 66);   // poll push à ~15 Hz pour limiter la latence d'affichage
  }
  function startVideoSmart(){
    fetch('/frame.jpg', { cache: 'no-store' }).then(function(r){
      var ct = r.headers.get('Content-Type') || '';
      if (r.ok && ct.indexOf('image') === 0) startVideoPush();
      else { log('aucune frame push sur :9090 (HTTP ' + r.status + ') -> PULL direct', 'c-warn'); startVideoPull(); }
    }).catch(function(){ startVideoPull(); });
  }
  // ---- le bouton FPV du cockpit démarre aussi le flux vidéo s'il est absent ----
  var _tfpv = document.getElementById('tgl-fpv');
  if (_tfpv) _tfpv.addEventListener('click', function(){ if (window.astra && !astra.video) startVideoSmart(); });

  // ---- connexion auto + status 1 Hz (source de vérité) ----
  api.default_host().then(function(host){
    if (host){
      return api.connect(host, 4242, null).then(function(res){
        if (res && res.ok){ api.send('telemetry 1'); astra.live = true; log('● connecté à ' + host + ' (telemetry on)', 'c-ok'); }
        else log('⚠ rover non joignable (' + host + ') : ' + JSON.stringify(res) + ' — état réel: DÉCONNECTÉ. Dev/Test: "connect <host>"', 'c-warn');
      });
    }
    log('⚠ aucun profil dans rover_conn.json — DÉCONNECTÉ. Dev/Test: "connect <host>"', 'c-warn');
  }).catch(function(e){ log('init err: ' + e, 'c-err'); });
  // ---- vidéo AUTO au démarrage : pull full (1280x720 q80) dès qu'un peer Tailscale est en ligne ----
  var autoVid = { lastLog: '' };
  function autoVideo(){
    if (typeof VP === 'undefined' || VP.userStopped) return;   // arrêt manuel demandé -> on ne relance pas
    if (!window.astra || astra.video) return;
    api.tailscale().then(function(t){
      var online = false, ip = null, direct = false;
      try { (t.peers || []).forEach(function(p){ if (p.online){ online = true; if (p.direct) direct = true; if (!ip && p.ips && p.ips.length) ip = p.ips[0]; } }); } catch(e){}
      if (!online) return;
      var preset = direct ? 'full' : 'relaysd';   // direct = full 1280x720 ; relais DERP = 480x270 q60 @8fps (stabilité, testé stable à 11 fps en sd)
      if (autoVid.lastLog !== 'try'){ autoVid.lastLog = 'try'; log('▶ démarrage auto : pull ' + preset + ' vers ' + (ip || '?') + ':8081 …', 'c-info'); }
      startVideoPull(null, preset);
    }).catch(function(){});
  }
  setTimeout(autoVideo, 800);      // laisse le pont s'initialiser (PRESETS/VP assignés)
  setInterval(autoVideo, 10000);   // réessaie toutes les 10 s tant qu'aucune vidéo n'est active
  setInterval(function(){
    if (typeof S === 'undefined') return;
    if (driveActive()) return;         // en mouvement : pas de poll status (budget cmd/s réservé move/stop)
    api.status().then(function(txt){
      var st = null; try { st = JSON.parse(txt); } catch(e){}
      var alive = !!(st && st.alive);
      astra.live = alive;
      if (st){
        if (typeof st.bat === 'number') S.bat = st.bat;
        if (typeof st.rssi === 'number') S.rssi = st.rssi;
        if (typeof st.lockout !== 'undefined') S.lockout = st.lockout;
        if (typeof st.temp_c === 'number') S.temp = st.temp_c;
      }
      var cs = document.getElementById('conn-state');
      if (cs){ cs.textContent = alive ? 'CONNECTÉ' : 'DÉCONNECTÉ ⚠'; cs.style.color = alive ? '' : 'var(--danger)'; }
      var cd = document.getElementById('conn-dot');
      if (cd){ cd.style.background = alive ? 'var(--ok)' : 'var(--danger)'; cd.style.boxShadow = alive ? '0 0 6px var(--ok)' : '0 0 6px var(--danger)'; }
      var bc = document.getElementById('btn-conn');
      if (bc) bc.textContent = alive ? '⏻ Déconnecter' : '🔌 Connecter';
    }).catch(function(){ astra.live = false; });
  }, 1000);
  // ---- RTT réel ping/pong (1 Hz, suspendu en conduite : budget cmd au pilotage) ----
  setInterval(function(){
    if (driveActive()) return;
    api.ping().then(function(ms){
      var h = document.getElementById('h-rtt');
      if (h) h.textContent = (ms >= 0 ? ms : '--');
      if (ms >= 0 && typeof S !== 'undefined') S.rtt = ms;
    }).catch(function(){});
  }, 1000);
  } catch(e){
    document.title = '🛰️ ASTRA-ROVER — PONT ERREUR';
    console.error('[astra] injection a planté:', e);
    if (window.pushLogText) pushLogText('PONT ERREUR: ' + e, 'c-err');
  }
})();
"""


def _lancer_webview(bridge, html, debug):
    """Mode embarqué PyWebView. True si OK, False si plantage (bug WebView2 connu) -> fallback serveur."""
    webview = _ensure_pywebview()
    if webview is None:
        return False
    try:
        window = webview.create_window('Astra-Rover — Command Deck (web v2)',
                                        html=sanitize_page(html), width=1520, height=920, js_api=bridge)
        bridge.window = window

        def _inject():
            for _ in range(60):
                try:
                    if webview.windows:
                        webview.windows[0].evaluate_js(BRIDGE_JS)
                        return
                except Exception:
                    pass
                time.sleep(0.25)

        threading.Thread(target=_inject, daemon=True).start()
        webview.start(debug=debug)
        return True
    except Exception:
        print('[rover_webui] webview plante (bug WebView2 connu ?) — fallback serveur+navigateur.')
        traceback.print_exc()
        return False


def lancer_webui(html_path=None, debug=False, port=None, mode='auto'):
    html_path = html_path or HTML_PATH
    try:
        with open(html_path, 'r', encoding='utf-8') as f:
            html = f.read()
    except Exception:
        print('[rover_webui] HTML introuvable : %s' % html_path)
        traceback.print_exc()
        return None
    if port is None:
        for a in sys.argv[1:]:
            if a.startswith('--port='):
                try:
                    port = int(a.split('=', 1)[1])
                except ValueError:
                    pass
        port = port or DEFAULT_PORT

    bridge = Bridge()
    threading.Thread(target=_auto_connect, args=(bridge,), daemon=True).start()
    threading.Thread(target=bridge._pump, daemon=True).start()
    threading.Thread(target=_keepalive_loop, args=(bridge,), daemon=True).start()
    threading.Thread(target=bridge._tailscale_refresh_loop, daemon=True).start()   # cache tailscale, /api/tailscale non bloquant

    if mode == 'webview' or (mode == 'auto' and '--webview' in sys.argv):
        if _lancer_webview(bridge, html, debug):
            return None
        # sinon fallback automatique : serveur + navigateur
    httpd, url = lancer_serveur(bridge, html_path, port=port, ouvrir=True)
    if httpd is None:            # une instance à jour tournait déjà : rien à lancer
        print('[rover_webui] réutilisation de %s — ce processus se termine.' % url)
        return None
    print('[rover_webui] Interface prete : %s   (Ctrl+C pour arreter)' % url)
    try:
        while True:
            time.sleep(3600)
    except KeyboardInterrupt:
        print('\n[rover_webui] arret demande.')
        httpd.shutdown()
    return httpd


if __name__ == '__main__':
    mode = 'webview' if '--webview' in sys.argv else 'auto'
    lancer_webui(debug='--debug' in sys.argv, mode=mode)
