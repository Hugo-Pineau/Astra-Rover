#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""relay_check.py — test de bout en bout du lien PC -> Internet -> téléphone -> rover.

À lancer sur le PC, sans l'interface graphique, pour valider la chaîne avant
d'ouvrir l'app. Il fait exactement ce que fait rover_app.py (bannière 'hello',
'auth <token>', 'ping') et mesure ce qui compte sur un lien relayé :
temps d'établissement, latence aller-retour, gigue et pertes.

    py relay_check.py                          # 192.168.43.2:4242 (local)
    py relay_check.py --host 51.83.x.x         # relais VPS (frp)
<<<<<<< Updated upstream
    py relay_check.py --host <IP-TAILSCALE>   # tailnet (téléphone)
=======
    py relay_check.py --host 100.101.102.103   # tailnet (téléphone)
>>>>>>> Stashed changes
    py relay_check.py --host 51.83.x.x --pings 30 --wait

Options
    --host H        adresse (défaut : ROVER_HOST, sinon invite)
    --port P        port (défaut 4242, ROVER_PORT)
<<<<<<< Updated upstream
    --token T       token (défaut : ROVER_TOKEN, sinon ASTRA-SET-PROD-TOKEN-HERE)
=======
    --token T       token (défaut : ROVER_TOKEN, sinon ASTRA-CHANGE-ME-7f3d9a2c)
>>>>>>> Stashed changes
    --pings N       nombre de ping (défaut 10)
    --timeout S     timeout de connexion/lecture (défaut 5)
    --wait S        réessaie jusqu'à S secondes (ex. 120 quand le téléphone démarre)
    --json          sortie JSON (pour un script de supervision)
    --quiet         n'affiche que le verdict

Code retour : 0 = lien OK, 1 = lien KO ou auth refusée.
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
TOKEN_DEFAUT = 'ASTRA-CHANGE-ME-7f3d9a2c'

# seuils de verdict (aller-retour PC <-> rover, relais inclus)
SEUIL_BON_MS = 60.0
SEUIL_OK_MS = 150.0


def lire_ligne(s, timeout):
    """Lit une ligne '\\n' terminée sur `s`, avec deadline globale."""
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
    """Un essai complet. Retourne un dict de mesures (ok=False si échec)."""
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
        res['erreur'] = 'aucune bannière reçue (mauvais port ? relais sans proxy ?)'
        s.close()
        return res
    if not banniere.startswith(BANNIERE):
        res['erreur'] = "bannière inattendue : %r (attendu 'hello')" % banniere
        s.close()
        return res
    res['etapes'].append('bannière hello')

    s.sendall(('auth ' + token + '\n').encode())
    rep = lire_ligne(s, timeout)
    res['auth'] = rep
    if rep == 'ok auth':
        res['etapes'].append('auth ok')
    elif rep == 'err unknown':
        # firmware ancien ou simulation (mock_rover) : pas d'auth, on continue
        res['avertissement'] = "auth non implémentée côté rover ('err unknown')"
        res['etapes'].append('auth ignorée (rover sans auth)')
    else:
        res['erreur'] = ('auth refusée (%r) — token firmware different du token client '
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
        s.sendall(b'stop\n')       # sécurité : on ne laisse pas de consigne active
    except OSError:
        pass
    s.close()

    res['ok'] = bool(rtts) and pertes == 0
    if not res['ok'] and 'erreur' not in res:
        res['erreur'] = '%d ping(s) perdu(s) sur %d' % (pertes, pings)
    return res


def verdict(r):
    """Phrase de verdict à partir des mesures."""
    if not r.get('ok'):
        return 'KO — %s' % r.get('erreur', 'lien inutilisable')
    moy = r['rtt_ms_moy']
    if moy <= SEUIL_BON_MS:
        niveau = 'EXCELLENT (utilisable pour piloter en direct)'
    elif moy <= SEUIL_OK_MS:
        niveau = 'CORRECT (pilotage possible, léger décalage sur la vidéo)'
    else:
        niveau = 'DÉGRADÉ (latence élevée : vérifier 4G/relais, éviter la vidéo)'
    return 'OK — %s : RTT moy %.1f ms (min %.1f / max %.1f, gigue %.1f), établissement %.0f ms' % (
        niveau, moy, r['rtt_ms_min'], r['rtt_ms_max'], r.get('gigue_ms', 0.0),
        r.get('etablissement_ms', 0.0))


def main():
    # console Windows en cp850/cp1252 : on ne veut jamais planter sur un caractère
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
                    help="réessaie pendant N secondes avant d'abandonner")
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
                 ' — réessai pendant %.0f s' % args.wait if args.wait else ''))

    debut = time.time()
    res = None
    while True:
        res = une_fois(args.host, args.port, args.token, args.pings, args.timeout,
                       not args.quiet)
        if res.get('ok') or time.time() - debut >= args.wait:
            break
        if not args.quiet:
            print('  ... %s — nouvelle tentative' % res.get('erreur', 'échec'))
        time.sleep(2.0)

    v = verdict(res)
    if args.json:
        res['verdict'] = v
        print(json.dumps(res, indent=2, ensure_ascii=False))
    else:
        if not args.quiet:
            print('  étapes : %s' % (', '.join(res.get('etapes') or ['—'])))
            if res.get('status'):
                print('  rover  : %s' % res['status'])
        print(v)
    return 0 if res.get('ok') else 1


if __name__ == '__main__':
    sys.exit(main())
