#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rover_ble_relay.py — relais PC du lien **BLE** (séparation commandes / vidéo).

Chemin des commandes (latence ~10-40 ms, sans câble entre téléphone et rover) :

    app PC ---TCP 127.0.0.1:14243---> [ce module] --Tailscale--> téléphone:19091
                                                                     |
                                                                  BLE NUS
                                                                     v
                                                              rover Pico W
                                                              (MTU 247)

La vidéo MJPEG continue de passer par le hotspot WiFi « RoverPC » : les deux flux
sont physiquement séparés, donc les commandes ne sont plus derrière la file
d'attente du lien vidéo.

C'est le pendant BLE du pont câble (`app/rover_usb_relay.py` + `UsbRelay.kt`,
voir CONNEXION_CABLE.md). Côté téléphone, le service Android `BleRelay.kt` scanne
le NUS « AstraRover » (service 6E400001-B5A3-F393-E0A9-E50E24DCCA9E, RX write
6E400002-…, TX notify 6E400003-…), négocie `requestMtu(247)`, s'authentifie avec
le token (SharedPreferences) et sert un TCP 19091 (voir CONNEXION_BLE.md).

⚠️ Différence avec le câble : le canal BLE du firmware exige `auth <token>` en
1re ligne (SRC_BLE, même règle que TCP — le BLE est sniffable à proximité).
L'auth est gérée par le TÉLÉPHONE (BleRelay.kt l'envoie lui-même à la connexion
GATT) ; côté PC on relaie les lignes du client telles quelles, l'`auth` du client
est simplement re-acknowledgé par le firmware.

Protocole local (PC <-> téléphone) : des lignes texte terminées par '\\n'.
    PC -> téléphone : une ligne de commande rover telle quelle (`stop`, `move ...`)
                      ou une ligne de contrôle réservée `@ping` / `@reset`.
    téléphone -> PC : les lignes du NUS telles quelles (`ok auth`, `pong`, `tl ...`,
                      `warn ...`) ou des lignes de contrôle `@...` :
                        @ready proto=1 ble=<up|down|none>   (à l'accept)
                        @pong                                (réponse à @ping)
                        @ble up | @ble down                  (état du lien GATT)
                        @err <raison>                        (erreur côté téléphone)
Le préfixe '@' est réservé : le parser du firmware n'en produit jamais ('ok',
'err', 'status', 'tl', 'pt', 'warn', 'hello' uniquement), et les lignes '@' ne
sont jamais transmises aux clients locaux.

Côté client local, le relais se fait passer pour le rover : bannière `hello ...`
puis lignes texte. `app/rover_app.py` et `app/client_pc.py` fonctionnent tels
quels en pointant le profil sur `127.0.0.1:14243`.

Politique de sécurité (identique à `infra/pc/conn_watchdog.py`) :
  * `stop` est PRIORITAIRE : jamais mis en file, écrit immédiatement ;
  * un `stop` est émis à CHAQUE (re)connexion du lien téléphone, avant toute
    autre chose ; les consignes moteur (`move`, `mot`, `go`, `turn`, `play`) ne
    sont JAMAIS rejouées et sont refusées hors ligne (`err offline_motion`) ;
  * `stop` aussi quand le client local actif disparaît (app fermée/crashée) ;
  * reconnexion automatique avec backoff borné, jamais d'abandon (`--max-retry 0`).
  (Filet de sécurité supplémentaire : le firmware coupe lui-même les moteurs à
  la déconnexion BLE si plus aucun client ne reste — voir ble.c.)

API
    relais = start_relay('100.75.57.23')      # écoute 127.0.0.1:14243
    relais.online / relais.pret / relais.stats / relais.local_port
    relais.submit('status') -> 'sent' | 'queued' | 'offline' | 'offline_motion'
    relais.request('ping', timeout=2) -> 'pong' | None
    relais.stop()

Exemples
    # lien réel (téléphone du rover)
    py app\\rover_ble_relay.py --phone 100.75.57.23
    py app\\rover_ble_relay.py --phone 100.75.57.23 --cmd ping --cmd status

    # démo sans matériel : faux téléphone local (echo style rover) + pertes
    py app\\rover_ble_relay.py --simulate --cmd ping --cmd move --cmd stop

Options
    --phone H         host Tailscale du téléphone (100.x.y.z)      (obligatoire)
    --phone-port P    port du service BLE du téléphone (défaut 19091)
    --local-port P    port d'écoute local (défaut 14243, 0 = éphémère)
    --bind ADDR       interface d'écoute (défaut 127.0.0.1 — NE PAS exposer)
    --token T         exige `auth <T>` en 1re ligne de chaque client local
    --heartbeat S     période du @ping (défaut 3)   --hb-timeout S  3
    --e2e S           sonde `ping` bout-en-bout toutes les S s (0 = jamais, défaut 5)
    --backoff-min S   0.5   --backoff-max S   10   --max-retry N   0 = infini
    --no-queue        pas de file hors ligne (échec propre immédiat)
    --no-stop-on-leave  ne pas envoyer `stop` quand le client actif disparaît
    --cmd "ligne"     commande à soumettre (répétable) ; --cmd-delay S la retarde
    --duration S      durée du run (défaut 0 = infini, Ctrl+C pour arrêter)
    --simulate        démarre un faux téléphone local (avec pertes scriptées)
    --sim-drop T:D    fenêtre de perte du faux téléphone (répétable)
    --sim-latency MS  latence ajoutée par le faux téléphone
    --verbose / --json
"""

import argparse
import collections
import json
import os
import select
import socket
import sys
import threading
import time

PORT_PHONE_DEFAUT = 19091
PORT_LOCAL_DEFAUT = 14243
BANNIERE_LOCALE = 'hello ble-relay proto=1'
PREFIXE_CTRL = '@'

# Consignes moteur : jamais rejouées, refusées hors ligne (règle de sécurité projet).
MOTION_CMDS = ('move', 'mot', 'go', 'turn', 'play')


def log(msg, verbose=True, force=False):
    """Journal horodaté sur stderr (même format que les autres outils du projet)."""
    if not verbose and not force:
        return
    sys.stderr.write('[%s] %s\n' % (time.strftime('%H:%M:%S'), msg))
    sys.stderr.flush()


# --------------------------------------------------------------------- lignes
class LienFerme(Exception):
    """Le socket a été fermé (FIN, RST) ou est cassé : la ligne n'arrivera plus."""


class FluxLignes:
    """Découpe un flux TCP en lignes terminées par '\\n' (buffer + deadline)."""

    def __init__(self, sock):
        self.sock = sock
        self.buf = b''

    def lire(self, timeout):
        """Prochaine ligne, None si timeout. Lève LienFerme si le socket est mort."""
        fin = time.time() + max(0.0, timeout)
        while True:
            if b'\n' in self.buf:
                ligne, self.buf = self.buf.split(b'\n', 1)
                return ligne.decode(errors='replace').strip()
            reste = fin - time.time()
            if reste <= 0:
                return None
            try:
                r, _, _ = select.select([self.sock], [], [], reste)
            except (OSError, ValueError):
                raise LienFerme('select en erreur')
            if not r:
                return None
            try:
                d = self.sock.recv(8192)
            except OSError:
                raise LienFerme('recv en erreur')
            if not d:
                raise LienFerme('fermé par le pair')
            self.buf += d

    def envoyer(self, ligne):
        """Écrit une ligne (ajoute '\\n'). Lève OSError si le socket est mort."""
        self.sock.sendall((ligne.rstrip('\r\n') + '\n').encode())


def _options_ecoute(srv):
    """Rend le port d'écoute exclusif.

    Sur Windows, SO_REUSEADDR autorise un DEUXIÈME relais à écouter sur 14243 :
    deux programmes piloteraient alors le rover en alternance (dangereux). On
    utilise donc SO_EXCLUSIVEADDRUSE et le bind échoue proprement (OSError).
    """
    try:
        if os.name == 'nt':
            srv.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        else:
            srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    except (AttributeError, OSError):
        pass


def _premier_mot(ligne):
    morceaux = ligne.split()
    return morceaux[0].lower() if morceaux else ''


def _token_cle(texte, cle):
    """Valeur de `cle=...` dans une ligne de contrôle, ou None."""
    for champ in texte.split():
        if champ.startswith(cle + '='):
            return champ[len(cle) + 1:]
    return None


# ---------------------------------------------------------------------- relais
class BleRelay:
    """Relais local 127.0.0.1:<local_port>  ->  téléphone:<phone_port>  ->  NUS rover."""

    def __init__(self, phone_host, phone_port=PORT_PHONE_DEFAUT,
                 local_port=PORT_LOCAL_DEFAUT, bind='127.0.0.1',
                 heartbeat_s=3.0, hb_timeout=3.0, e2e_every_s=5.0,
                 backoff_min=0.5, backoff_max=10.0, max_retry=0,
                 queue=True, queue_max=32, connect_timeout=5.0, ready_timeout=2.0,
                 stop_on_client_leave=True, token=None, logger=log, verbose=False):
        self.phone_host = phone_host
        self.phone_port = int(phone_port)
        self.local_port = int(local_port)
        self.bind = bind
        self.heartbeat_s = float(heartbeat_s)
        self.hb_timeout = float(hb_timeout)
        self.e2e_every_s = float(e2e_every_s)
        self.backoff_min = float(backoff_min)
        self.backoff_max = float(backoff_max)
        self.max_retry = int(max_retry)          # 0 = infini
        self.queue_enabled = bool(queue)
        self.queue_max = int(queue_max)
        self.connect_timeout = float(connect_timeout)
        self.ready_timeout = float(ready_timeout)
        self.stop_on_client_leave = bool(stop_on_client_leave)
        self.token = (token or '').strip() or None
        self.log = logger or log
        self.verbose = verbose

        # --- état du lien téléphone
        self.phone = None
        self._flux = None
        self.online = False                      # TCP + heartbeat OK
        self.ble_ok = None                       # None = inconnu, True/False
        self._t_ping = 0.0
        self._t_e2e = None
        self._t_derniere_e2e = 0.0
        self._dernier_trafic = 0.0          # dernier envoi quelconque (heartbeat inclus)
        self._dernier_trafic_client = 0.0   # derniere commande d'un client local

        # --- état local
        self.stop_flag = False
        self._srv = None
        self.clients = {}                        # sock -> dict(ecrit, addr, debut, wlock, authed, echecs)
        self.ecrivain = None                     # socket du client qui a le droit d'écrire
        self._lock_clients = threading.Lock()

        # --- file hors ligne (jamais de consigne moteur dedans)
        self.file = collections.deque()
        self._lock_file = threading.Lock()

        # --- corrélation des réponses (une requête à la fois)
        self._cv = threading.Condition()
        self._lignes = collections.deque(maxlen=128)

        self._wlock = threading.Lock()           # sérialise les écritures vers le téléphone
        self._threads = []
        self.t0 = None
        self._offline_since = None
        self.events = []
        self.stats = dict(connexions=0, reconnexions=0, essais=0, heartbeats_ok=0,
                          heartbeats_ko=0, ble_up=0, ble_down=0,
                          stops_reconnexion=0, stops_client_perdu=0, stops=0,
                          clients_total=0, clients_refuses=0, lignes_pc=0, lignes_rover=0,
                          queued=0, flushed=0, queue_dropped=0, offline_refused=0,
                          motion_refused=0, e2e_pings=0, last_rtt_ms=None,
                          rtt_max_ms=None, downtime_s=0.0)

    # --------------------------------------------------------------- utilitaires
    def _event(self, msg, force=False):
        self.events.append((round(time.time() - (self.t0 or time.time()), 2), msg))
        self.log(msg, self.verbose, force=force)

    def _dormir(self, d):
        fin = time.time() + max(0.0, d)
        while not self.stop_flag and time.time() < fin:
            time.sleep(min(0.05, max(0.0, fin - time.time())))

    def _pret(self):
        """Le lien est utilisable pour une commande (téléphone joignable + NUS)."""
        return self.online and self.ble_ok is not False

    # ------------------------------------------------------------------- envoi
    def _envoyer(self, ligne):
        """Écrit une ligne vers le téléphone. True si acceptée par le socket."""
        erreur = None
        ok = False
        with self._wlock:
            s = self.phone
            if s is None:
                return False
            try:
                s.sendall((ligne.rstrip('\r\n') + '\n').encode())
                ok = True
            except OSError as e:
                erreur = e
            self._dernier_trafic = time.time()
        if not ok:
            # hors du verrou : _lien_perdu reprend _wlock pour fermer la socket
            self._lien_perdu('écriture impossible (%s)' % erreur)
        return ok

    def _hors_ligne(self, cmd, premier):
        """Commande arrivée pendant que le lien est mort : file ou refus propre."""
        if premier in MOTION_CMDS:
            with self._lock_file:
                self.stats['motion_refused'] += 1
            self._event('REFUS sécurité : consigne moteur hors ligne jamais rejouée : %r' % cmd)
            return 'offline_motion'
        if not self.queue_enabled:
            with self._lock_file:
                self.stats['offline_refused'] += 1
            return 'offline'
        with self._lock_file:
            self.file.append(cmd)
            self.stats['queued'] += 1
            while len(self.file) > self.queue_max:
                vieille = self.file.popleft()
                self.stats['queue_dropped'] += 1
                self._event('file pleine : %r abandonnée' % vieille)
            taille = len(self.file)
        self._event('hors ligne : %r mis en file (%d en attente)' % (cmd, taille))
        return 'queued'

    def submit(self, cmd):
        """Soumet une commande. 'sent' | 'queued' | 'offline' | 'offline_motion' | 'reserve'."""
        cmd = (cmd or '').strip()
        if not cmd:
            return 'offline'
        premier = _premier_mot(cmd)
        if premier == 'stop':
            # STOP PRIORITAIRE : jamais mis en file, jamais retardé par la file.
            self.stats['stops'] += 1
            if self._envoyer('stop'):
                return 'sent'
            return 'offline'          # le stop de reconnexion couvre ce cas
        if cmd.startswith(PREFIXE_CTRL):
            return 'reserve'
        if not self._pret():
            return self._hors_ligne(cmd, premier)
        self.stats['lignes_pc'] += 1
        if self._envoyer(cmd):
            self._dernier_trafic_client = time.time()
            # un `ping` du client sert aussi de mesure : le prochain `pong` donne
            # la latence bout-en-bout des commandes (stats last_rtt_ms).
            if premier == 'ping' and self._t_e2e is None:
                self._t_e2e = time.time()
            return 'sent'
        return self._hors_ligne(cmd, premier)

    def request(self, cmd, timeout=3.0):
        """Envoie `cmd` et rend la 1re ligne rover suivante (ou None).

        Les réponses du firmware ne sont pas corrélées : à n'utiliser que pour du
        diagnostic/tests séquentiels (une requête à la fois).
        """
        with self._cv:
            self._lignes.clear()
        if self.submit(cmd) in ('offline', 'offline_motion', 'reserve'):
            return None
        fin = time.time() + timeout
        with self._cv:
            while time.time() < fin:
                if self._lignes:
                    return self._lignes.popleft()
                self._cv.wait(max(0.01, fin - time.time()))
        return None

    # --------------------------------------------------------------- vie du lien
    def _lien_perdu(self, raison):
        if not self.online:
            return
        self.online = False
        self.ble_ok = None
        if self._offline_since is None:
            self._offline_since = time.time()
        self._event('lien téléphone perdu (%s) -> reconnexion' % raison)
        with self._wlock:
            s, self.phone = self.phone, None
            self._flux = None
        if s is not None:
            try:
                s.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                s.close()
            except OSError:
                pass

    def _connecter(self):
        """Ouvre le lien vers le téléphone + lit le @ready. True si établi."""
        self.stats['essais'] += 1
        try:
            s = socket.create_connection((self.phone_host, self.phone_port),
                                         timeout=self.connect_timeout)
        except OSError as e:
            self._event('téléphone %s:%d injoignable (%s)'
                        % (self.phone_host, self.phone_port, e))
            return False
        try:
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        except OSError:
            pass
        flux = FluxLignes(s)
        with self._wlock:
            self.phone, self._flux = s, flux
        # Le service Android envoie `@ready ...` dès l'accept : on le lit ici pour
        # connaître l'état du lien GATT avant d'annoncer le lien comme utilisable.
        try:
            ligne = flux.lire(self.ready_timeout)
        except LienFerme:
            # Le service n'a rien dit et a fermé : on libère proprement le socket.
            self._event('@ready absent : lien fermé tout de suite')
            with self._wlock:
                self.phone, self._flux = None, None
            try:
                s.close()
            except OSError:
                pass
            return False
        if ligne is None:
            # Compatibilité : un autre service (ou un simple echo) peut ne rien dire.
            self._event('pas de @ready en %.1f s — mode compatibilité' % self.ready_timeout)
            self.ble_ok = None
        else:
            if ligne.startswith(PREFIXE_CTRL):
                self._traiter_controle(ligne)
            else:
                self._traiter_ligne_rover(ligne)
        self.online = True
        self.stats['connexions'] += 1
        if self._offline_since is not None:
            self.stats['downtime_s'] += time.time() - self._offline_since
            self._offline_since = None
        if self.stats['connexions'] > 1:
            self.stats['reconnexions'] += 1
        self._event('connecté à %s:%d (ble=%s)'
                    % (self.phone_host, self.phone_port, self.ble_ok), force=True)
        self._apres_connexion()
        return True

    def _apres_connexion(self):
        """À chaque (re)connexion : stop de sécurité D'ABORD, puis la file non-motion."""
        self._t_ping = time.time()
        self._t_e2e = None
        if self._envoyer('stop'):
            self.stats['stops_reconnexion'] += 1
            self._event('stop de sécurité envoyé à la (re)connexion')
        with self._lock_file:
            a_vider = list(self.file)
            self.file.clear()
        for cmd in a_vider:
            premier = _premier_mot(cmd)
            if premier in MOTION_CMDS:      # filet de sécurité : jamais de moteur
                self.stats['motion_refused'] += 1
                continue
            if self._envoyer(cmd):
                self.stats['flushed'] += 1
                self._event('file rejouée après reconnexion : %r' % cmd)
            else:
                with self._lock_file:
                    self.file.appendleft(cmd)
                break

    def _traiter_controle(self, ligne):
        """Ligne '@...' du service téléphone : jamais transmise aux clients."""
        mot = ligne.split(None, 1)[0].lower() if ligne.split() else ''
        if mot in ('@ready', '@hello'):
            ble = _token_cle(ligne, 'ble')
            if ble is None:
                self.ble_ok = None
            elif ble.lower() in ('up', 'ok', 'true', 'gatt'):
                self.ble_ok = True
                self.stats['ble_up'] += 1
            elif ble.lower() in ('down', 'none', 'ko', 'false'):
                self.ble_ok = False
                self.stats['ble_down'] += 1
            else:
                self.ble_ok = None          # valeur inconnue : état indéterminé
            self._event('téléphone prêt (%s)' % ligne, force=True)
            return
        if mot == '@pong':
            if self._t_ping:
                rtt = (time.time() - self._t_ping) * 1000.0
                self.stats['heartbeats_ok'] += 1
                self.stats['phone_rtt_ms'] = round(rtt, 1)
            return
        if mot == '@ble':
            arg = ligne.split()[1].lower() if len(ligne.split()) > 1 else 'down'
            self.ble_ok = arg in ('up', 'ok', 'true')
            self.stats['ble_up' if self.ble_ok else 'ble_down'] += 1
            self._event('état BLE : %s' % ('connecté' if self.ble_ok else 'perdu'), force=True)
            return
        if mot == '@err':
            self._event('erreur du téléphone : %s' % ligne[4:].strip(), force=True)
            return
        if mot == '@readonly':
            self._event('le téléphone nous a mis en lecture seule', force=True)
            return
        if mot == '@lockout':
            self._event('téléphone en lockout : %s' % ligne, force=True)
            return
        self._event('contrôle inconnu ignoré : %r' % ligne)

    def _traiter_ligne_rover(self, ligne):
        """Ligne du NUS (ou du faux téléphone) : on la diffuse aux clients locaux."""
        if not ligne:
            return
        if ligne == 'pong' and self._t_e2e:
            rtt = (time.time() - self._t_e2e) * 1000.0
            self._t_e2e = None
            self.stats['e2e_pings'] += 1
            self.stats['last_rtt_ms'] = round(rtt, 1)
            self.stats['rtt_max_ms'] = round(max(self.stats['rtt_max_ms'] or 0.0, rtt), 1)
        self.stats['lignes_rover'] += 1
        with self._cv:
            self._lignes.append(ligne)
            self._cv.notify_all()
        self._diffuser(ligne)

    def _attendre_pong(self, flux):
        """Attend '@pong' jusqu'à hb_timeout en traitant les lignes au passage."""
        fin = time.time() + self.hb_timeout
        ok = False
        while time.time() < fin and not self.stop_flag:
            try:
                ligne = flux.lire(max(0.02, fin - time.time()))
            except LienFerme:
                self._lien_perdu('lien fermé pendant le heartbeat')
                return False
            if ligne is None:
                break
            if ligne.lower() == '@pong':
                ok = True
                self._traiter_controle(ligne)
                break
            if ligne.startswith(PREFIXE_CTRL):
                self._traiter_controle(ligne)
            else:
                self._traiter_ligne_rover(ligne)
        if not ok:
            self.stats['heartbeats_ko'] += 1
            self._lien_perdu('pas de @pong en %.1f s' % self.hb_timeout)
        return ok

    def _boucle_lien(self):
        """Enveloppe de securite : une exception inattendue ne doit jamais tuer le fil."""
        try:
            self._boucle_lien_interne()
        except Exception as e:                      # noqa: BLE001 (relais = best effort)
            self._event('erreur interne du lien : %r' % e, force=True)
        finally:
            self._cloturer()

    def _boucle_lien_interne(self):
        delai = self.backoff_min
        while not self.stop_flag:
            if not self.online:
                if self._connecter():
                    delai = self.backoff_min
                    continue
                if self.max_retry and self.stats['essais'] >= self.max_retry:
                    self._event('abandon après %d essai(s)' % self.max_retry, force=True)
                    break
                self._dormir(delai)
                delai = min(delai * 2.0, self.backoff_max)
                continue
            s, flux = self.phone, self._flux
            if s is None or flux is None:
                self._lien_perdu('socket absente')
                continue
            try:
                r, _, _ = select.select([s], [], [], 0.2)
            except (OSError, ValueError):
                self._lien_perdu('select en erreur')
                continue
            if r:
                try:
                    ligne = flux.lire(1.0)
                except LienFerme:
                    self._lien_perdu('lien fermé')
                    continue
                if ligne is not None:
                    if ligne.startswith(PREFIXE_CTRL):
                        self._traiter_controle(ligne)
                    else:
                        self._traiter_ligne_rover(ligne)
            now = time.time()
            if now - self._t_ping >= self.heartbeat_s:
                self._t_ping = now
                if not self._envoyer('@ping'):
                    continue
                self._attendre_pong(flux)
                continue
            # sonde bout-en-bout (PC -> tel -> NUS -> rover) quand le lien est calme :
            # un `ping` rover mesure la latence réelle des commandes (stats last_rtt_ms).
            if (self.e2e_every_s > 0 and self.ble_ok is not False and self._t_e2e is None
                    and now - self._t_derniere_e2e >= self.e2e_every_s
                    and now - self._dernier_trafic_client >= 1.0):
                self._t_derniere_e2e = now
                if self._envoyer('ping'):
                    self._t_e2e = now
                    self.stats['lignes_pc'] += 1
        self._cloturer()

    def _cloturer(self):
        total = time.time() - (self.t0 or time.time())
        if self._offline_since is not None:
            self.stats['downtime_s'] += time.time() - self._offline_since
            self._offline_since = None
        haut = total - self.stats['downtime_s']
        self.stats['uptime_s'] = round(max(0.0, haut), 1)
        self.stats['total_s'] = round(total, 1)
        self.stats['dispo_pct'] = round(100.0 * haut / total, 2) if total > 0 else 100.0
        self.stats['ble'] = ('up' if self.ble_ok else 'down' if self.ble_ok is False else '?')

    # ------------------------------------------------------------------- clients
    def _repondre(self, entree, ligne):
        """Répond à UN client (verrou par client : un seul écrivain à la fois)."""
        with entree['wlock']:
            try:
                entree['sock'].sendall((ligne.rstrip('\r\n') + '\n').encode())
                return True
            except OSError:
                return False

    def _diffuser(self, ligne):
        with self._lock_clients:
            cibles = list(self.clients.values())
        for entree in cibles:
            self._repondre(entree, ligne)

    def _servir_client(self, sock, adresse):
        with self._lock_clients:
            ecrit = self.ecrivain is None
            entree = dict(sock=sock, ecrit=ecrit, addr=adresse, debut=time.time(),
                          wlock=threading.Lock(), authed=self.token is None, echecs=0,
                          lignes=0)
            self.clients[sock] = entree
            if ecrit:
                self.ecrivain = sock
            self.stats['clients_total'] += 1
        self._event('%s:%d connecté (%s)' % (adresse[0], adresse[1],
                                              'actif' if ecrit else 'lecture seule'), force=True)
        flux = FluxLignes(sock)
        try:
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        except OSError:
            pass
        try:
            self._repondre(entree, BANNIERE_LOCALE)
            if not ecrit:
                self._repondre(entree, 'err readonly')
            while not self.stop_flag:
                try:
                    ligne = flux.lire(0.5)
                except LienFerme:
                    break
                if ligne is None:
                    continue
                if not ligne:
                    continue
                # --- auth locale optionnelle (--token)
                if self.token and not entree['authed']:
                    if ligne == 'auth ' + self.token:
                        entree['authed'] = True
                        self._repondre(entree, 'ok auth')
                    else:
                        entree['echecs'] += 1
                        self.stats['clients_refuses'] += 1
                        self._repondre(entree, 'err auth')
                        self._event('%s:%d : auth locale refusée (%d/5)'
                                    % (adresse[0], adresse[1], entree['echecs']), force=True)
                        if entree['echecs'] >= 5:
                            break
                    continue
                if ligne.startswith(PREFIXE_CTRL):
                    self._repondre(entree, 'err reserved')
                    continue
                if not entree['ecrit']:
                    self._repondre(entree, 'err readonly')
                    continue
                entree['lignes'] += 1
                res = self.submit(ligne)
                if res == 'offline_motion':
                    self._repondre(entree, 'err offline_motion')
                elif res == 'offline':
                    self._repondre(entree, 'err offline')
                elif res == 'reserve':
                    self._repondre(entree, 'err reserved')
        finally:
            with self._lock_clients:
                self.clients.pop(sock, None)
                etait_ecrivain = self.ecrivain is sock
                if etait_ecrivain:
                    self.ecrivain = None
            try:
                sock.close()
            except OSError:
                pass
            self._event('%s:%d déconnecté (%d ligne(s))'
                        % (adresse[0], adresse[1], entree['lignes']), force=True)
            if etait_ecrivain and self.stop_on_client_leave:
                # Sécurité : plus personne ne pilote -> consigne 0 (le firmware
                # coupe aussi les moteurs à la perte du dernier client).
                if self._envoyer('stop'):
                    self.stats['stops_client_perdu'] += 1
                    self._event('client actif parti -> stop de sécurité envoyé')

    def _boucle_ecoute(self):
        try:
            self._boucle_ecoute_interne()
        except Exception as e:                      # noqa: BLE001
            self._event('erreur interne de l\'ecoute locale : %r' % e, force=True)

    def _boucle_ecoute_interne(self):
        while not self.stop_flag:
            try:
                client, adresse = self._srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            threading.Thread(target=self._servir_client, args=(client, adresse),
                             daemon=True).start()

    # ---------------------------------------------------------------- cycle de vie
    def start(self):
        """Ouvre l'écoute locale puis démarre les fils. Lève OSError si le port est pris."""
        self.t0 = time.time()
        self._dernier_trafic = time.time()
        self._dernier_trafic_client = time.time()
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        _options_ecoute(srv)
        try:
            srv.bind((self.bind, self.local_port))
        except OSError as e:
            srv.close()
            raise OSError('écoute impossible sur %s:%d (%s)'
                          % (self.bind, self.local_port, e))
        srv.listen(8)
        srv.settimeout(0.3)
        self._srv = srv
        self.local_port = srv.getsockname()[1]      # utile avec local_port=0
        self._event('relais à l\'écoute sur %s:%d -> téléphone %s:%d'
                    % (self.bind, self.local_port, self.phone_host, self.phone_port),
                    force=True)
        for cible in (self._boucle_ecoute, self._boucle_lien):
            t = threading.Thread(target=cible, daemon=True)
            t.start()
            self._threads.append(t)
        return self

    def wait_online(self, timeout=5.0):
        """Attend que le lien soit utilisable. True si prêt avant le timeout."""
        fin = time.time() + timeout
        while time.time() < fin:
            if self._pret():
                return True
            time.sleep(0.02)
        return self._pret()

    def stop(self, join_timeout=1.0):
        """Arrêt propre : stop de sécurité, fermeture des sockets, fin des fils."""
        if self.stop_flag:
            return self
        # stop prioritaire avant de couper (best effort, jamais de rejeu)
        if self.online:
            try:
                self._envoyer('stop')
            except Exception:
                pass
        self.stop_flag = True
        with self._wlock:
            s = self.phone
        for sock in (s, self._srv):
            if sock is None:
                continue
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                sock.close()
            except OSError:
                pass
        with self._lock_clients:
            clients = list(self.clients.values())
        for entree in clients:
            try:
                entree['sock'].shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                entree['sock'].close()
            except OSError:
                pass
        fin = time.time() + max(0.0, join_timeout)
        for t in self._threads:
            t.join(max(0.0, fin - time.time()))
        self.online = False
        self._cloturer()
        self._event('relais arrêté', force=True)
        return self


def start_relay(phone_host, phone_port=PORT_PHONE_DEFAUT, local_port=PORT_LOCAL_DEFAUT, **kw):
    """Démarre le relais et le rend prêt.

    >>> relais = start_relay('100.75.57.23')      # 127.0.0.1:14243 -> tel:19091
    >>> relais.submit('ping')
    >>> relais.stop()

    Options utiles : bind='127.0.0.1', token='ASTRA-...', queue=False,
    heartbeat_s=3.0, hb_timeout=3.0, backoff_min=0.5, backoff_max=10.0,
    max_retry=0, connect_timeout=5.0, stop_on_client_leave=True, verbose=False.
    Lève OSError si le port local est déjà utilisé.
    """
    relais = BleRelay(phone_host, phone_port=phone_port, local_port=local_port, **kw)
    return relais.start()


# ------------------------------------------------------------- faux téléphone (tests)
class FakePhone(threading.Thread):
    """Faux « téléphone » local : accepte le relais, imite le service BleRelay + NUS.

    Sert aux tests sans matériel (`--simulate`) : il répond comme le firmware sur
    le canal BLE (`pong`, `ok auth`, `status ...`, `ok move`), peut ajouter de la
    latence (`latency_ms`) et couper le lien dans des fenêtres scriptées (`drops`).
    """

    def __init__(self, port=0, drops=(), latency_ms=0.0, ble=True, host='127.0.0.1',
                 logger=None):
        super().__init__(daemon=True)
        self.host = host
        self.port = int(port)
        self.drops = list(drops)
        self.latency_ms = float(latency_ms)
        self.ble = ble                              # False = simule un rover BLE absent
        self.log = logger or (lambda m, *a, **k: None)
        self.received = []                        # (t_s, ligne) reçues du relais
        self.connections = 0
        self._lock = threading.Lock()
        self._srv = None
        self._clients = set()
        self._t0 = None
        self._stop = threading.Event()

    # ---- fenêtres de perte
    def _en_perte(self, now=None):
        now = time.time() - self._t0 if now is None else now
        for debut, duree in self.drops:
            if debut <= now < debut + duree:
                return True
        return False

    def _couper_clients(self):
        with self._lock:
            clients = list(self._clients)
            self._clients = set()
        for c in clients:
            try:
                c.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                c.close()
            except OSError:
                pass

    def run(self):
        self._t0 = time.time()
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        _options_ecoute(srv)
        srv.bind((self.host, self.port))
        srv.listen(4)
        srv.settimeout(0.1)
        self._srv = srv
        self.port = srv.getsockname()[1]
        while not self._stop.is_set():
            if self._en_perte():
                self._couper_clients()
            try:
                conn, _ = srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            if self._en_perte():
                try:
                    conn.close()
                except OSError:
                    pass
                continue
            with self._lock:
                self._clients.add(conn)
                self.connections += 1
            threading.Thread(target=self._servir, args=(conn,), daemon=True).start()
        try:
            srv.close()
        except OSError:
            pass

    def _servir(self, conn):
        conn.settimeout(0.2)
        flux = FluxLignes(conn)
        try:
            conn.sendall(('@ready proto=1 ble=%s\n' % ('up' if self.ble else 'none')).encode())
            while not self._stop.is_set() and not self._en_perte():
                try:
                    ligne = flux.lire(0.2)
                except LienFerme:
                    return
                if ligne is None:
                    continue
                if ligne.lower() == '@ping':
                    conn.sendall(b'@pong\n')
                    continue
                if ligne == '@reset':
                    conn.sendall(('@ble %s\n' % ('up' if self.ble else 'down')).encode())
                    continue
                with self._lock:
                    self.received.append((round(time.time() - self._t0, 3), ligne))
                if self.latency_ms:
                    time.sleep(self.latency_ms / 1000.0)
                if not self.ble:
                    conn.sendall(b'@err ble_down\n')
                    continue
                rep = self._reponse(ligne)
                if rep:
                    conn.sendall((rep + '\n').encode())
        except OSError:
            pass
        finally:
            with self._lock:
                self._clients.discard(conn)
            try:
                conn.close()
            except OSError:
                pass

    @staticmethod
    def _reponse(ligne):
        """Réponses imitées du firmware (canal BLE : auth exigée en 1re ligne)."""
        p = ligne.split()
        if not p:
            return ''
        c = p[0].lower()
        if c == 'ping':
            return 'pong'
        if c == 'auth':
            return 'ok auth'
        if c == 'status':
            return ('status uptime_s=42 wifi=sta ssid=RoverPC ip=10.194.178.52 rssi=-45 '
                    'bat=7.2 temp_c=31.0 tilt=0 lockout=0 ota=none vbus=1 pm=off')
        if c == 'stop':
            return ''                     # le firmware ne répond rien à stop
        if c == 'move':
            return 'ok move'
        if c == 'speed':
            return 'speed 25'
        if c == 'help':
            return 'help: commandes (canal BLE ; auth requise)'
        return 'ok %s' % c

    def stop_fake(self):
        self._stop.set()
        self._couper_clients()
        srv, self._srv = self._srv, None
        if srv is not None:
            try:
                srv.close()
            except OSError:
                pass

    def lignes(self):
        with self._lock:
            return [l for _, l in self.received]


# ----------------------------------------------------------------------- CLI
def _parse_drop(spec):
    debut, duree = spec.split(':')
    return (float(debut), float(duree))


def main(argv=None):
    try:
        sys.stdout.reconfigure(errors='replace')
    except (AttributeError, ValueError):
        pass
    ap = argparse.ArgumentParser(
        description='Relais BLE PC (127.0.0.1:14243) -> téléphone (Tailscale:19091) -> NUS rover')
    ap.add_argument('--phone', default=os.environ.get('ROVER_PHONE_TS', ''),
                    help='host Tailscale du téléphone (100.x.y.z)')
    ap.add_argument('--phone-port', type=int, default=PORT_PHONE_DEFAUT)
    ap.add_argument('--local-port', type=int, default=PORT_LOCAL_DEFAUT,
                    help='0 = port éphémère (affiché au démarrage)')
    ap.add_argument('--bind', default='127.0.0.1')
    ap.add_argument('--token', default=os.environ.get('ROVER_TOKEN', ''),
                    help='exige `auth <token>` côté client local (défaut : aucun)')
    ap.add_argument('--heartbeat', type=float, default=3.0)
    ap.add_argument('--hb-timeout', type=float, default=3.0)
    ap.add_argument('--e2e', type=float, default=5.0, help='sonde bout-en-bout (s), 0 = jamais')
    ap.add_argument('--backoff-min', type=float, default=0.5)
    ap.add_argument('--backoff-max', type=float, default=10.0)
    ap.add_argument('--max-retry', type=int, default=0, help='0 = infini')
    ap.add_argument('--no-queue', action='store_true')
    ap.add_argument('--no-stop-on-leave', action='store_true')
    ap.add_argument('--cmd', action='append', default=[], help='commande à soumettre (répétable)')
    ap.add_argument('--cmd-delay', type=float, default=0.0)
    ap.add_argument('--duration', type=float, default=0.0, help='0 = infini')
    ap.add_argument('--simulate', action='store_true', help='faux téléphone local')
    ap.add_argument('--sim-port', type=int, default=0)
    ap.add_argument('--sim-drop', action='append', default=[], help='fenêtre "debut:duree" (s)')
    ap.add_argument('--sim-latency', type=float, default=0.0, help='latence ajoutée (ms)')
    ap.add_argument('--verbose', action='store_true')
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args(argv)

    faux = None
    if args.simulate:
        drops = [_parse_drop(d) for d in args.sim_drop]
        faux = FakePhone(port=args.sim_port, drops=drops, latency_ms=args.sim_latency)
        faux.start()
        time.sleep(0.2)
        host, port = faux.host, faux.port
        log('simulation : faux téléphone sur %s:%d (pertes=%s, latence=%.0f ms)'
            % (host, port, drops or 'aucune', args.sim_latency), force=True)
    else:
        if not args.phone:
            print('ERREUR : --phone manquant (ou ROVER_PHONE_TS, ou --simulate)', file=sys.stderr)
            return 1
        host, port = args.phone, args.phone_port
        if args.bind not in ('127.0.0.1', 'localhost'):
            log('ATTENTION : écoute sur %s — le canal BLE exige un token mais reste '
                'sniffable à proximité, ne jamais exposer ce port hors de la machine locale'
                % args.bind, force=True)

    relais = None
    try:
        relais = start_relay(host, phone_port=port, local_port=args.local_port,
                             bind=args.bind, heartbeat_s=args.heartbeat,
                             hb_timeout=args.hb_timeout, e2e_every_s=args.e2e,
                             backoff_min=args.backoff_min, backoff_max=args.backoff_max,
                             max_retry=args.max_retry, queue=not args.no_queue,
                             stop_on_client_leave=not args.no_stop_on_leave,
                             token=args.token or None, verbose=args.verbose)
    except OSError as e:
        print('ERREUR : %s' % e, file=sys.stderr)
        if faux:
            faux.stop_fake()
        return 2
    log('profil PC à utiliser : 127.0.0.1:%d (lien BLE NUS)' % relais.local_port, force=True)

    def soumettre():
        if args.cmd_delay > 0:
            time.sleep(args.cmd_delay)
        for c in args.cmd:
            r = relais.submit(c)
            log('submit %r -> %s' % (c, r), force=True)

    if args.cmd:
        threading.Thread(target=soumettre, daemon=True).start()

    fin = time.time() + args.duration if args.duration > 0 else None
    try:
        while not relais.stop_flag:
            time.sleep(0.1)
            if fin is not None and time.time() >= fin:
                break
    except KeyboardInterrupt:
        log('arrêt demandé', force=True)
    finally:
        relais.stop()
        if faux:
            faux.stop_fake()

    stats = dict(relais.stats)
    if faux:
        stats['faux_phone_connexions'] = faux.connections
        stats['faux_phone_recu'] = faux.lignes()
    if args.json:
        print(json.dumps(stats, indent=2, ensure_ascii=False))
    else:
        print('--- bilan relais BLE ---')
        for k, v in stats.items():
            print('  %-18s %s' % (k, v))
    return 0


if __name__ == '__main__':
    sys.exit(main())
