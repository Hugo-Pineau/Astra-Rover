<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rover_conn.py â€” profils de connexion du rover, persistÃ©s Ã  cÃ´tÃ© de l'app.

Trois profils, mÃªme port 4242 dans tous les cas (le firmware n'Ã©coute que lÃ ) :

  local    IP du rover sur le WiFi local          ex. 192.168.43.2  (hotspot du tÃ©lÃ©phone)
  relais   IP publique du VPS qui fait tourner    ex. 51.83.x.x     (frps, voir infra/frp/)
           frps (tunnel PC -> Internet -> tÃ©l -> rover)
  tailnet  IP Tailscale du tÃ©lÃ©phone (100.x.y.z)  ex. 100.101.102.103
           (voir infra/tailscale/ : passerelle Termux vers le rover)

Le fichier `rover_conn.json` est crÃ©Ã© au premier enregistrement ; il ne contient
aucun secret (le token reste dans la variable d'environnement ROVER_TOKEN).

Fonctions utilisÃ©es par rover_app.py :
    charger()        -> dict de config (crÃ©Ã© en mÃ©moire si absent)
    enregistrer(cfg) -> Ã©crit rover_conn.json
    deviner(host)    -> nom de profil le plus probable pour cette adresse
    resoudre(cfg)    -> (host, port) du profil actif, "" si non renseignÃ©
"""
import ipaddress
import json
import os

ICI = os.path.dirname(os.path.abspath(__file__))
FICHIER = os.path.join(ICI, 'rover_conn.json')

PORT_DEFAUT = 4242

PROFILS = ('local', 'relais', 'tailnet')

NOTES = {
    'local':   'IP du rover sur le WiFi local (hotspot du tÃ©lÃ©phone)',
    'relais':  'IP publique du VPS frps (tunnel Internet)',
    'tailnet': 'IP Tailscale du tÃ©lÃ©phone (100.x.y.z)',
}

DEFAUT = {
    'actif': 'local',
    'profils': {
        'local':   {'host': '', 'port': PORT_DEFAUT},
        'relais':  {'host': '', 'port': PORT_DEFAUT},
        'tailnet': {'host': '', 'port': PORT_DEFAUT},
    },
}


def _fusion(base, autre):
    """Fusionne `autre` dans une copie de `base` (2 niveaux : dict de dict)."""
    out = {k: (dict(v) if isinstance(v, dict) else v) for k, v in base.items()}
    for k, v in (autre or {}).items():
        if isinstance(v, dict) and isinstance(out.get(k), dict):
            out[k].update(v)
        else:
            out[k] = v
    return out


def charger(chemin=None):
    """Charge rover_conn.json ; retourne toujours une config complÃ¨te."""
    chemin = chemin or FICHIER
    cfg = {k: (dict(v) if isinstance(v, dict) else v) for k, v in DEFAUT.items()}
    cfg['profils'] = {n: dict(p) for n, p in DEFAUT['profils'].items()}
    try:
        with open(chemin, 'r', encoding='utf-8') as f:
            cfg = _fusion(cfg, json.load(f))
    except (OSError, ValueError):
        pass
    p = cfg.get('profils') or {}
    for nom in PROFILS:                     # garantit les 3 profils
        p.setdefault(nom, dict(DEFAUT['profils'][nom]))
        p[nom].setdefault('host', '')
        p[nom].setdefault('port', PORT_DEFAUT)
    cfg['profils'] = p
    if cfg.get('actif') not in PROFILS:
        cfg['actif'] = 'local'
    return cfg


def enregistrer(cfg, chemin=None):
    """Ã‰crit la config (best effort : l'app doit continuer si le disque refuse)."""
    chemin = chemin or FICHIER
    try:
        with open(chemin, 'w', encoding='utf-8') as f:
            json.dump(cfg, f, indent=2, ensure_ascii=False)
        return True
    except OSError:
        return False


def _ip(chaine):
    try:
        return ipaddress.ip_address((chaine or '').strip())
    except ValueError:
        return None


def est_tailnet(host):
    """100.64.0.0/10 = plage CGNAT utilisÃ©e par Tailscale pour ses IP de tailnet."""
    ip = _ip(host)
    return bool(ip) and ip in ipaddress.ip_network('100.64.0.0/10')


def est_local(host):
    """Adresse privÃ©e / loopback / lien-local / nom .local -> rÃ©seau local."""
    h = (host or '').strip().lower()
    if not h:
        return False
    if h in ('localhost',) or h.endswith('.local'):
        return True
    ip = _ip(h)
    if ip is None:
        return False                    # nom DNS public -> relais probable
    return (ip.is_private or ip.is_loopback or ip.is_link_local)


def deviner(host):
    """Nom de profil le plus probable pour cette adresse."""
    if est_tailnet(host):
        return 'tailnet'
    if est_local(host):
        return 'local'
    return 'relais'


def resoudre(cfg, nom=None):
    """(host, port) du profil demandÃ© (dÃ©faut : profil actif)."""
    nom = nom or cfg.get('actif') or 'local'
    p = (cfg.get('profils') or {}).get(nom) or {}
    return (p.get('host') or '').strip(), int(p.get('port') or PORT_DEFAUT)


def memoriser(cfg, host, port=PORT_DEFAUT, nom=None):
    """Enregistre `host` dans le profil devinÃ© (ou `nom`) et le rend actif."""
    host = (host or '').strip()
    nom = nom or deviner(host)
    cfg.setdefault('profils', {}).setdefault(nom, {})
    cfg['profils'][nom]['host'] = host
    cfg['profils'][nom]['port'] = int(port or PORT_DEFAUT)
    cfg['actif'] = nom
    return nom


if __name__ == '__main__':      # petit utilitaire : py rover_conn.py [host]
    import sys
    cfg = charger()
    if len(sys.argv) > 1:
        nom = memoriser(cfg, sys.argv[1])
        print('profil enregistrÃ© : %s -> %s (%s)' % (nom, sys.argv[1], NOTES[nom]))
        print('Ã©crit :', enregistrer(cfg))
    else:
        print('fichier :', FICHIER)
        for n in PROFILS:
            h, p = resoudre(cfg, n)
            marque = '*' if n == cfg['actif'] else ' '
            print('%s %-8s %-18s :%d   %s' % (marque, n, h or '(vide)', p, NOTES[n]))
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rover_conn.py â€” profils de connexion du rover, persistÃ©s Ã  cÃ´tÃ© de l'app.

Trois profils, mÃªme port 4242 dans tous les cas (le firmware n'Ã©coute que lÃ ) :

  local    IP du rover sur le WiFi local          ex. 192.168.43.2  (hotspot du tÃ©lÃ©phone)
  relais   IP publique du VPS qui fait tourner    ex. 51.83.x.x     (frps, voir infra/frp/)
           frps (tunnel PC -> Internet -> tÃ©l -> rover)
  tailnet  IP Tailscale du tÃ©lÃ©phone (100.x.y.z)  ex. 100.101.102.103
           (voir infra/tailscale/ : passerelle Termux vers le rover)

Le fichier `rover_conn.json` est crÃ©Ã© au premier enregistrement ; il ne contient
aucun secret (le token reste dans la variable d'environnement ROVER_TOKEN).

Fonctions utilisÃ©es par rover_app.py :
    charger()        -> dict de config (crÃ©Ã© en mÃ©moire si absent)
    enregistrer(cfg) -> Ã©crit rover_conn.json
    deviner(host)    -> nom de profil le plus probable pour cette adresse
    resoudre(cfg)    -> (host, port) du profil actif, "" si non renseignÃ©
"""
import ipaddress
import json
import os

ICI = os.path.dirname(os.path.abspath(__file__))
FICHIER = os.path.join(ICI, 'rover_conn.json')

PORT_DEFAUT = 4242

PROFILS = ('local', 'relais', 'tailnet')

NOTES = {
    'local':   'IP du rover sur le WiFi local (hotspot du tÃ©lÃ©phone)',
    'relais':  'IP publique du VPS frps (tunnel Internet)',
    'tailnet': 'IP Tailscale du tÃ©lÃ©phone (100.x.y.z)',
}

DEFAUT = {
    'actif': 'local',
    'profils': {
        'local':   {'host': '', 'port': PORT_DEFAUT},
        'relais':  {'host': '', 'port': PORT_DEFAUT},
        'tailnet': {'host': '', 'port': PORT_DEFAUT},
    },
}


def _fusion(base, autre):
    """Fusionne `autre` dans une copie de `base` (2 niveaux : dict de dict)."""
    out = {k: (dict(v) if isinstance(v, dict) else v) for k, v in base.items()}
    for k, v in (autre or {}).items():
        if isinstance(v, dict) and isinstance(out.get(k), dict):
            out[k].update(v)
        else:
            out[k] = v
    return out


def charger(chemin=None):
    """Charge rover_conn.json ; retourne toujours une config complÃ¨te."""
    chemin = chemin or FICHIER
    cfg = {k: (dict(v) if isinstance(v, dict) else v) for k, v in DEFAUT.items()}
    cfg['profils'] = {n: dict(p) for n, p in DEFAUT['profils'].items()}
    try:
        with open(chemin, 'r', encoding='utf-8') as f:
            cfg = _fusion(cfg, json.load(f))
    except (OSError, ValueError):
        pass
    p = cfg.get('profils') or {}
    for nom in PROFILS:                     # garantit les 3 profils
        p.setdefault(nom, dict(DEFAUT['profils'][nom]))
        p[nom].setdefault('host', '')
        p[nom].setdefault('port', PORT_DEFAUT)
    cfg['profils'] = p
    if cfg.get('actif') not in PROFILS:
        cfg['actif'] = 'local'
    return cfg


def enregistrer(cfg, chemin=None):
    """Ã‰crit la config (best effort : l'app doit continuer si le disque refuse)."""
    chemin = chemin or FICHIER
    try:
        with open(chemin, 'w', encoding='utf-8') as f:
            json.dump(cfg, f, indent=2, ensure_ascii=False)
        return True
    except OSError:
        return False


def _ip(chaine):
    try:
        return ipaddress.ip_address((chaine or '').strip())
    except ValueError:
        return None


def est_tailnet(host):
    """100.64.0.0/10 = plage CGNAT utilisÃ©e par Tailscale pour ses IP de tailnet."""
    ip = _ip(host)
    return bool(ip) and ip in ipaddress.ip_network('100.64.0.0/10')


def est_local(host):
    """Adresse privÃ©e / loopback / lien-local / nom .local -> rÃ©seau local."""
    h = (host or '').strip().lower()
    if not h:
        return False
    if h in ('localhost',) or h.endswith('.local'):
        return True
    ip = _ip(h)
    if ip is None:
        return False                    # nom DNS public -> relais probable
    return (ip.is_private or ip.is_loopback or ip.is_link_local)


def deviner(host):
    """Nom de profil le plus probable pour cette adresse."""
    if est_tailnet(host):
        return 'tailnet'
    if est_local(host):
        return 'local'
    return 'relais'


def resoudre(cfg, nom=None):
    """(host, port) du profil demandÃ© (dÃ©faut : profil actif)."""
    nom = nom or cfg.get('actif') or 'local'
    p = (cfg.get('profils') or {}).get(nom) or {}
    return (p.get('host') or '').strip(), int(p.get('port') or PORT_DEFAUT)


def memoriser(cfg, host, port=PORT_DEFAUT, nom=None):
    """Enregistre `host` dans le profil devinÃ© (ou `nom`) et le rend actif."""
    host = (host or '').strip()
    nom = nom or deviner(host)
    cfg.setdefault('profils', {}).setdefault(nom, {})
    cfg['profils'][nom]['host'] = host
    cfg['profils'][nom]['port'] = int(port or PORT_DEFAUT)
    cfg['actif'] = nom
    return nom


if __name__ == '__main__':      # petit utilitaire : py rover_conn.py [host]
    import sys
    cfg = charger()
    if len(sys.argv) > 1:
        nom = memoriser(cfg, sys.argv[1])
        print('profil enregistrÃ© : %s -> %s (%s)' % (nom, sys.argv[1], NOTES[nom]))
        print('Ã©crit :', enregistrer(cfg))
    else:
        print('fichier :', FICHIER)
        for n in PROFILS:
            h, p = resoudre(cfg, n)
            marque = '*' if n == cfg['actif'] else ' '
            print('%s %-8s %-18s :%d   %s' % (marque, n, h or '(vide)', p, NOTES[n]))
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
