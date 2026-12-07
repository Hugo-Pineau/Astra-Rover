<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rover_gateway.py â€” passerelle TCP qui rend le rover joignable depuis Internet.

RÃ´le : tourner sur le TÃ‰LÃ‰PHONE (Termux, Android), qui est posÃ© sur le rover et
partage son hotspot. Le rover n'est pas joignable de l'extÃ©rieur (CGNAT 4G) ;
le tÃ©lÃ©phone, lui, l'est via Tailscale. Cette passerelle :

    PC (Tailscale) --TCP 4242--> tÃ©lÃ©phone  [rover_gateway.py]
                                      |  WiFi hotspot
                                      +--> rover Pico W :4242

Elle Ã©coute sur le port 4242 du tÃ©lÃ©phone, retrouve le rover sur le hotspot
(son IP change parfois : dÃ©couverte par banniÃ¨re 'hello'), puis recopie les
octets dans les deux sens. Une seule dÃ©pendance : la bibliothÃ¨que standard.

Exemples
    python rover_gateway.py                      # Ã©coute 0.0.0.0:4242, rover dÃ©couvert
    python rover_gateway.py --check              # dÃ©couvre le rover et sort (diagnostic)
    python rover_gateway.py --rover 192.168.43.2 # force l'adresse (pas de scan)
    python rover_gateway.py --listen 5000 --rover-port 4243 --subnet 127.0.0.0/30
                                                 # test local

Options
    --listen ADDR[:PORT]   Ã©coute (dÃ©faut 0.0.0.0:4242)
    --rover ADDR[:PORT]    adresse fixe du rover (sinon dÃ©couverte)
    --rover-port PORT      port du rover (dÃ©faut 4242)
    --subnet CIDR          sous-rÃ©seau Ã  scanner (rÃ©pÃ©table ; sinon dÃ©tectÃ©)
    --scan-timeout S       timeout par hÃ´te pendant la dÃ©couverte (dÃ©faut 0.25)
    --rescan S             re-dÃ©couverte pÃ©riodique, 0 = jamais (dÃ©faut 60)
    --check                dÃ©couvre le rover, affiche le rÃ©sultat, quitte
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
# sous-rÃ©seaux classiques des hotspots Android (au cas oÃ¹ `ip` n'est pas dispo)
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


# ---------------------------------------------------------------- dÃ©couverte
def sous_reseaux_locaux():
    """Sous-rÃ©seaux IPv4 des interfaces locales (Termux : `ip -4 -o addr`)."""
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
    """IP locale utilisÃ©e pour sortir (astuce UDP, aucun paquet envoyÃ©)."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(('8.8.8.8', 53))
        return s.getsockname()[0]
    except OSError:
        return ''
    finally:
        s.close()


def teste_hote(ip, port, timeout):
    """True si (ip, port) rÃ©pond la banniÃ¨re du firmware ('hello')."""
    try:
        with socket.create_connection((ip, port), timeout=timeout) as s:
            s.settimeout(timeout)
            d = s.recv(64)
            return d.startswith(BANNIERE)
    except OSError:
        return False


def decouvrir(subnets, port, timeout, verbose=True):
    """Scanne les sous-rÃ©seaux et retourne l'IP du rover (ou None)."""
    cibles = []
    for cidr in subnets:
        try:
            net = ipaddress.ip_network(cidr, strict=False)
        except ValueError:
            log('sous-rÃ©seau invalide ignorÃ© : %s' % cidr, verbose)
            continue
        cibles += [str(h) for h in net.hosts()]
    cibles = list(dict.fromkeys(cibles))
    if not cibles:
        return None
    log('dÃ©couverte : %d adresses sur %d sous-rÃ©seau(x)...'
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
        if len(fils) >= 128:            # limite de parallÃ©lisme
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
        """Re-dÃ©couverte pÃ©riodique (l'IP du rover peut changer sur le hotspot)."""
        while not self._arret:
            time.sleep(max(5.0, self.rescan))
            if self._arret:
                return
            ancienne = self.cible_actuelle()
            nouvelle = self.cible_actuelle(rediscover=True)
            if nouvelle and nouvelle != ancienne:
                log('rover dÃ©placÃ© : %s -> %s' % (ancienne, nouvelle), True, force=True)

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
            log('%s : rover %s injoignable (%s) â€” nouvelle dÃ©couverte'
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
            log('Ã©coute impossible sur %s:%d (%s) â€” port dÃ©jÃ  utilisÃ© ?'
                % (self.ecoute[0], self.ecoute[1], e), True, force=True)
            return 2
        srv.listen(8)
        srv.settimeout(0.5)
        log('passerelle Ã  l\'Ã©coute sur %s:%d -> rover %s:%d'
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
            log('arrÃªt demandÃ©', True, force=True)
        finally:
            srv.close()
        log('%d client(s), %d octets relayÃ©s' % (self.nb_clients, self.nb_octets),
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
    ap = argparse.ArgumentParser(description='Passerelle TCP tÃ©lÃ©phone -> rover (Tailscale)')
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
        log('IP locale du tÃ©lÃ©phone : %s' % (ip or '?'), True, force=True)
        log('sous-rÃ©seaux testÃ©s : %s' % ', '.join(subnets), True, force=True)
        rover = decouvrir(subnets, args.rover_port, args.scan_timeout, True)
        if rover:
            log('rover TROUVÃ‰ sur %s:%d' % (rover, args.rover_port), True, force=True)
            return 0
        log('rover INTROUVABLE (rover allumÃ© ? hotspot actif ?)', True, force=True)
        return 1

    p = Passerelle(ecoute, *cible_args(args.rover, args.rover_port), subnets,
                   args.scan_timeout, args.rescan, args.verbose)
    return p.servir()


if __name__ == '__main__':
    sys.exit(main())
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rover_gateway.py â€” passerelle TCP qui rend le rover joignable depuis Internet.

RÃ´le : tourner sur le TÃ‰LÃ‰PHONE (Termux, Android), qui est posÃ© sur le rover et
partage son hotspot. Le rover n'est pas joignable de l'extÃ©rieur (CGNAT 4G) ;
le tÃ©lÃ©phone, lui, l'est via Tailscale. Cette passerelle :

    PC (Tailscale) --TCP 4242--> tÃ©lÃ©phone  [rover_gateway.py]
                                      |  WiFi hotspot
                                      +--> rover Pico W :4242

Elle Ã©coute sur le port 4242 du tÃ©lÃ©phone, retrouve le rover sur le hotspot
(son IP change parfois : dÃ©couverte par banniÃ¨re 'hello'), puis recopie les
octets dans les deux sens. Une seule dÃ©pendance : la bibliothÃ¨que standard.

Exemples
    python rover_gateway.py                      # Ã©coute 0.0.0.0:4242, rover dÃ©couvert
    python rover_gateway.py --check              # dÃ©couvre le rover et sort (diagnostic)
    python rover_gateway.py --rover 192.168.43.2 # force l'adresse (pas de scan)
    python rover_gateway.py --listen 5000 --rover-port 4243 --subnet 127.0.0.0/30
                                                 # test local

Options
    --listen ADDR[:PORT]   Ã©coute (dÃ©faut 0.0.0.0:4242)
    --rover ADDR[:PORT]    adresse fixe du rover (sinon dÃ©couverte)
    --rover-port PORT      port du rover (dÃ©faut 4242)
    --subnet CIDR          sous-rÃ©seau Ã  scanner (rÃ©pÃ©table ; sinon dÃ©tectÃ©)
    --scan-timeout S       timeout par hÃ´te pendant la dÃ©couverte (dÃ©faut 0.25)
    --rescan S             re-dÃ©couverte pÃ©riodique, 0 = jamais (dÃ©faut 60)
    --check                dÃ©couvre le rover, affiche le rÃ©sultat, quitte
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
# sous-rÃ©seaux classiques des hotspots Android (au cas oÃ¹ `ip` n'est pas dispo)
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


# ---------------------------------------------------------------- dÃ©couverte
def sous_reseaux_locaux():
    """Sous-rÃ©seaux IPv4 des interfaces locales (Termux : `ip -4 -o addr`)."""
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
    """IP locale utilisÃ©e pour sortir (astuce UDP, aucun paquet envoyÃ©)."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(('8.8.8.8', 53))
        return s.getsockname()[0]
    except OSError:
        return ''
    finally:
        s.close()


def teste_hote(ip, port, timeout):
    """True si (ip, port) rÃ©pond la banniÃ¨re du firmware ('hello')."""
    try:
        with socket.create_connection((ip, port), timeout=timeout) as s:
            s.settimeout(timeout)
            d = s.recv(64)
            return d.startswith(BANNIERE)
    except OSError:
        return False


def decouvrir(subnets, port, timeout, verbose=True):
    """Scanne les sous-rÃ©seaux et retourne l'IP du rover (ou None)."""
    cibles = []
    for cidr in subnets:
        try:
            net = ipaddress.ip_network(cidr, strict=False)
        except ValueError:
            log('sous-rÃ©seau invalide ignorÃ© : %s' % cidr, verbose)
            continue
        cibles += [str(h) for h in net.hosts()]
    cibles = list(dict.fromkeys(cibles))
    if not cibles:
        return None
    log('dÃ©couverte : %d adresses sur %d sous-rÃ©seau(x)...'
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
        if len(fils) >= 128:            # limite de parallÃ©lisme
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
        """Re-dÃ©couverte pÃ©riodique (l'IP du rover peut changer sur le hotspot)."""
        while not self._arret:
            time.sleep(max(5.0, self.rescan))
            if self._arret:
                return
            ancienne = self.cible_actuelle()
            nouvelle = self.cible_actuelle(rediscover=True)
            if nouvelle and nouvelle != ancienne:
                log('rover dÃ©placÃ© : %s -> %s' % (ancienne, nouvelle), True, force=True)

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
            log('%s : rover %s injoignable (%s) â€” nouvelle dÃ©couverte'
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
            log('Ã©coute impossible sur %s:%d (%s) â€” port dÃ©jÃ  utilisÃ© ?'
                % (self.ecoute[0], self.ecoute[1], e), True, force=True)
            return 2
        srv.listen(8)
        srv.settimeout(0.5)
        log('passerelle Ã  l\'Ã©coute sur %s:%d -> rover %s:%d'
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
            log('arrÃªt demandÃ©', True, force=True)
        finally:
            srv.close()
        log('%d client(s), %d octets relayÃ©s' % (self.nb_clients, self.nb_octets),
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
    ap = argparse.ArgumentParser(description='Passerelle TCP tÃ©lÃ©phone -> rover (Tailscale)')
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
        log('IP locale du tÃ©lÃ©phone : %s' % (ip or '?'), True, force=True)
        log('sous-rÃ©seaux testÃ©s : %s' % ', '.join(subnets), True, force=True)
        rover = decouvrir(subnets, args.rover_port, args.scan_timeout, True)
        if rover:
            log('rover TROUVÃ‰ sur %s:%d' % (rover, args.rover_port), True, force=True)
            return 0
        log('rover INTROUVABLE (rover allumÃ© ? hotspot actif ?)', True, force=True)
        return 1

    p = Passerelle(ecoute, *cible_args(args.rover, args.rover_port), subnets,
                   args.scan_timeout, args.rescan, args.verbose)
    return p.servir()


if __name__ == '__main__':
    sys.exit(main())
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
