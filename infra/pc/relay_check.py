<<<<<<< HEAD
Ã¯Â»Â¿#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""relay_check.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â test de bout en bout du lien PC -> Internet -> tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone -> rover.

ÃƒÆ’Ã¢â€šÂ¬ lancer sur le PC, sans l'interface graphique, pour valider la chaÃƒÆ’Ã‚Â®ne avant
d'ouvrir l'app. Il fait exactement ce que fait rover_app.py (banniÃƒÆ’Ã‚Â¨re 'hello',
'auth <token>', 'ping') et mesure ce qui compte sur un lien relayÃƒÆ’Ã‚Â© :
temps d'ÃƒÆ’Ã‚Â©tablissement, latence aller-retour, gigue et pertes.

    py relay_check.py                          # 192.168.43.2:4242 (local)
    py relay_check.py --host 51.83.x.x         # relais VPS (frp)
    py relay_check.py --host 100.101.102.103   # tailnet (tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone)
    py relay_check.py --host 51.83.x.x --pings 30 --wait

Options
    --host H        adresse (dÃƒÆ’Ã‚Â©faut : ROVER_HOST, sinon invite)
    --port P        port (dÃƒÆ’Ã‚Â©faut 4242, ROVER_PORT)
    --token T       token (dÃƒÆ’Ã‚Â©faut : ROVER_TOKEN, sinon ASTRA-SET-PROD-TOKEN-HERE)
    --pings N       nombre de ping (dÃƒÆ’Ã‚Â©faut 10)
    --timeout S     timeout de connexion/lecture (dÃƒÆ’Ã‚Â©faut 5)
    --wait S        rÃƒÆ’Ã‚Â©essaie jusqu'ÃƒÆ’Ã‚Â  S secondes (ex. 120 quand le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone dÃƒÆ’Ã‚Â©marre)
    --json          sortie JSON (pour un script de supervision)
    --quiet         n'affiche que le verdict

Code retour : 0 = lien OK, 1 = lien KO ou auth refusÃƒÆ’Ã‚Â©e.
"""
import argparse
import json
import os
import socket
import statistics
import sys
import time

BANNIERE = 'hello'
PORT_DEFAUT = 4242
TOKEN_DEFAUT = 'ASTRA-SET-PROD-TOKEN-HERE'

# seuils de verdict (aller-retour PC <-> rover, relais inclus)
SEUIL_BON_MS = 60.0
SEUIL_OK_MS = 150.0


def lire_ligne(s, timeout):
    """Lit une ligne '\\n' terminÃƒÆ’Ã‚Â©e sur `s`, avec deadline globale."""
    fin = time.time() + timeout
    buf = b''
    while time.time() < fin:
        try:
            d = s.recv(1024)
        except socket.timeout:
            continue
        except OSError:
            return None
        if not d:
            return None
        buf += d
        if b'\n' in buf:
            return buf.split(b'\n', 1)[0].decode(errors='replace').strip()
    return None


def une_fois(host, port, token, pings, timeout, verb):
    """Un essai complet. Retourne un dict de mesures (ok=False si ÃƒÆ’Ã‚Â©chec)."""
    res = {'host': host, 'port': port, 'ok': False, 'etapes': []}
    t0 = time.time()
    try:
        s = socket.create_connection((host, port), timeout=timeout)
    except OSError as e:
        res['erreur'] = 'connexion impossible : %s' % e
        return res
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    s.settimeout(0.2)

    banniere = lire_ligne(s, timeout)
    res['etablissement_ms'] = round((time.time() - t0) * 1000.0, 1)
    res['banniere'] = banniere
    if banniere is None:
        res['erreur'] = 'aucune banniÃƒÆ’Ã‚Â¨re reÃƒÆ’Ã‚Â§ue (mauvais port ? relais sans proxy ?)'
        s.close()
        return res
    if not banniere.startswith(BANNIERE):
        res['erreur'] = "banniÃƒÆ’Ã‚Â¨re inattendue : %r (attendu 'hello')" % banniere
        s.close()
        return res
    res['etapes'].append('banniÃƒÆ’Ã‚Â¨re hello')

    s.sendall(('auth ' + token + '\n').encode())
    rep = lire_ligne(s, timeout)
    res['auth'] = rep
    if rep == 'ok auth':
        res['etapes'].append('auth ok')
    elif rep == 'err unknown':
        # firmware ancien ou simulation (mock_rover) : pas d'auth, on continue
        res['avertissement'] = "auth non implÃƒÆ’Ã‚Â©mentÃƒÆ’Ã‚Â©e cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© rover ('err unknown')"
        res['etapes'].append('auth ignorÃƒÆ’Ã‚Â©e (rover sans auth)')
    else:
        res['erreur'] = ('auth refusÃƒÆ’Ã‚Â©e (%r) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â token firmware different du token client '
                         '(voir settoken / ROVER_TOKEN)' % rep)
        s.close()
        return res

    rtts = []
    pertes = 0
    for _ in range(max(1, pings)):
        depart = time.time()
        try:
            s.sendall(b'ping\n')
        except OSError:
            pertes += 1
            continue
        rep = lire_ligne(s, timeout)
        if rep == 'pong':
            rtts.append((time.time() - depart) * 1000.0)
        else:
            pertes += 1
    res['pings'] = pings
    res['pertes'] = pertes
    if rtts:
        res['rtt_ms_min'] = round(min(rtts), 1)
        res['rtt_ms_moy'] = round(statistics.fmean(rtts), 1)
        res['rtt_ms_max'] = round(max(rtts), 1)
        if len(rtts) > 1:
            res['gigue_ms'] = round(statistics.pstdev(rtts), 1)
    res['etapes'].append('%d/%d ping' % (len(rtts), pings))

    # 'status' : rssi/ssid/ip/vbus du rover, utile pour diagnostiquer le WiFi
    try:
        s.sendall(b'status\n')
        st = lire_ligne(s, timeout)
        if st and st.startswith('status '):
            res['status'] = st
            res['etapes'].append('status lu')
    except OSError:
        pass

    try:
        s.sendall(b'stop\n')       # sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© : on ne laisse pas de consigne active
    except OSError:
        pass
    s.close()

    res['ok'] = bool(rtts) and pertes == 0
    if not res['ok'] and 'erreur' not in res:
        res['erreur'] = '%d ping(s) perdu(s) sur %d' % (pertes, pings)
    return res


def verdict(r):
    """Phrase de verdict ÃƒÆ’Ã‚Â  partir des mesures."""
    if not r.get('ok'):
        return 'KO ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â %s' % r.get('erreur', 'lien inutilisable')
    moy = r['rtt_ms_moy']
    if moy <= SEUIL_BON_MS:
        niveau = 'EXCELLENT (utilisable pour piloter en direct)'
    elif moy <= SEUIL_OK_MS:
        niveau = 'CORRECT (pilotage possible, lÃƒÆ’Ã‚Â©ger dÃƒÆ’Ã‚Â©calage sur la vidÃƒÆ’Ã‚Â©o)'
    else:
        niveau = 'DÃƒÆ’Ã¢â‚¬Â°GRADÃƒÆ’Ã¢â‚¬Â° (latence ÃƒÆ’Ã‚Â©levÃƒÆ’Ã‚Â©e : vÃƒÆ’Ã‚Â©rifier 4G/relais, ÃƒÆ’Ã‚Â©viter la vidÃƒÆ’Ã‚Â©o)'
    return 'OK ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â %s : RTT moy %.1f ms (min %.1f / max %.1f, gigue %.1f), ÃƒÆ’Ã‚Â©tablissement %.0f ms' % (
        niveau, moy, r['rtt_ms_min'], r['rtt_ms_max'], r.get('gigue_ms', 0.0),
        r.get('etablissement_ms', 0.0))


def main():
    # console Windows en cp850/cp1252 : on ne veut jamais planter sur un caractÃƒÆ’Ã‚Â¨re
    try:
        sys.stdout.reconfigure(errors='replace')
    except (AttributeError, ValueError):
        pass
    ap = argparse.ArgumentParser(description='Test de bout en bout du lien vers le rover')
    ap.add_argument('--host', default=os.environ.get('ROVER_HOST', ''))
    ap.add_argument('--port', type=int, default=int(os.environ.get('ROVER_PORT', PORT_DEFAUT)))
    ap.add_argument('--token', default=os.environ.get('ROVER_TOKEN', TOKEN_DEFAUT))
    ap.add_argument('--pings', type=int, default=10)
    ap.add_argument('--timeout', type=float, default=5.0)
    ap.add_argument('--wait', type=float, default=0.0,
                    help="rÃƒÆ’Ã‚Â©essaie pendant N secondes avant d'abandonner")
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--quiet', action='store_true')
    args = ap.parse_args()

    if not args.host:
        if not sys.stdin.isatty():
            print('ERREUR : --host manquant', file=sys.stderr)
            return 1
        args.host = input('adresse du rover / relais : ').strip()
    if not args.host:
        print('ERREUR : --host manquant', file=sys.stderr)
        return 1

    if not args.quiet and not args.json:
        print('Test du lien %s:%d (%d ping, timeout %.0f s)%s'
              % (args.host, args.port, args.pings, args.timeout,
                 ' ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©essai pendant %.0f s' % args.wait if args.wait else ''))

    debut = time.time()
    res = None
    while True:
        res = une_fois(args.host, args.port, args.token, args.pings, args.timeout,
                       not args.quiet)
        if res.get('ok') or time.time() - debut >= args.wait:
            break
        if not args.quiet:
            print('  ... %s ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â nouvelle tentative' % res.get('erreur', 'ÃƒÆ’Ã‚Â©chec'))
        time.sleep(2.0)

    v = verdict(res)
    if args.json:
        res['verdict'] = v
        print(json.dumps(res, indent=2, ensure_ascii=False))
    else:
        if not args.quiet:
            print('  ÃƒÆ’Ã‚Â©tapes : %s' % (', '.join(res.get('etapes') or ['ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â'])))
            if res.get('status'):
                print('  rover  : %s' % res['status'])
        print(v)
    return 0 if res.get('ok') else 1


if __name__ == '__main__':
    sys.exit(main())
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""relay_check.py Ã¢â‚¬â€ test de bout en bout du lien PC -> Internet -> tÃƒÂ©lÃƒÂ©phone -> rover.

Ãƒâ‚¬ lancer sur le PC, sans l'interface graphique, pour valider la chaÃƒÂ®ne avant
d'ouvrir l'app. Il fait exactement ce que fait rover_app.py (banniÃƒÂ¨re 'hello',
'auth <token>', 'ping') et mesure ce qui compte sur un lien relayÃƒÂ© :
temps d'ÃƒÂ©tablissement, latence aller-retour, gigue et pertes.

    py relay_check.py                          # 192.168.43.2:4242 (local)
    py relay_check.py --host 51.83.x.x         # relais VPS (frp)
    py relay_check.py --host 100.101.102.103   # tailnet (tÃƒÂ©lÃƒÂ©phone)
    py relay_check.py --host 51.83.x.x --pings 30 --wait

Options
    --host H        adresse (dÃƒÂ©faut : ROVER_HOST, sinon invite)
    --port P        port (dÃƒÂ©faut 4242, ROVER_PORT)
    --token T       token (dÃƒÂ©faut : ROVER_TOKEN, sinon ASTRA-SET-PROD-TOKEN-HERE)
    --pings N       nombre de ping (dÃƒÂ©faut 10)
    --timeout S     timeout de connexion/lecture (dÃƒÂ©faut 5)
    --wait S        rÃƒÂ©essaie jusqu'ÃƒÂ  S secondes (ex. 120 quand le tÃƒÂ©lÃƒÂ©phone dÃƒÂ©marre)
    --json          sortie JSON (pour un script de supervision)
    --quiet         n'affiche que le verdict

Code retour : 0 = lien OK, 1 = lien KO ou auth refusÃƒÂ©e.
"""
import argparse
import json
import os
import socket
import statistics
import sys
import time

BANNIERE = 'hello'
PORT_DEFAUT = 4242
TOKEN_DEFAUT = 'ASTRA-SET-PROD-TOKEN-HERE'

# seuils de verdict (aller-retour PC <-> rover, relais inclus)
SEUIL_BON_MS = 60.0
SEUIL_OK_MS = 150.0


def lire_ligne(s, timeout):
    """Lit une ligne '\\n' terminÃƒÂ©e sur `s`, avec deadline globale."""
    fin = time.time() + timeout
    buf = b''
    while time.time() < fin:
        try:
            d = s.recv(1024)
        except socket.timeout:
            continue
        except OSError:
            return None
        if not d:
            return None
        buf += d
        if b'\n' in buf:
            return buf.split(b'\n', 1)[0].decode(errors='replace').strip()
    return None


def une_fois(host, port, token, pings, timeout, verb):
    """Un essai complet. Retourne un dict de mesures (ok=False si ÃƒÂ©chec)."""
    res = {'host': host, 'port': port, 'ok': False, 'etapes': []}
    t0 = time.time()
    try:
        s = socket.create_connection((host, port), timeout=timeout)
    except OSError as e:
        res['erreur'] = 'connexion impossible : %s' % e
        return res
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    s.settimeout(0.2)

    banniere = lire_ligne(s, timeout)
    res['etablissement_ms'] = round((time.time() - t0) * 1000.0, 1)
    res['banniere'] = banniere
    if banniere is None:
        res['erreur'] = 'aucune banniÃƒÂ¨re reÃƒÂ§ue (mauvais port ? relais sans proxy ?)'
        s.close()
        return res
    if not banniere.startswith(BANNIERE):
        res['erreur'] = "banniÃƒÂ¨re inattendue : %r (attendu 'hello')" % banniere
        s.close()
        return res
    res['etapes'].append('banniÃƒÂ¨re hello')

    s.sendall(('auth ' + token + '\n').encode())
    rep = lire_ligne(s, timeout)
    res['auth'] = rep
    if rep == 'ok auth':
        res['etapes'].append('auth ok')
    elif rep == 'err unknown':
        # firmware ancien ou simulation (mock_rover) : pas d'auth, on continue
        res['avertissement'] = "auth non implÃƒÂ©mentÃƒÂ©e cÃƒÂ´tÃƒÂ© rover ('err unknown')"
        res['etapes'].append('auth ignorÃƒÂ©e (rover sans auth)')
    else:
        res['erreur'] = ('auth refusÃƒÂ©e (%r) Ã¢â‚¬â€ token firmware different du token client '
                         '(voir settoken / ROVER_TOKEN)' % rep)
        s.close()
        return res

    rtts = []
    pertes = 0
    for _ in range(max(1, pings)):
        depart = time.time()
        try:
            s.sendall(b'ping\n')
        except OSError:
            pertes += 1
            continue
        rep = lire_ligne(s, timeout)
        if rep == 'pong':
            rtts.append((time.time() - depart) * 1000.0)
        else:
            pertes += 1
    res['pings'] = pings
    res['pertes'] = pertes
    if rtts:
        res['rtt_ms_min'] = round(min(rtts), 1)
        res['rtt_ms_moy'] = round(statistics.fmean(rtts), 1)
        res['rtt_ms_max'] = round(max(rtts), 1)
        if len(rtts) > 1:
            res['gigue_ms'] = round(statistics.pstdev(rtts), 1)
    res['etapes'].append('%d/%d ping' % (len(rtts), pings))

    # 'status' : rssi/ssid/ip/vbus du rover, utile pour diagnostiquer le WiFi
    try:
        s.sendall(b'status\n')
        st = lire_ligne(s, timeout)
        if st and st.startswith('status '):
            res['status'] = st
            res['etapes'].append('status lu')
    except OSError:
        pass

    try:
        s.sendall(b'stop\n')       # sÃƒÂ©curitÃƒÂ© : on ne laisse pas de consigne active
    except OSError:
        pass
    s.close()

    res['ok'] = bool(rtts) and pertes == 0
    if not res['ok'] and 'erreur' not in res:
        res['erreur'] = '%d ping(s) perdu(s) sur %d' % (pertes, pings)
    return res


def verdict(r):
    """Phrase de verdict ÃƒÂ  partir des mesures."""
    if not r.get('ok'):
        return 'KO Ã¢â‚¬â€ %s' % r.get('erreur', 'lien inutilisable')
    moy = r['rtt_ms_moy']
    if moy <= SEUIL_BON_MS:
        niveau = 'EXCELLENT (utilisable pour piloter en direct)'
    elif moy <= SEUIL_OK_MS:
        niveau = 'CORRECT (pilotage possible, lÃƒÂ©ger dÃƒÂ©calage sur la vidÃƒÂ©o)'
    else:
        niveau = 'DÃƒâ€°GRADÃƒâ€° (latence ÃƒÂ©levÃƒÂ©e : vÃƒÂ©rifier 4G/relais, ÃƒÂ©viter la vidÃƒÂ©o)'
    return 'OK Ã¢â‚¬â€ %s : RTT moy %.1f ms (min %.1f / max %.1f, gigue %.1f), ÃƒÂ©tablissement %.0f ms' % (
        niveau, moy, r['rtt_ms_min'], r['rtt_ms_max'], r.get('gigue_ms', 0.0),
        r.get('etablissement_ms', 0.0))


def main():
    # console Windows en cp850/cp1252 : on ne veut jamais planter sur un caractÃƒÂ¨re
    try:
        sys.stdout.reconfigure(errors='replace')
    except (AttributeError, ValueError):
        pass
    ap = argparse.ArgumentParser(description='Test de bout en bout du lien vers le rover')
    ap.add_argument('--host', default=os.environ.get('ROVER_HOST', ''))
    ap.add_argument('--port', type=int, default=int(os.environ.get('ROVER_PORT', PORT_DEFAUT)))
    ap.add_argument('--token', default=os.environ.get('ROVER_TOKEN', TOKEN_DEFAUT))
    ap.add_argument('--pings', type=int, default=10)
    ap.add_argument('--timeout', type=float, default=5.0)
    ap.add_argument('--wait', type=float, default=0.0,
                    help="rÃƒÂ©essaie pendant N secondes avant d'abandonner")
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--quiet', action='store_true')
    args = ap.parse_args()

    if not args.host:
        if not sys.stdin.isatty():
            print('ERREUR : --host manquant', file=sys.stderr)
            return 1
        args.host = input('adresse du rover / relais : ').strip()
    if not args.host:
        print('ERREUR : --host manquant', file=sys.stderr)
        return 1

    if not args.quiet and not args.json:
        print('Test du lien %s:%d (%d ping, timeout %.0f s)%s'
              % (args.host, args.port, args.pings, args.timeout,
                 ' Ã¢â‚¬â€ rÃƒÂ©essai pendant %.0f s' % args.wait if args.wait else ''))

    debut = time.time()
    res = None
    while True:
        res = une_fois(args.host, args.port, args.token, args.pings, args.timeout,
                       not args.quiet)
        if res.get('ok') or time.time() - debut >= args.wait:
            break
        if not args.quiet:
            print('  ... %s Ã¢â‚¬â€ nouvelle tentative' % res.get('erreur', 'ÃƒÂ©chec'))
        time.sleep(2.0)

    v = verdict(res)
    if args.json:
        res['verdict'] = v
        print(json.dumps(res, indent=2, ensure_ascii=False))
    else:
        if not args.quiet:
            print('  ÃƒÂ©tapes : %s' % (', '.join(res.get('etapes') or ['Ã¢â‚¬â€'])))
            if res.get('status'):
                print('  rover  : %s' % res['status'])
        print(v)
    return 0 if res.get('ok') else 1


if __name__ == '__main__':
    sys.exit(main())
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
