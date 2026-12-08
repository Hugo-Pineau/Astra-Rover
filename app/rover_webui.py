"""Interface web v2 Â« Command Deck Â» servie en local par rover_app â€” opÃ©rationnelle, honnÃªte, sans crash.

Lancement (depuis VS Code : tÃ¢che "â–¶ Lancer Astra-Rover (interface web)", ou terminal) :
    py app\\rover_app.py                 # serveur local http://127.0.0.1:8765 + navigateur (DÃ‰FAUT, stable)
    py app\\rover_app.py --port=9000     # autre port
    py app\\rover_app.py --webview       # fenÃªtre PyWebView embarquÃ©e (optionnel ; si WebView2 plante,
                                         #   fallback auto sur serveur+navigateur)
    py app\\rover_app.py --tk            # ancienne interface tkinter (legacy)

UI : webapp_v2.html (racine projet) = copie conforme de mockup_interface.html.
Le serveur sert cette page en la SANITISANT (plus aucune valeur fictive codÃ©e en dur :
pas de "CONNECTÃ‰", pas de "7,62 V" initiaux) et en y injectant BRIDGE_JS.

RÃ¨gle d'honnÃªtetÃ© : tant que /api/status ne rÃ©pond pas alive:true -> pastille
"DÃ‰CONNECTÃ‰ âš ", vidÃ©o "NO SIGNAL", radar/carte en attente, console vide, AUCUNE
animation dÃ©mo, et /api/send renvoie ok:false (aucune commande fantÃ´me).
La dÃ©mo animÃ©e ne tourne que si on ouvre le fichier HTML directement (file://, sans serveur).

API HTTP :
    GET /  /frame.jpg  /api/status  /api/send?cmd=  /api/cmd?cmd=&t=  /api/connect?host=&port=&token=
    /api/disconnect  /api/default_host  /api/profiles  /api/video  /api/events (SSE tl/warn/err)
"""

import json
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
    """Pont rover <-> UI, indÃ©pendant du transport (HTTP ou pywebview)."""

    def __init__(self):
        self.r = None
        self.window = None
        self._lock = threading.Lock()
        self._log = deque(maxlen=300)
        self._push = None
        self._sse_cond = threading.Condition()
        self._sse_lines = deque(maxlen=500)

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
                    r.send('telemetry 1', quiet=True)
                except Exception:
                    pass
            return {'ok': ok, 'host': str(host), 'port': int(port or PORT)}

    def disconnect(self):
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
        """Commande brute. False si non connectÃ© â€” aucune commande fantÃ´me."""
        with self._lock:
            r = self.r
        if r is not None and getattr(r, 'alive', False):
            return bool(r.send(str(cmd)))
        return False

    def cmd(self, cmd, timeout=2.0):
        with self._lock:
            r = self.r
        if r is None or not getattr(r, 'alive', False):
            return ''
        r.send(str(cmd), quiet=True)
        try:
            return '\n'.join(r.lines(float(timeout)))
        except Exception as e:
            return 'err ' + str(e)

    def status(self):
        """JSON avec 'alive' rÃ©el â€” seule source de vÃ©ritÃ© pour l'Ã©tat CONNECTÃ‰."""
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
        """Ã‰tat Tailscale du PC : backend, peers online, et ping du rover via le tailnet."""
        import shutil
        import subprocess
        if shutil.which('tailscale') is None:
            return json.dumps({'ok': False, 'erreur': 'tailscale CLI absent sur ce PC'})
        try:
            r = subprocess.run(['tailscale', 'status', '--json'], capture_output=True, text=True, timeout=8)
            data = json.loads(r.stdout) if r.stdout.strip().startswith('{') else {}
            backend = data.get('BackendState', '?')
            me = data.get('Self', {}) or {}
            peers = []
            for k, p in (data.get('Peer') or {}).items():
                peers.append({'name': p.get('HostName'), 'ips': p.get('TailscaleIPs') or [],
                              'online': bool(p.get('Online')), 'direct': bool(p.get('CurAddr'))})
            out = {'ok': backend == 'Running', 'backend': backend,
                   'moi': {'name': me.get('HostName'), 'ips': me.get('TailscaleIPs') or []},
                   'peers': peers}
            try:
                pr = subprocess.run(['tailscale', 'ping', '--timeout', '2s', '10.194.178.52'],
                                    capture_output=True, text=True, timeout=6)
                txt = (pr.stdout or '') + (pr.stderr or '')
                out['ping_rover'] = txt.strip().splitlines()[-1] if txt.strip() else 'timeout'
            except Exception as e:
                out['ping_rover'] = 'err %s' % e
            return json.dumps(out, ensure_ascii=False)
        except Exception as e:
            return json.dumps({'ok': False, 'erreur': str(e)})

    def ping_rtt(self):
        """RTT rÃ©el en ms : envoie 'ping', attend 'pong' (sinon -1 si non connectÃ©)."""
        with self._lock:
            r = self.r
        if r is None or not getattr(r, 'alive', False):
            return -1
        t0 = time.time()
        try:
            r.send('ping', quiet=True)
        except Exception:
            return -1
        end = t0 + 2.0
        while time.time() < end:
            try:
                k, v = r.q.get(timeout=0.1)
            except queue.Empty:
                continue
            if k == 'line' and str(v).strip() == 'pong':
                return int((time.time() - t0) * 1000)
            try:
                r.q.put((k, v))  # remet dans la file (le pump/les autres consommateurs)
            except Exception:
                pass
        return -1

    def start_video(self, port=9090):
        try:
            if self._push is None:
                self._push = PushReader(int(port), self.log)
                self._push.start()
                self.log('video push: Ã©coute :%d' % int(port))
            return True
        except Exception as e:
            self.log('start_video err: %s' % e)
            return False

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
        """Pousse tl/warn/err vers SSE (/api/events) et vers la webview si prÃ©sente."""
        while True:
            try:
                with self._lock:
                    r = self.r
                if r is None or not getattr(r, 'alive', False):
                    time.sleep(0.4)
                    continue
                for l in r.lines(0.5):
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
                        try:
                            r.q.put(('line', l))
                        except Exception:
                            pass
            except Exception:
                time.sleep(0.4)


def _auto_connect(bridge, delai=1.0):
    try:
        time.sleep(delai)
        host = bridge.default_host()
        if not host:
            print('[rover_webui] aucun profil dans rover_conn.json â€” connexion manuelle: /api/connect?host=...')
            return
        res = bridge.connect(host, PORT, None)
        print('[rover_webui] connexion auto -> %s : %s' % (host, res))
    except Exception:
        print('[rover_webui] auto_connect a plantÃ© :')
        traceback.print_exc()


# ================================================================ sanitisation du HTML servi
# Supprime les valeurs fictives codÃ©es en dur dans la maquette AVANT injection du pont.
SANITIZE = [
    ('<title>Astra-Rover Command Deck â€” Maquette</title>',
     '<title>Astra-Rover Command Deck â€” LIVE (serveur local)</title>'),
    ('<span id="conn-state">CONNECTÃ‰</span> 10.194.178.52 Â· tailnet Â· RTT <span id="h-rtt" class="mono">23</span> ms',
     '<span id="conn-state" style="color:var(--danger)">DÃ‰CONNECTÃ‰ âš </span> Â· RTT <span id="h-rtt" class="mono">--</span> ms'),
    ('id="g-bat">7,62 V', 'id="g-bat">--'),
    ('id="g-rssi">-52 dBm', 'id="g-rssi">--'),
    ('id="g-rtt">23 ms', 'id="g-rtt">--'),
    ('id="g-temp">41,2 Â°C', 'id="g-temp">--'),
    ('id="g-tilt">1,2Â°', 'id="g-tilt">--'),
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


# ================================================================ page servie (jamais pÃ©rimÃ©e)
_PAGE_LOCK = threading.Lock()
_PAGE_CACHE = {}          # {'key': (mtime_ns, size), 'page': str}


def page_servie(html_path):
    """Page sanitizÃ©e (+ emplacement du pont), RELUE dÃ¨s que le fichier change.

    Bug corrigÃ© : la page Ã©tait lue UNE SEULE FOIS au dÃ©marrage du serveur. Une
    instance dÃ©jÃ  lancÃ©e resservait donc indÃ©finiment l'ancienne page (dÃ©mo,
    faux Â« CONNECTÃ‰ Â») alors que les correctifs Ã©taient bien sur le disque â€” et
    comme un port occupÃ© fait basculer sur le port suivant, le navigateur
    pouvait atterrir sur cette copie pÃ©rimÃ©e. Ici : mtime+taille â†’ relecture
    immÃ©diate, donc plus aucune page figÃ©e en RAM.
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
                    # empreinte de la page RÃ‰ELLEMENT servie : permet Ã  une 2e
                    # instance de dÃ©tecter qu'elle tourne avec du code pÃ©rimÃ©.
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
                    if f is None:
                        self.send_response(204)
                        self.end_headers()
                        return
                    self.send_response(200)
                    self.send_header('Content-Type', 'image/jpeg')
                    self.send_header('Cache-Control', 'no-store')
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
    """DÃ©crit l'instance Astra dÃ©jÃ  prÃ©sente sur `url`, None si ce n'est pas elle.

    /api/version donne l'empreinte de la page servie (ajoutÃ©e avec ce correctif) ;
    les instances ANTÃ‰RIEURES n'ont pas cette route : on les reconnaÃ®t quand mÃªme
    Ã  /api/status, avec une empreinte inconnue, pour pouvoir prÃ©venir au lieu de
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
    # PAS de SO_REUSEADDR : un port dÃ©jÃ  liÃ© = une autre instance tourne dÃ©jÃ .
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
            # Port occupÃ© : on ne dÃ©marre PAS un doublon muet (c'Ã©tait la cause
            # du Â« l'UI affiche encore la dÃ©mo Â» : une 2e instance servait une
            # page figÃ©e en RAM sur le port suivant et le navigateur s'y ouvrait).
            url_existante = 'http://127.0.0.1:%d/' % p
            info = _sonde_instance(url_existante)
            if info is None:
                continue          # occupÃ© par autre chose -> port suivant
            a_jour = (disque_key is not None and info.get('page_mtime') is not None
                      and (info.get('page_mtime'), info.get('page_size')) == disque_key)
            if a_jour:
                print('[rover_webui] instance dÃ©jÃ  active sur %s (pid %s) â€” rÃ©utilisÃ©e, '
                      'aucun 2e serveur lancÃ©.' % (url_existante, info.get('pid')))
                if ouvrir:
                    try:
                        webbrowser.open(url_existante)
                    except Exception:
                        pass
                return None, url_existante
            if info.get('pid') == '?':
                print('[rover_webui] ATTENTION : ancienne instance Astra sur %s (sans /api/version) : '
                      'elle sert une page peut-Ãªtre PÃ‰RIMÃ‰E (dÃ©mo, faux Â« CONNECTÃ‰ Â»).'
                      % url_existante)
                print('[rover_webui]            fermez sa fenÃªtre/console pour la libÃ©rer, '
                      'sinon cette instance dÃ©marre Ã  cÃ´tÃ© avec le code Ã  jour.')
            else:
                print('[rover_webui] ATTENTION : instance PÃ‰RIMÃ‰E sur %s (pid %s, page de %s octets) '
                      'alors que le disque en fait %s : elle sert une ANCIENNE page.'
                      % (url_existante, info.get('pid'), info.get('page_size'),
                         disque_key[1] if disque_key else '?'))
                print('[rover_webui]            arrÃªtez-la puis relancez :  '
                      'Stop-Process -Id %s' % info.get('pid'))
            continue              # page pÃ©rimÃ©e -> on dÃ©marre Ã  cÃ´tÃ© (code Ã  jour)
    if httpd is None:
        raise RuntimeError('ports %d-%d tous occupÃ©s' % (port, port + 19))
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


# Script injectÃ© dans la page servie (et en mode webview). AUCUN changement visuel.
# RÃ¨gle d'honnÃªtetÃ© : si le pont est prÃ©sent, AUCUNE donnÃ©e dÃ©mo n'est montrÃ©e/animÃ©e.
# file:// pur (sans serveur, sans webview) = dÃ©mo complÃ¨te, c'est le seul cas Â« dÃ©mo Â».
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
      tailscale: function(){ return fetch('/api/tailscale').then(j); },
      connect: function(h, po, tk){ return fetch('/api/connect?host=' + encodeURIComponent(h) + '&port=' + (po || 4242) + (tk ? '&token=' + encodeURIComponent(tk) : '')).then(j); },
      disconnect: function(){ return fetch('/api/disconnect').then(j); },
      default_host: function(){ return fetch('/api/default_host').then(function(r){ return r.text(); }); },
      start_video: function(){ return fetch('/api/video').then(j).then(function(o){ return o.ok ? '/frame.jpg' : ''; }); }
    };
  }
  window.astraApi = api;
  var log = function(m, cls){ if (window.pushLogText) pushLogText(m, cls || 'c-info'); };

  // --- marqueur VISIBLE : si le titre ne contient pas "PONT ACTIF", la page tourne en pur dÃ©mo ---
  document.title = 'ðŸ›°ï¸ ASTRA-ROVER â€” PONT ACTIF';
  console.log('[astra] pont actif, mode=' + (isPy ? 'pywebview' : 'http') + ' â€” Dev: 5 clics logo ou "d" x3');

  // --- purge des logs/console de dÃ©mo dÃ©jÃ  affichÃ©s au chargement ---
  var c0 = document.getElementById('console'); if (c0) c0.innerHTML = '';
  var m0 = document.getElementById('mlog'); if (m0) m0.innerHTML = '';
  // --- plus aucun log fictif ensuite ---
  window.pushLog = function(){};
  // --- plus de progression mission fictive ---
  if (typeof S !== 'undefined'){
    ['prog','surf','tsec','obs'].forEach(function(k){
      try { Object.defineProperty(S, k, { configurable:true, get:function(){ return S['_' + k] !== undefined ? S['_' + k] : 0; }, set:function(v){ S['_' + k] = v; } }); } catch(e){}
    });
    // S.offline reflÃ¨te l'Ã©tat live rÃ©el (l'animation dÃ©mo de la page suit cet Ã©tat)
    try { Object.defineProperty(S, 'offline', { configurable:true, get:function(){ return !(window.astra && astra.live); }, set:function(v){} }); } catch(e){ S.offline = true; }
    // bloc dÃ©mo de la page PERMANENTMENT gelÃ© quand le pont est prÃ©sent (S.stopped forcÃ© Ã  true)
    try { Object.defineProperty(S, 'stopped', { configurable:true, get:function(){ return true; }, set:function(v){} }); } catch(e){ S.stopped = true; }
  }
  // Ã©tat initial honnÃªte
  var cs0 = document.getElementById('conn-state');
  if (cs0){ cs0.textContent = 'DÃ‰CONNECTÃ‰ âš '; cs0.style.color = 'var(--danger)'; }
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
      }
      if (p[0] !== 'tl') log(l, p[0] === 'err' ? 'c-err' : (p[0] === 'warn' ? 'c-warn' : 'c-info'));
    }
  };
  // SSE : tÃ©lÃ©mÃ©trie live (mode serveur)
  if (!isPy && window.EventSource){
    try { var es = new EventSource('/api/events'); es.onmessage = function(ev){ astra.onLine(ev.data); }; } catch(e){}
  }

  // ---- STOP rÃ©el ----
  var _fakeStop = window.fakeStop;
  window.fakeStop = function(){ astra.send('stop'); keys = {}; if (_fakeStop) _fakeStop(); };
  // ---- console dev rÃ©elle ----
  var _devSend = window.devSend;
  window.devSend = function(c){
    var v = String(c || (document.getElementById('dev-cmd') || {}).value || '').trim();
    if (v.indexOf('connect ') === 0){
      var a = v.split(/\s+/);
      api.connect(a[1], +(a[2] || 4242), a[3] || null).then(function(r){
        log('connect -> ' + JSON.stringify(r), r && r.ok ? 'c-ok' : 'c-err');
        if (r && r.ok){ api.send('telemetry 1'); astra.live = true; }
      });
    } else if (v === 'video'){
      api.start_video().then(function(u){
        if (u){ astra.video = true; makeVideoImg(u); log('video push -> ' + u, 'c-ok'); }
        else log('video push indisponible (le tÃ©lÃ©phone doit pousser sur :9090)', 'c-warn');
      });
    } else if (v){
      // envoi + on affiche la VRAIE rÃ©ponse du rover (pong, ok, err...)
      api.cmd(v, 2).then(function(r){ if (r) log('< ' + String(r).replace(/\n/g, ' | '), 'c-ok'); });
    }
    if (_devSend) _devSend(c);
  };
  // ---- clavier ZQSD / A E / flÃ¨ches / ESPACE (signes = DIRS tkinter) ----
  var DIRS = { z:[100,0,0], s:[-100,0,0], q:[0,-100,0], d:[0,100,0], a:[0,0,-100], e:[0,0,100],
               arrowup:[100,0,0], arrowdown:[-100,0,0], arrowleft:[0,-100,0], arrowright:[0,100,0] };
  var keys = {};
  document.addEventListener('keydown', function(e){
    var k = e.key.toLowerCase();
    if (k === ' '){ e.preventDefault(); window.fakeStop(); return; }
    if (DIRS[k]){ e.preventDefault(); keys[k] = true; }
  });
  document.addEventListener('keyup', function(e){ var k = e.key.toLowerCase(); if (DIRS[k]) keys[k] = false; });
  window.addEventListener('blur', function(){ keys = {}; astra.send('stop'); });
  // ---- move Ã  20 Hz, uniquement si connectÃ© ----
  var wasMoving = false;
  setInterval(function(){
    if (typeof S === 'undefined') return;
    var vx = 0, vy = 0, w = 0, active = false;
    for (var k in keys){ if (keys[k] && DIRS[k]){ vx += DIRS[k][0]; vy += DIRS[k][1]; w += DIRS[k][2]; active = true; } }
    if (typeof joyL !== 'undefined' && joyL && (Math.abs(joyL.x) > 0.08 || Math.abs(joyL.y) > 0.08)){ vx = Math.round(joyL.x * 100); vy = Math.round(-joyL.y * 100); active = true; }
    vx = Math.max(-100, Math.min(100, vx)); vy = Math.max(-100, Math.min(100, vy)); w = Math.max(-100, Math.min(100, w));
    if (active && astra.live){ astra.send('move ' + vx + ' ' + vy + ' ' + w); wasMoving = true; }
    else if (wasMoving){ astra.send('stop'); wasMoving = false; }
  }, 50);
  // ---- slider vitesse ----
  var sp = document.getElementById('speed');
  if (sp) sp.addEventListener('input', function(){ astra.send('speed ' + sp.value); });
  // ---- odo / dist / scan rÃ©els ----
  setInterval(function(){
    if (typeof S === 'undefined' || !astra.live) return;
    astra.cmd('odo', 1).then(function(o){
      if (!o) return;
      var mx = /x=(-?[\d.]+)/.exec(o), my = /y=(-?[\d.]+)/.exec(o), mt = /(?:th|cap|h)=(-?[\d.]+)/.exec(o);
      if (mx) S.x = parseFloat(mx[1]);
      if (my) S.y = parseFloat(my[1]);
      if (mt) S.cap = ((parseFloat(mt[1]) % 360) + 360) % 360;
    });
  }, 500);
  setInterval(function(){
    if (typeof S === 'undefined' || !astra.live) return;
    astra.cmd('dist', 1).then(function(d){
      var m = /([\d.]+)/.exec(d || '');
      if (m) S.dist = Math.round(parseFloat(m[1]));
    });
  }, 1500);
  setInterval(function(){
    if (typeof S === 'undefined' || !astra.live) return;
    astra.cmd('scan', 2.5).then(function(sc){
      if (!sc) return;
      var pts = [];
      sc.split('\n').forEach(function(l){
        var p = l.split(' ');
        if (p[0] === 'pt' && p[2] && p[2] !== 'None') pts.push([parseFloat(p[1]), parseFloat(p[2])]);
      });
      if (pts.length) S.scanPts = pts;
    });
  }, 3000);

  // ---- radar : 3 modes â€” pas de pont = dÃ©mo ; pont non live = grille seule ; live = vrais points ----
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
    if (!window.astra){ if (_drawRadar) _drawRadar(); return; }          // pur dÃ©mo file://
    var x = c.getContext('2d'), w = c.width, h = c.height;
    var g = radarBase(x, w, h), cx = g[0], cy = g[1], R = g[2];
    if (!astra.live){
      x.fillStyle = '#9CA3AF'; x.font = '11px monospace';
      x.fillText('â€” en attente de connexion au rover â€”', 8, 14);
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
    x.fillText(pts.length ? ('scan ' + pts.length + ' pts Â· min ' + minD + ' cm') : ('dist ' + S.dist + ' cm'), 8, 14);
  };

  // ---- carte : pas de pont = dÃ©mo ; pont non live = grille seule ; live = pose rÃ©elle ----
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
    x.fillStyle = '#FACC15'; x.font = '16px sans-serif'; x.fillText('â˜…', cx - 60, cy + 50);
    x.fillStyle = '#9CA3AF'; x.font = '9px monospace'; x.fillText('BASE', cx - 66, cy + 62);
    if (!astra.live){
      x.fillStyle = '#9CA3AF'; x.font = '12px monospace';
      x.fillText('â€” en attente de connexion au rover â€”', 12, 20);
      return;
    }
    // live : trajectoire rÃ©elle + rover rÃ©el (S.x/S.y/S.cap mis Ã  jour par odo)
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

  // ---- vidÃ©o : pas de pont = dÃ©mo ; pont sans flux = NO SIGNAL ; flux = <img> rÃ©el ----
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
    x.fillText('push vidÃ©o depuis le tÃ©lÃ©phone, ou "video" dans l\'onglet Dev/Test', c.width / 2, c.height / 2 + 14);
    x.textAlign = 'left';
  };
  function makeVideoImg(url){
    if (document.getElementById('astra-vid')) return;
    var img = document.createElement('img'); img.id = 'astra-vid';
    img.style.cssText = 'position:absolute;inset:6px;width:calc(100% - 12px);height:calc(100% - 12px);object-fit:cover;border-radius:8px;z-index:1';
    var panel = document.querySelector('.video-wrap .panel');
    if (panel) panel.appendChild(img);
    setInterval(function(){ img.src = url + '?_=' + Date.now(); }, 100);
  }

  // ---- connexion auto + status 1 Hz (source de vÃ©ritÃ©) ----
  api.default_host().then(function(host){
    if (host){
      return api.connect(host, 4242, null).then(function(res){
        if (res && res.ok){ api.send('telemetry 1'); astra.live = true; log('â— connectÃ© Ã  ' + host + ' (telemetry on)', 'c-ok'); }
        else log('âš  rover non joignable (' + host + ') : ' + JSON.stringify(res) + ' â€” Ã©tat rÃ©el: DÃ‰CONNECTÃ‰. Dev/Test: "connect <host>"', 'c-warn');
      });
    }
    log('âš  aucun profil dans rover_conn.json â€” DÃ‰CONNECTÃ‰. Dev/Test: "connect <host>"', 'c-warn');
  }).catch(function(e){ log('init err: ' + e, 'c-err'); });
  setInterval(function(){
    if (typeof S === 'undefined') return;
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
      if (cs){ cs.textContent = alive ? 'CONNECTÃ‰' : 'DÃ‰CONNECTÃ‰ âš '; cs.style.color = alive ? '' : 'var(--danger)'; }
      var cd = document.getElementById('conn-dot');
      if (cd){ cd.style.background = alive ? 'var(--ok)' : 'var(--danger)'; cd.style.boxShadow = alive ? '0 0 6px var(--ok)' : '0 0 6px var(--danger)'; }
      var bc = document.getElementById('btn-conn');
      if (bc) bc.textContent = alive ? 'â» DÃ©connecter' : 'ðŸ”Œ Connecter';
    }).catch(function(){ astra.live = false; });
  }, 1000);
  // ---- RTT rÃ©el ping/pong (1 Hz) ----
  setInterval(function(){
    api.ping().then(function(ms){
      var h = document.getElementById('h-rtt');
      if (h) h.textContent = (ms >= 0 ? ms : '--');
      if (ms >= 0 && typeof S !== 'undefined') S.rtt = ms;
    }).catch(function(){});
  }, 1000);
  } catch(e){
    document.title = 'ðŸ›°ï¸ ASTRA-ROVER â€” PONT ERREUR';
    console.error('[astra] injection a plantÃ©:', e);
    if (window.pushLogText) pushLogText('PONT ERREUR: ' + e, 'c-err');
  }
})();
"""


def _lancer_webview(bridge, html, debug):
    """Mode embarquÃ© PyWebView. True si OK, False si plantage (bug WebView2 connu) -> fallback serveur."""
    webview = _ensure_pywebview()
    if webview is None:
        return False
    try:
        window = webview.create_window('Astra-Rover â€” Command Deck (web v2)',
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
        print('[rover_webui] webview plante (bug WebView2 connu ?) â€” fallback serveur+navigateur.')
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

    if mode == 'webview' or (mode == 'auto' and '--webview' in sys.argv):
        if _lancer_webview(bridge, html, debug):
            return None
        # sinon fallback automatique : serveur + navigateur
    httpd, url = lancer_serveur(bridge, html_path, port=port, ouvrir=True)
    if httpd is None:            # une instance Ã  jour tournait dÃ©jÃ  : rien Ã  lancer
        print('[rover_webui] rÃ©utilisation de %s â€” ce processus se termine.' % url)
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
