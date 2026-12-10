#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rover_gateway.py — passerelle TCP qui rend le rover joignable depuis Internet.

Rôle : tourner sur le TÉLÉPHONE (Termux, Android), qui est posé sur le rover et
partage son hotspot. Le rover n'est pas joignable de l'extérieur (CGNAT 4G) ;
le téléphone, lui, l'est via Tailscale. Cette passerelle :

    PC (Tailscale) --TCP 4242--> téléphone  [rover_gateway.py]
                                      |  WiFi hotspot
                                      +--> rover Pico W :4242

Elle écoute sur le port 4242 du téléphone, retrouve le rover sur le hotspot
(son IP change parfois : découverte par bannière 'hello'), puis recopie les
octets dans les deux sens. Une seule dépendance : la bibliothèque standard.

Exemples
    python rover_gateway.py                      # écoute 0.0.0.0:4242, rover découvert
    python rover_gateway.py --check              # découvre le rover et sort (diagnostic)
    python rover_gateway.py --rover 192.168.43.2 # force l'adresse (pas de scan)
    python rover_gateway.py --listen 5000 --rover-port 4243 --subnet 127.0.0.0/30
                                                 # test local

Options
    --listen ADDR[:PORT]   écoute (défaut 0.0.0.0:4242)
    --rover ADDR[:PORT]    adresse fixe du rover (sinon découverte)
    --rover-port PORT      port du rover (défaut 4242)
    --subnet CIDR          sous-réseau à scanner (répétable ; sinon détecté)
    --scan-timeout S       timeout par hôte pendant la découverte (défaut 0.25)
    --rescan S             re-découverte périodique, 0 = jamais (défaut 60)
    --check                découvre le rover, affiche le résultat, quitte
    --verbose              journalise chaque connexion relais
"""
import argparse
import ipaddress
import select
import socket
import subprocess
import sys
import threading
import time

PORT_DEFAUT = 4242
BANNIERE = b'hello'
# sous-réseaux classiques des hotspots Android (au cas où `ip` n'est pas dispo)
SUBNETS_DEFAUT = ('192.168.43.0/24', '192.168.42.0/24', '192.168.44.0/24',
                  '192.168.49.0/24', '192.168.232.0/24')


# ---------------------------------------------------------------- journal
_verrou_log = threading.Lock()


def log(msg, verbose=True, force=False):
    if not verbose and not force:
        return
    with _verrou_log:
        sys.stderr.write('[%s] %s\n' % (time.strftime('%H:%M:%S'), msg))
        sys.stderr.flush()


# ---------------------------------------------------------------- découverte
def sous_reseaux_locaux():
    """Sous-réseaux IPv4 des interfaces locales (Termux : `ip -4 -o addr`)."""
    out = []
    try:
        r = subprocess.run(['ip', '-4', '-o', 'addr', 'show'], capture_output=True,
                           text=True, timeout=3)
        for ligne in (r.stdout or '').splitlines():
            champs = ligne.split()
            if 'inet' not in champs:
                continue
            idx = champs.index('inet') + 1
            if idx < len(champs):
                net = ipaddress.ip_interface(champs[idx]).network
                if not net.is_loopback and net.num_addresses <= 1024:
                    out.append(str(net))
    except (OSError, subprocess.SubprocessError, ValueError, IndexError):
        pass
    return out


def ip_locale():
    """IP locale utilisée pour sortir (astuce UDP, aucun paquet envoyé)."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(('8.8.8.8', 53))
        return s.getsockname()[0]
    except OSError:
        return ''
    finally:
        s.close()


def teste_hote(ip, port, timeout):
    """True si (ip, port) répond la bannière du firmware ('hello')."""
    try:
        with socket.create_connection((ip, port), timeout=timeout) as s:
            s.settimeout(timeout)
            d = s.recv(64)
            return d.startswith(BANNIERE)
    except OSError:
        return False


def decouvrir(subnets, port, timeout, verbose=True):
    """Scanne les sous-réseaux et retourne l'IP du rover (ou None)."""
    cibles = []
    for cidr in subnets:
        try:
            net = ipaddress.ip_network(cidr, strict=False)
        except ValueError:
            log('sous-réseau invalide ignoré : %s' % cidr, verbose)
            continue
        cibles += [str(h) for h in net.hosts()]
    cibles = list(dict.fromkeys(cibles))
    if not cibles:
        return None
    log('découverte : %d adresses sur %d sous-réseau(x)...'
        % (len(cibles), len(subnets)), verbose, force=True)
    trouves = []
    verrou = threading.Lock()

    def tache(ip):
        if teste_hote(ip, port, timeout):
            with verrou:
                trouves.append(ip)

    fils = []
    for ip in cibles:
        t = threading.Thread(target=tache, args=(ip,), daemon=True)
        t.start()
        fils.append(t)
        if len(fils) >= 128:            # limite de parallélisme
            for f in fils:
                f.join()
            fils = []
    for f in fils:
        f.join()
    if not trouves:
        return None
    if len(trouves) > 1:
        log('plusieurs candidats : %s -> on garde le premier' % ', '.join(sorted(trouves)),
            verbose, force=True)
    return sorted(trouves)[0]


# ---------------------------------------------------------------- relais
class Passerelle:
    def __init__(self, ecoute, cible, port_rover, subnets, scan_timeout, rescan, verbose):
        self.ecoute = ecoute
        self.cible = cible              # IP fixe du rover ou None
        self.port_rover = port_rover
        self.subnets = subnets
        self.scan_timeout = scan_timeout
        self.rescan = rescan
        self.verbose = verbose
        self._arret = False
        self._verrou_cible = threading.Lock()
        self.nb_clients = 0
        self.nb_octets = 0
        self.ncible = None

    # ---- cible
    def cible_actuelle(self, rediscover=False):
        with self._verrou_cible:
            if self.cible:
                return self.cible
            if self.ncible and not rediscover:
                return self.ncible
            self.ncible = decouvrir(self.subnets, self.port_rover, self.scan_timeout,
                                    self.verbose)
            return self.ncible

    def _surveiller(self):
        """Re-découverte périodique (l'IP du rover peut changer sur le hotspot)."""
        while not self._arret:
            time.sleep(max(5.0, self.rescan))
            if self._arret:
                return
            ancienne = self.cible_actuelle()
            nouvelle = self.cible_actuelle(rediscover=True)
            if nouvelle and nouvelle != ancienne:
                log('rover déplacé : %s -> %s' % (ancienne, nouvelle), True, force=True)

    # ---- copie des octets
    def _pomper(self, a, b):
        total = 0
        while not self._arret:
            try:
                lisibles, _, err = select.select([a, b], [], [a, b], 1.0)
            except (OSError, ValueError):
                break
            if err:
                break
            if not lisibles:
                continue
            for s in lisibles:
                try:
                    d = s.recv(16384)
                except OSError:
                    return total
                if not d:
                    return total
                autre = b if s is a else a
                try:
                    autre.sendall(d)
                except OSError:
                    return total
                total += len(d)
        return total

    def _servir(self, client, adresse):
        self.nb_clients += 1
        debut = time.time()
        rover_ip = self.cible_actuelle()
        if not rover_ip:
            log('%s : rover introuvable, fermeture' % adresse[0], True, force=True)
            try:
                client.close()
            except OSError:
                pass
            return
        try:
            rover = socket.create_connection((rover_ip, self.port_rover), timeout=5)
            rover.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            client.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        except OSError as e:
            log('%s : rover %s injoignable (%s) — nouvelle découverte'
                % (adresse[0], rover_ip, e), True, force=True)
            self.cible_actuelle(rediscover=True)
            try:
                client.close()
            except OSError:
                pass
            return
        octets = 0
        try:
            octets = self._pomper(client, rover)
        finally:
            self.nb_octets += octets
            for s in (client, rover):
                try:
                    s.close()
                except OSError:
                    pass
            log('%s -> %s : %d octets en %.1f s'
                % (adresse[0], rover_ip, octets, time.time() - debut),
                self.verbose, force=True)

    def servir(self):
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            srv.bind(self.ecoute)
        except OSError as e:
            log('écoute impossible sur %s:%d (%s) — port déjà utilisé ?'
                % (self.ecoute[0], self.ecoute[1], e), True, force=True)
            return 2
        srv.listen(8)
        srv.settimeout(0.5)
        log('passerelle à l\'écoute sur %s:%d -> rover %s:%d'
            % (self.ecoute[0], self.ecoute[1],
               self.cible or (self.cible_actuelle() or '?'), self.port_rover),
            True, force=True)
        if self.rescan and not self.cible:
            threading.Thread(target=self._surveiller, daemon=True).start()
        try:
            while not self._arret:
                try:
                    client, adresse = srv.accept()
                except socket.timeout:
                    continue
                except OSError:
                    break
                threading.Thread(target=self._servir, args=(client, adresse),
                                 daemon=True).start()
        except KeyboardInterrupt:
            log('arrêt demandé', True, force=True)
        finally:
            srv.close()
        log('%d client(s), %d octets relayés' % (self.nb_clients, self.nb_octets),
            True, force=True)
        return 0


# ---------------------------------------------------------------- main
def _adresse(texte, port_defaut):
    if ':' in texte:
        hote, _, port = texte.rpartition(':')
        return (hote or '0.0.0.0'), int(port)
    return texte, port_defaut


def cible_args(rover, port_defaut):
    """--rover 'IP[:PORT]' -> (ip, port) ; sinon (None, port_defaut)."""
    if not rover:
        return None, port_defaut
    ip, port = _adresse(rover, port_defaut)
    return ip, port


def main():
    ap = argparse.ArgumentParser(description='Passerelle TCP téléphone -> rover (Tailscale)')
    ap.add_argument('--listen', default='0.0.0.0:%d' % PORT_DEFAUT)
    ap.add_argument('--rover', default='')
    ap.add_argument('--rover-port', type=int, default=PORT_DEFAUT)
    ap.add_argument('--subnet', action='append', default=[])
    ap.add_argument('--scan-timeout', type=float, default=0.25)
    ap.add_argument('--rescan', type=float, default=60.0)
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--verbose', action='store_true')
    args = ap.parse_args()

    ecoute = _adresse(args.listen, PORT_DEFAUT)
    subnets = list(args.subnet)
    if not subnets:
        subnets = sous_reseaux_locaux() + list(SUBNETS_DEFAUT)
    if args.check:
        ip = ip_locale()
        log('IP locale du téléphone : %s' % (ip or '?'), True, force=True)
        log('sous-réseaux testés : %s' % ', '.join(subnets), True, force=True)
        rover = decouvrir(subnets, args.rover_port, args.scan_timeout, True)
        if rover:
            log('rover TROUVÉ sur %s:%d' % (rover, args.rover_port), True, force=True)
            return 0
        log('rover INTROUVABLE (rover allumé ? hotspot actif ?)', True, force=True)
        return 1

    p = Passerelle(ecoute, *cible_args(args.rover, args.rover_port), subnets,
                   args.scan_timeout, args.rescan, args.verbose)
    return p.servir()


if __name__ == '__main__':
    sys.exit(main())
