# Rapport de tests et simulations â€” stabilitÃ© connexion PC â†” Pico W

Date : 2026-02-06 (run final : 37/37 OK en ~72 s)
Environnement : Windows, Python 3.13.5 (Anaconda), vrai `main.py` exÃ©cutÃ© sous CPython
via `pico_sim.py` (mocks MicroPython `machine`/`utime`/`network`, vrai serveur TCP,
encodeurs/ultrason/IMU simulÃ©s), vrai `rover_app.py` testÃ© headless.

## Comment lancer

```bat
cd projet-rover
python test_massif.py        # 17 tests headless logique PC (existant)
python test_simulation.py    #  9 scÃ©narios de panne headless (existant)
python test_connexion.py 15  # 37 tests de stabilitÃ© connexion (soak 15 s)
python test_app.py <IP_PICO> # contre le vrai Pico W sur le WiFi (port 4242)
```

## RÃ©sultats

| Suite | RÃ©sultat |
|---|---|
| test_massif.py (existant) | **17/17 OK** |
| test_simulation.py (existant) | **9/9 OK** |
| test_connexion.py (nouveau) | **37/37 OK** |

MÃ©triques connexion (simulation localhost) : 100 pings â†’ 0 perte, moy 10,7 ms,
p95 11,0 ms, max 11,3 ms. Soak 15 s (ping 10/s + moves alÃ©atoires en parallÃ¨le) :
142 pings, 0 perte, moy 5,2 ms, max 10,5 ms. Latence max sous scan continu : 15 ms.

## Couverture de test_connexion.py

- **A1â€“A5** : connexion, ping/pong Ã—100, commandes de base (imu, dist, 10 directions,
  stop), robustesse parsing (junk binaire, lignes 8 Ko, valeurs invalides),
  flood 1000 commandes (toutes reÃ§ues, dans l'ordre).
- **A6â€“A8** : scan ponctuel (19 points + scan_end), scan continu pendant des moves,
  `go 0.05` â†’ `go_end` avec distance atteinte (encodeurs simulÃ©s).
- **A9a/A9b** : 15 reconnexions par FIN + 5 par **RST brutal** (ECONNRESET) â€” pong Ã  chaque fois.
- **A10** : 2e client servi aprÃ¨s dÃ©part du 1er (backlog `listen(1)`).
- **A11** : 128 Ko sans `\n` â†’ buffer RX bornÃ© (â‰¤ 4 Ko), serveur toujours rÃ©actif.
- **A12** : soak 15 s ping + moves alÃ©atoires, 0 perte.
- **A13** : stress combinÃ© â€” 3 cycles scan continu + pings + coupure FIN/RST + reconnexion.
- **B1** : kill du serveur â†’ EOF cÃ´tÃ© client â†’ reconnexion sur nouveau serveur.
- **C1â€“C7** : vrai code rÃ©seau de `rover_app.py` (headless) contre le Pico simulÃ© :
  connexion, keepalive ping/pong (0 perte), scan continu pendant move, dÃ©tection
  de perte serveur â†’ `disconnect()` auto, reconnexion aprÃ¨s panne, serveur hostile
  (paquets corrompus + fermeture brutale), flood 500 commandes depuis l'app.

## Bugs trouvÃ©s par les tests et corrigÃ©s

1. **`main.py` â€” RST non dÃ©tectÃ© (critique)** : le `except OSError: pass` autour de
   `client.recv(256)` avalait aussi ECONNRESET â†’ aprÃ¨s une coupure brutale (WiFi perdu,
   appli tuÃ©e), le Pico n'acceptait **plus jamais** de client. CorrigÃ© : on ne ignore
   que EAGAIN (errno 11 / WSAEWOULDBLOCK 10035) ; toute autre erreur drop le client.
2. **`main.py` â€” buffer RX non bornÃ© (critique mÃ©moire)** : `buf += data` sans limite ;
   un flux sans `\n` faisait gonfler `buf` indÃ©finiment (OOM garanti sur le vrai Pico,
   264 Ko de RAM). CorrigÃ© : buffer jetÃ© au-delÃ  de 4096 octets sans `\n`.
3. **`rover_app.py` â€” `_recv_loop` tuÃ© par un paquet corrompu (critique)** :
   `float("abc")` sur `pt 10 abc` levait ValueError non attrapÃ© â†’ thread recv mort â†’
   plus aucune dÃ©tection de dÃ©connexion. CorrigÃ© : try/except par ligne, paquet ignorÃ© et loguÃ©.
4. **`rover_app.py` â€” envois concurrents non protÃ©gÃ©s (prÃ©ventif)** : `send_raw` (thread UI)
   et `_keepalive` (thread dÃ©diÃ©) pouvaient appeler `sock.send` simultanÃ©ment â†’ ajout d'un
   `threading.Lock` (`_send_lock`) autour de tous les envois.

## Incident Â« connexion rover -> PC ne se fait plus Â» (2026-02-06)

**Diagnostic** : le Pico bloquait sur `Connexion au WiFi RoverPC ...` car ce PC
ne supporte pas le hotspot Windows (`netsh wlan show drivers` :
Â« RÃ©seau hÃ©bergÃ© pris en charge : non Â»), et l'ancien code bouclait
indÃ©finiment sur `while not wlan.isconnected()` â€” sans timeout, et avec le WDT
crÃ©Ã© seulement APRES le WiFi. Le PC possede deja le profil WiFi Â« RoverAP Â»
(l'ancien mode point d'acces de la Pico).

**Corrections** :

5. **`main.py` â€” WiFi sans timeout + WDT tardif (critique)** : ajout d'un timeout
   STA de 20 s avec `wdt.feed()` pendant l'attente, WDT crÃ©Ã© AVANT le WiFi, puis
   **fallback automatique en mode AP Â« RoverAP Â»** (mdp `***REMOVED***`, IP 192.168.4.1)
   si le hotspot du PC est absent. Le serveur TCP reste sur `0.0.0.0:4242` dans les
   deux modes.
6. **`rover_app.py` â€” `_discover` ne trouvait pas la Pico en AP** : le scan partait
   de `.2` (la Pico en AP EST `192.168.4.1`) et un prÃ©fixe saisi masquait les autres
   plages. CorrigÃ© : `_discover_ips()` scanne toujours `192.168.4.1..254` (AP Pico,
   prioritaire) + `192.168.137.1..254` (hotspot PC) + prÃ©fixe perso, plage complÃ¨te
   `.1..254`, sans doublons.

**Tests W1â€“W5** (49/49 au total avec le reste) : STA OK â†’ 192.168.137.x ; hotspot
absent â†’ fallback AP â†’ `IP: 192.168.4.1`, serveur toujours up ; `_discover` trouve
le serveur ; l'app PC s'y connecte toute seule en auto-discover, keepalive OK.

## Diagnostic LIVE contre le vrai rover (2026-02-06)

Rover trouve par scan : **192.168.137.57:4242** (Pico en STA sur le hotspot du PC).

**Symptomes constates en live** (`test_reseau_live.py`) :
- `connect()` TCP reussit (SYN-ACK du noyau CYW43) mais **aucun `pong` jamais** ;
  des le premier envoi, **RST (WinError 10054)** ; 300 pings -> 100 % de perte ;
  le comportement persiste > 90 s, puis le rover ne repond meme plus au SYN.
- Diagnostic : la backlog `listen(1)` contient un **client zombie** que le serveur
  n'a jamais libere â€” l'application n'appelle plus `accept()`. C'est le **bug A9b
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
`srv.settimeout(0.2)` (accept jusqu'a 200 ms). CorrigÃ© : boucle rÃ©seau a
**200 Hz** (`sleep_ms(5)`) et `settimeout(0.1)`.

Mesure (200 pings, simu, canal propre) : **avant moy 10,7 ms / max 11,3 ms â†’
apres moy 5,6 ms / med 5,5 / p95 6,0 / max 6,9 ms** (latence divisee par ~2).
Regression : 51/51 + 17/17 + 9/9 + 11/11 toujours OK.

Note : en WiFi reel, la latence percue = ~2x le RTT radio + power-save de la
carte WiFi du PC (hotspot). Le code ajoute maintenant ~5 ms. Le vrai test reste
`test_reseau_live.py <IP>` apres deploiement du nouveau main.py.

## Limites

- La simulation teste le **vrai code** des deux cÃ´tÃ©s mais sur TCP localhost : le WiFi
  rÃ©el (CYW43, hotspot Windows, interfÃ©rences) n'est pas reproductible ici. Les scÃ©narios
  RST/FIN/coupure serveur couvrent nÃ©anmoins les cas de perte brutale.
- `test_app.py <IP>` reste le test ultime contre le vrai Pico W sur le terrain
  (`192.168.4.1` en mode AP, ou l'IP 192.168.137.x affichÃ©e par la Pico en STA).
