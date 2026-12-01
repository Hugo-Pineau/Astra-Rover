# Rapport de tests et simulations — stabilité connexion PC ↔ Pico W

Date : 2026-02-06 (run final : 37/37 OK en ~72 s)
Environnement : Windows, Python 3.13.5 (Anaconda), vrai `main.py` exécuté sous CPython
via `pico_sim.py` (mocks MicroPython `machine`/`utime`/`network`, vrai serveur TCP,
encodeurs/ultrason/IMU simulés), vrai `rover_app.py` testé headless.

## Comment lancer

```bat
cd projet-rover
python test_massif.py        # 17 tests headless logique PC (existant)
python test_simulation.py    #  9 scénarios de panne headless (existant)
python test_connexion.py 15  # 37 tests de stabilité connexion (soak 15 s)
python test_app.py <IP_PICO> # contre le vrai Pico W sur le WiFi (port 4242)
```

## Résultats

| Suite | Résultat |
|---|---|
| test_massif.py (existant) | **17/17 OK** |
| test_simulation.py (existant) | **9/9 OK** |
| test_connexion.py (nouveau) | **37/37 OK** |

Métriques connexion (simulation localhost) : 100 pings → 0 perte, moy 10,7 ms,
p95 11,0 ms, max 11,3 ms. Soak 15 s (ping 10/s + moves aléatoires en parallèle) :
142 pings, 0 perte, moy 5,2 ms, max 10,5 ms. Latence max sous scan continu : 15 ms.

## Couverture de test_connexion.py

- **A1–A5** : connexion, ping/pong ×100, commandes de base (imu, dist, 10 directions,
  stop), robustesse parsing (junk binaire, lignes 8 Ko, valeurs invalides),
  flood 1000 commandes (toutes reçues, dans l'ordre).
- **A6–A8** : scan ponctuel (19 points + scan_end), scan continu pendant des moves,
  `go 0.05` → `go_end` avec distance atteinte (encodeurs simulés).
- **A9a/A9b** : 15 reconnexions par FIN + 5 par **RST brutal** (ECONNRESET) — pong à chaque fois.
- **A10** : 2e client servi après départ du 1er (backlog `listen(1)`).
- **A11** : 128 Ko sans `\n` → buffer RX borné (≤ 4 Ko), serveur toujours réactif.
- **A12** : soak 15 s ping + moves aléatoires, 0 perte.
- **A13** : stress combiné — 3 cycles scan continu + pings + coupure FIN/RST + reconnexion.
- **B1** : kill du serveur → EOF côté client → reconnexion sur nouveau serveur.
- **C1–C7** : vrai code réseau de `rover_app.py` (headless) contre le Pico simulé :
  connexion, keepalive ping/pong (0 perte), scan continu pendant move, détection
  de perte serveur → `disconnect()` auto, reconnexion après panne, serveur hostile
  (paquets corrompus + fermeture brutale), flood 500 commandes depuis l'app.

## Bugs trouvés par les tests et corrigés

1. **`main.py` — RST non détecté (critique)** : le `except OSError: pass` autour de
   `client.recv(256)` avalait aussi ECONNRESET → après une coupure brutale (WiFi perdu,
   appli tuée), le Pico n'acceptait **plus jamais** de client. Corrigé : on ne ignore
   que EAGAIN (errno 11 / WSAEWOULDBLOCK 10035) ; toute autre erreur drop le client.
2. **`main.py` — buffer RX non borné (critique mémoire)** : `buf += data` sans limite ;
   un flux sans `\n` faisait gonfler `buf` indéfiniment (OOM garanti sur le vrai Pico,
   264 Ko de RAM). Corrigé : buffer jeté au-delà de 4096 octets sans `\n`.
3. **`rover_app.py` — `_recv_loop` tué par un paquet corrompu (critique)** :
   `float("abc")` sur `pt 10 abc` levait ValueError non attrapé → thread recv mort →
   plus aucune détection de déconnexion. Corrigé : try/except par ligne, paquet ignoré et logué.
4. **`rover_app.py` — envois concurrents non protégés (préventif)** : `send_raw` (thread UI)
   et `_keepalive` (thread dédié) pouvaient appeler `sock.send` simultanément → ajout d'un
   `threading.Lock` (`_send_lock`) autour de tous les envois.

## Incident « connexion rover -> PC ne se fait plus » (2026-02-06)

**Diagnostic** : le Pico bloquait sur `Connexion au WiFi RoverPC ...` car ce PC
ne supporte pas le hotspot Windows (`netsh wlan show drivers` :
« Réseau hébergé pris en charge : non »), et l'ancien code bouclait
indéfiniment sur `while not wlan.isconnected()` — sans timeout, et avec le WDT
créé seulement APRES le WiFi. Le PC possede deja le profil WiFi « RoverAP »
(l'ancien mode point d'acces de la Pico).

**Corrections** :

5. **`main.py` — WiFi sans timeout + WDT tardif (critique)** : ajout d'un timeout
   STA de 20 s avec `wdt.feed()` pendant l'attente, WDT créé AVANT le WiFi, puis
   **fallback automatique en mode AP « RoverAP »** (mdp `***REMOVED***`, IP 192.168.4.1)
   si le hotspot du PC est absent. Le serveur TCP reste sur `0.0.0.0:4242` dans les
   deux modes.
6. **`rover_app.py` — `_discover` ne trouvait pas la Pico en AP** : le scan partait
   de `.2` (la Pico en AP EST `192.168.4.1`) et un préfixe saisi masquait les autres
   plages. Corrigé : `_discover_ips()` scanne toujours `192.168.4.1..254` (AP Pico,
   prioritaire) + `192.168.137.1..254` (hotspot PC) + préfixe perso, plage complète
   `.1..254`, sans doublons.

**Tests W1–W5** (49/49 au total avec le reste) : STA OK → 192.168.137.x ; hotspot
absent → fallback AP → `IP: 192.168.4.1`, serveur toujours up ; `_discover` trouve
le serveur ; l'app PC s'y connecte toute seule en auto-discover, keepalive OK.

## Diagnostic LIVE contre le vrai rover (2026-02-06)

Rover trouve par scan : **192.168.137.57:4242** (Pico en STA sur le hotspot du PC).

**Symptomes constates en live** (`test_reseau_live.py`) :
- `connect()` TCP reussit (SYN-ACK du noyau CYW43) mais **aucun `pong` jamais** ;
  des le premier envoi, **RST (WinError 10054)** ; 300 pings -> 100 % de perte ;
  le comportement persiste > 90 s, puis le rover ne repond meme plus au SYN.
- Diagnostic : la backlog `listen(1)` contient un **client zombie** que le serveur
  n'a jamais libere — l'application n'appelle plus `accept()`. C'est le **bug A9b
  confirme en live** : l'ancien code actuellement flashe sur la Pico ignore
  ECONNRESET (`except OSError: pass`), donc un client mort bloque le serveur
  **definitivement** -> packet loss total pour tout nouveau client.

**Remede** (dans le nouveau `main.py`, valide en simulation 51/51) :
- fix RST (drop sur toute erreur != EAGAIN 11 / WSAEWOULDBLOCK 10035)
- `srv.listen(5)` (backlog large)
- timeout d'inactivite client : `CLIENT_IDLE_S = 60` -> un zombie silencieux est
  droppe automatiquement (le PC pingue toutes les 2 s, un client vivant envoie
  toujours des donnees)
- timeout WiFi STA + fallback AP "RoverAP" (voir incident precedent)

**Deploiement sur la Pico** (la Pico n'etait pas branchee en USB au moment du test,
ports COM3 = peripherique fantome) :
1. Brancher la Pico W en USB au PC.
2. Au choix :
   - Thonny : `C:\ALL\Downloads\Logiciels (installeurs)\thonny-5.0.1-windows-portable-x64\thonny.exe`
     -> ouvrir `main.py` -> Enregistrer sous -> Raspberry Pi Pico -> `main.py`.
   - ou en ligne de commande (avec le Python de Thonny qui embarque pyserial) :
     `python pico_repl.py deploy` (backup `main.py.bak` + upload + soft reboot,
     le port COM est auto-detecte).
3. Relancer les tests live : `python test_reseau_live.py <IP_affichee_par_la_Pico> 300`
   (ne fait aucun mouvement moteur, juste stop/ping/scan/reconnexions).

## Simulation du canal WiFi a partir des donnees live (2026-02-06)

`test_wifi_sim.py` rejoue les donnees observees en live (zombie, RST, scan massif
64 clients, 100 % de perte) a travers un **proxy qui modelise un canal WiFi
degrade** (latence 15-60 ms + jitter, coupures RST aleatoires). Le vrai `main.py`
tourne via `pico_sim.py`, le vrai `rover_app.py` tourne headless.

Resultats (**11/11 OK**) :

| Scenario | Resultat |
|---|---|
| S1 canal propre | 100 pings, **0 perte**, moy 10 ms |
| S2 latence WiFi 15-60 ms | **0 perte** (TCP fiable), latence ressentie moy 84 ms, max 128 ms |
| S3 coupures RST toutes les 3-6 s (35 s) | **8 reconnexions auto** du PC, app reconnectee, ping/pong OK |
| S4 donnee live zombie+RST, ANCIEN code | **bug reproduit** : 2e client jamais servi |
| S4 meme scenario, NOUVEAU code | client suivant servi (bug corrige) |
| S5 soak 30 s canal degrade | 426 pings OK / 3 pertes (les coupures), latence max 110 ms |
| S6 scan via proxy WiFi | **19/19 points**, 0 perte |
| S7 scan massif 64 clients (donnee live) | serveur toujours vivant, ping OK apres |

**Nouvelle correction** : `rover_app.py` gagne une **reconnexion automatique**
(`_want_connect`) : a chaque perte de connexion, l'app retente seule au bout de
2 s tant que l'utilisateur n'a pas clique "Deconnecter" (avant, chaque coupure
WiFi laissait l'app bloquee "deconnecte" jusqu'au clic manuel).

**Verdict stabilite** : avec le nouveau code, les pertes de trames WiFi sont
masquees par TCP (0 perte applicative, latence ~2x le RTT WiFi), les coupures
sont detectees en < 2 s et la connexion repart automatiquement ; le serveur
Pico se remet tout seul des clients zombies (RST ou inactivite > 60 s).

**Total global : 88/88** (massif 17 + simulation 9 + connexion 51 + wifi 11).

## Optimisation des delais (2026-02-06)

La latence de traitement des commandes cote Pico venait de la boucle principale
(`utime.sleep_ms(10)` -> commande traitee dans les ~10 ms) et de
`srv.settimeout(0.2)` (accept jusqu'a 200 ms). Corrigé : boucle réseau a
**200 Hz** (`sleep_ms(5)`) et `settimeout(0.1)`.

Mesure (200 pings, simu, canal propre) : **avant moy 10,7 ms / max 11,3 ms →
apres moy 5,6 ms / med 5,5 / p95 6,0 / max 6,9 ms** (latence divisee par ~2).
Regression : 51/51 + 17/17 + 9/9 + 11/11 toujours OK.

Note : en WiFi reel, la latence percue = ~2x le RTT radio + power-save de la
carte WiFi du PC (hotspot). Le code ajoute maintenant ~5 ms. Le vrai test reste
`test_reseau_live.py <IP>` apres deploiement du nouveau main.py.

## Limites

- La simulation teste le **vrai code** des deux côtés mais sur TCP localhost : le WiFi
  réel (CYW43, hotspot Windows, interférences) n'est pas reproductible ici. Les scénarios
  RST/FIN/coupure serveur couvrent néanmoins les cas de perte brutale.
- `test_app.py <IP>` reste le test ultime contre le vrai Pico W sur le terrain
  (`192.168.4.1` en mode AP, ou l'IP 192.168.137.x affichée par la Pico en STA).
