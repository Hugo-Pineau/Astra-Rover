<<<<<<< HEAD
# ðŸ—ºï¸ ROADMAP â€” Projet Astra-Rover

> Document de planification stratÃ©gique. Chaque objectif est mappÃ© Ã  l'Ã©tat actuel du code
> (build 1415, voir `GUIDE.md`), puis organisÃ© en phases avec prioritÃ©s, dÃ©pendances et livrables.
>
> **LÃ©gende Ã©tat** : âœ… Fait Â· ðŸŸ¡ Partiel Â· âŒ Ã€ faire

---

## 1. Vue d'ensemble des objectifs

| # | Objectif | Ã‰tat | Commentaire (build 1415) |
|---|---|---|---|
| 1 | Connexion Â« infinie Â» via 4G | ðŸŸ¡ | Tailscale via hotspot tÃ©lÃ©phone (pas de 4G direct sur Pico W). Reconnexion auto OK, keepalive 10 s. |
| 2 | Transmission vidÃ©o â†’ plateforme de commande | âœ… | MJPEG push tÃ©lÃ©phoneâ†’PC :9090 (~15 fps) + pull :8081. Onglet ðŸ“· dans l'app PC. |
| 3 | Analyse des donnÃ©es sur la plateforme | ðŸŸ¡ | TÃ©lÃ©mÃ©trie 50 ms, HUD pose/cap/batterie, Mapper (odomÃ©trie+gyro). Pas d'analyse avancÃ©e (stats, alertes, historique). |
| 4 | DÃ©placement fluide, prÃ©cision maximale | âœ… | Roues mecanum, correction de dÃ©rive (`rover_calib.json`), `go`/`turn` boucle fermÃ©e encodeurs+gyro, anti-patinage. |
| 5 | Interface graphique belle et ergonomique | ðŸŸ¡ | App PC tkinter thÃ¨me sombre (5 onglets), webapp GitHub Pages, Android. **Page Carte supprimÃ©e â€” Ã  recrÃ©er.** |
| 6 | Traitement vidÃ©o â†’ monde virtuel 3D (carte 3D) | âŒ | Non implÃ©mentÃ©. Scan ultrason 19 points existe (`scan`), mais pas de reconstruction 3D. |
| 7 | Moyens de contrÃ´le multiples (tÃ©lÃ©phone, PCâ€¦) | âœ… | PC (tkinter + CLI), webapp navigateur, Android (joysticks), BLE NUS, console USB. |
| 8 | App tÃ©lÃ©phone : tÃªte de robot minimaliste rÃ©active | âœ… | `FaceView.kt` : 6 Ã©tats (IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR), yeux qui suivent, clignement. |
| 9 | Suivi de personne via traitement vidÃ©o | âŒ | Non implÃ©mentÃ©. NÃ©cessite dÃ©tection (ex: YOLO/MobileNet sur tÃ©lÃ©phone ou PC). |
| 10 | DÃ©placement auto (exploration, retour base) | ðŸŸ¡ | `go`/`turn`/macros existent. Pas d'exploration autonome intelligente ni de Â« retour Ã  la base Â» GPS. |
| 11 | ArrÃªt d'urgence via capteur ultrason | âœ… | Anti-collision SRF05 < 25 cm â†’ `err obstacle` bloque `move`. BOOTSEL > 2 s = e-stop. |
| 12 | **Radar ultrason Â« radar-like Â» + alerte sonore Â« ronronnement Â»** | ðŸŸ¡ | Balayage servo `scan` 19 points existe (firmware), mais pas d'affichage radar ni d'alerte sonore. Buzzer absent du hardware. |
| 13 | **Visualisation 3D temps rÃ©el + jumeau numÃ©rique** â­ **OBJECTIF PRINCIPAL** | âŒ | Supersede #6. Reconstruction 3D live de l'environnement + reprÃ©sentation 3D temps rÃ©el du rover (jumeau numÃ©rique) dans l'interface. |
| 14 | Commande vocale (micro du tÃ©lÃ©phone) | âŒ | Reconnaissance vocale Android â†’ commande texte vers le rover ("avance", "stop", "scan"â€¦). |
| 15 | Ã‰vitement d'obstacle avancÃ© | ðŸŸ¡ | Anti-collision SRF05 < 25 cm existe (rÃ©actif). Ã€ rendre prÃ©dictif : radar continu + vidÃ©o + multi-capteurs. |
| 16 | Manette Bluetooth (PS4/Xbox) | âŒ | ContrÃ´le prÃ©cis au stick analogique depuis le PC (pygame/hidapi). |
| 17 | **Multirover via BLE** (roverâ†”rover Ã©change de donnÃ©es) | âŒ | Le rover doit recevoir ET envoyer des donnÃ©es Ã  d'autres rovers (positions, carte, alertes) en BLE mesh. |
| 18 | Geste de la main (commande par gestes) | âŒ | MediaPipe sur tÃ©lÃ©phone : la main pilote le rover (haut/bas/stop/scan). |
| 19 | Mode tour de garde / patrouille | âŒ | Circuit dÃ©fini en boucle + scan Ã  chaque arrÃªt + alerte si mouvement dÃ©tectÃ©. |

---

## 2. Phases de dÃ©veloppement

### ðŸ”µ Phase 1 â€” Fondations & FiabilitÃ© (Sprint 1-2)
**Objectif : fiabiliser ce qui existe avant d'ajouter du nouveau.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 1.1 Vraie connexion 4G Â« infinie Â» : Ã©valuer module 4G (SIM7600/A7670) sur Pico W, ou fiabiliser relais Tailscale/frp avec reconnexion agresive + file d'attente de commandes | #1 | Rapport comparatif + PoC | Aucune |
| 1.2 Remettre `bat_crit_v=6.4` + `conf save` (protection batterie 2S) | #11 | Config flash sÃ©curisÃ©e | Aucune |
| 1.3 Changer le token par dÃ©faut (`settoken`) | #1 | Token prod en flash | Aucune |
| 1.4 Corriger N1 : garde `cyw43_up` sur les 3 sites `cyw43_arch_poll()` | #1 | Patch firmware + tests host | Aucune |
| 1.5 Tests de robustesse rÃ©seau : perte WiFi, reconnexion, CGNAT | #1 | Suite de tests automatisÃ©s | 1.1 |

**ðŸŽ¯ CritÃ¨re de sortie Phase 1** : rover joignable H24 depuis n'importe oÃ¹ sans intervention manuelle, batterie protÃ©gÃ©e.

---

### ðŸŸ¢ Phase 2 â€” ExpÃ©rience utilisateur (Sprint 3-4)
**Objectif : rendre l'interface complÃ¨te et agrÃ©able.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 2.1 RecrÃ©er la **page Carte 2D** dans l'app PC (radar polar depuis `scan` + pose Mapper) | #5, #6 | Onglet ðŸ—ºï¸ dans `rover_app.py` | Phase 1 |
| 2.2 AmÃ©liorer l'app Android : ajouter onglet carte + rÃ©glages avancÃ©s | #5, #7 | Nouvel onglet Android | 2.1 |
| 2.3 Webapp : ajouter mini-carte + historique de session | #5 | `index.html` v2 | 2.1 |
| 2.4 Analyse des donnÃ©es : dashboard avec graphiques temps rÃ©el (vitesse, batterie, RSSI, tilt) + export CSV | #3 | Onglet ðŸ“Š dans l'app PC | Aucune |
| 2.5 Affiner le visage robot : plus d'Ã©tats (sleep, scan, macro en cours), sons optionnels | #8 | `FaceView.kt` v2 | Aucune |
| 2.6 Module **autonomie** : estimation du temps restant batterie (ETA = Ã©nergie restante 2S / conso moyenne glissante depuis `tl vbat`) affichÃ©e cockpit PC + mobile + webapp, avec alerte proactive Â« retour base conseillÃ© Â» (dÃ©tail dans `SCHEMA_INTERFACE.md` Â§3.1b, module RADAR associÃ© en 2.1) | #3, #11 | Widget ETA autonomie dans l'UI (jauge + pastille + seuils `bat_warn_v`/`bat_crit_v`) | 2.4 |
| 2.6 **Radar-like UI** : affichage polar temps rÃ©el du balayage `scan` (0â€“180Â°, points `pt <angle> <cm>`) faÃ§on sonar/radar, avec traÃ®nÃ©e (afterglow), dans l'app PC + mobile | #12, #5 | Widget radar canvas dans l'app PC + Android | 2.1 |
| 2.7 **Buzzer Â« ronronnement Â»** : ajouter un buzzer piezo sur GPIO libre (ex: GP18), frÃ©quence/intensitÃ© proportionnelle Ã  la distance obstacle (ex: 1 kHz loin â†’ 4 kHz + continu Ã  < 25 cm), pilotÃ© par le firmware (`sensors.c`/`alerts.c`) | #12, #11 | Buzzer cÃ¢blÃ© + commande firmware `buzz <freq> <ms>` + son auto en conduite | Aucune |
| 2.8 **Manette Bluetooth** (PS4/Xbox) : sticks analogiques â†’ vx/vy/w, gÃ¢chette = vitesse, bouton = STOP. Driver `pygame`/`hidapi` cÃ´tÃ© PC | #16, #4 | Module `app/gamepad.py` + testÃ© avec manette rÃ©elle | Aucune |
| 2.9 **Commande vocale** : micro du tÃ©lÃ©phone Android (SpeechRecognizer hors-ligne si possible) â†’ intent â†’ commande texte TCP (`avance`=`move 50 0 0`, `stop`, `scan`â€¦) + retour TTS optionnel | #14 | Service Android `VoiceCommand.kt` + mapping commandes | Aucune |

**ðŸŽ¯ CritÃ¨re de sortie Phase 2** : l'opÃ©rateur a toutes les infos nÃ©cessaires visibles en un coup d'Å“il, sur PC comme sur tÃ©lÃ©phone.

---

### ðŸŸ  Phase 3 â€” Intelligence embarquÃ©e (Sprint 5-7)
**Objectif : le rover devient autonome.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 3.1 **Carte 3D / monde virtuel** : SLAM lÃ©ger depuis la camÃ©ra (tÃ©lÃ©phone) ou lidar 2D â†’ reconstruction 3D (ex: point cloud ou voxels) affichÃ©e dans l'app PC | #6 | Module Python (Open3D / viser) + onglet 3D | 2.1, vidÃ©o stable |
| 3.2 **Suivi de personne** : dÃ©tection + tracking (YOLOv8-nano ou MobileNet-SSD) tournant sur le tÃ©lÃ©phone Android, coordonnÃ©es envoyÃ©es au rover pour orienter la tourelle/camÃ©ra | #9 | Service Android + commande firmware `track <x,y>` | VidÃ©o OK |
| 3.3 **Exploration autonome** : algorithme de couverture (ex: boustrophedon) utilisant la carte 2D/3D, Ã©vitement d'obstacles ultrason | #10 | Commande firmware `explore` + UI | 2.1, 3.1 |
| 3.4 **Retour Ã  la base** : mÃ©moriser la pose de dÃ©part, `return_home` = navigation vers ce point avec Ã©vitement | #10 | Commande firmware `home` | 3.3, Mapper fiable |
| 3.5 Modes auto dans l'UI : boutons Exploration / Retour base / Suivi personne / Manuel | #10, #9 | SegmentedControl dans app PC + Android | 3.2-3.4 |
| 3.6 **Radar embarquÃ© dans l'Ã©vitement autonome** : le balayage `scan` continu alimente la carte 2D en temps rÃ©el pendant l'exploration (obstacles dynamiques), le buzzer Â« ronronne Â» quand un obstacle approche en mode auto | #12, #10 | Firmware : scan continu + `alerts.c` pilote le buzzer selon distance | 2.6, 2.7 |
| 3.7 â­ **Jumeau numÃ©rique 3D temps rÃ©el** (OBJECTIF PRINCIPAL) : reconstruction 3D live (point cloud/voxels depuis camÃ©ra tÃ©lÃ©phone ou lidar) + modÃ¨le 3D du rover animÃ© en temps rÃ©el dans l'interface (Three.js dans l'app/web) | #13 | Module Python (Open3D/viser) + viewer Three.js intÃ©grÃ© | 2.1, vidÃ©o stable |
| 3.8 **Ã‰vitement d'obstacle prÃ©dictif** : fusion radar ultrason + vision (dÃ©tection profondeur) + vitesse â†’ freinage anticipÃ©, pas juste rÃ©action Ã  25 cm | #15 | Algorithme de fusion capteurs + commande firmware `evite` | 2.6, 3.7 |
| 3.9 **Geste de la main** : MediaPipe Hands sur le tÃ©lÃ©phone, gestes reconnus (ðŸ‘† avance, âœ‹ stop, ðŸ‘‰ droite, ðŸ¤™ scan) â†’ commandes rover + le visage rÃ©agit | #18 | Service Android `HandGesture.kt` (MediaPipe) | VidÃ©o OK |
| 3.10 **Multirover BLE** : protocole roverâ†”rover sur BLE (positions, carte partagÃ©e, alertes) â€” le rover sait recevoir ET Ã©mettre ; flotte de N rovers visible dans l'UI | #17 | Firmware BLE mesh lÃ©ger + UI liste des rovers | BLE NUS existant |
| 3.11 **Mode patrouille / tour de garde** : circuit de waypoints en boucle, scan radar Ã  chaque arrÃªt, alerte mouvement (diffÃ©rence d'images vidÃ©o) â†’ notification opÃ©rateur | #19 | Commande firmware `patrol <waypoints>` + UI mission | 2.6, 3.3 |

**ðŸŽ¯ CritÃ¨re de sortie Phase 3** : le rover explore une piÃ¨ce seul, revient Ã  sa base, suit une personne, patrouille en boucle â€” le tout visualisÃ© en 3D temps rÃ©el (jumeau numÃ©rique).

---

### ðŸ”´ Phase 4 â€” Polish & DÃ©ploiement (Sprint 8+)
**Objectif : prÃªt pour la dÃ©mo / compÃ©tition.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 4.1 Application PC packagÃ©e (PyInstaller) + installeur | #5, #7 | `.exe` autonome | Toutes phases |
| 4.2 APK signÃ©e release sur le tÃ©lÃ©phone de dÃ©mo | #7, #8 | APK release | 2.2 |
| 4.3 Documentation utilisateur (vidÃ©o/tuto) | Tous | Guide utilisateur + vidÃ©o | Toutes phases |
| 4.4 SÃ©curitÃ© renforcÃ©e : OTA signÃ©e prod (clÃ© non-dev), TLS obligatoire, ACL Tailscale | #1 | ProcÃ©dure de dÃ©ploiement sÃ©curisÃ© | 1.2, 1.3 |
| 4.5 Batterie : jauge prÃ©cise + autonomie mesurÃ©e + charge auto | #11 | Rapport autonomie | Aucune |

---

## 3. Matrice de dÃ©pendances

```
Phase 1 (fondations)
    â”‚
    â–¼
Phase 2 (UI/carte 2D) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
    â”‚                               â”‚
    â–¼                               â–¼
Phase 3 (3D + autonomie + suivi) â—„â”€â”€â”˜ (nÃ©cessite carte 2D + vidÃ©o stable)
    â”‚
    â–¼
Phase 4 (packaging + dÃ©mo)
```

---

## 4. KPIs / jalons mesurables

| Jalon | MÃ©trique | Cible |
|---|---|---|
| DisponibilitÃ© 4G | Uptime connexion sans intervention | > 99% sur 1h |
| Latence commande | RTT PCâ†’rover (Tailscale direct) | < 50 ms |
| PrÃ©cision dÃ©placement | Erreur position aprÃ¨s `go 1m` + `turn 90Â°` | < 5 cm / < 3Â° |
| VidÃ©o | FPS reÃ§u sur PC + latence | > 10 fps, < 500 ms |
| Autonomie exploration | Surface couverte sans collision | > 10 mÂ² |
| Suivi personne | Distance de tracking stable | 1-3 m, < 10% perte de lock |
| ArrÃªt d'urgence | Distance d'arrÃªt devant obstacle | < 25 cm (seuil actuel) |
| Radar ultrason | FraÃ®cheur de la carte radar + portÃ©e balayage | scan 180Â° en < 3 s, portÃ©e 4 m (SRF05) |
| Buzzer ronronnement | FrÃ©quence selon distance | 1 kHz Ã  2 m â†’ 4 kHz continu < 25 cm |
| â­ Jumeau numÃ©rique 3D | Latence affichage + densitÃ© du nuage de points | < 500 ms, > 10 000 points live |
| Commande vocale | Taux de reconnaissance + latence commande | > 90 %, < 1 s voixâ†’commande |
| Manette Bluetooth | Latence stickâ†’moteurs | < 30 ms |
| Ã‰vitement prÃ©dictif | Distance d'arrÃªt anticipÃ© vs rÃ©actif | arrÃªt Ã  > 40 cm au lieu de 25 cm |
| Multirover BLE | Nombre de rovers dans la flotte + portÃ©e | â‰¥ 3 rovers, > 10 m |
| Gestes main | Taux de reconnaissance geste | > 85 % |
| Patrouille | Surface couverte par cycle + alertes | > 10 mÂ²/cycle, 0 fausse alerte/h |

---

## 5. Backlog technique (hors objectifs mais important)

- [ ] Corriger le bug N1 (`cyw43_arch_poll` sans garde)
- [ ] Remplacer clÃ© OTA dev par clÃ© prod
- [ ] Tests end-to-end automatisÃ©s (CI GitHub Actions sur le firmware)
- [ ] Suppression du dossier `reste/` des secrets avant tout partage
- [ ] Optimisation conso (powersave auto) pour missions longues

---

*DerniÃ¨re mise Ã  jour : roadmap initiale basÃ©e sur l'Ã©tat build 1415 (voir `GUIDE.md` Â§4).*
=======
# ðŸ—ºï¸ ROADMAP â€” Projet Astra-Rover

> Document de planification stratÃ©gique. Chaque objectif est mappÃ© Ã  l'Ã©tat actuel du code
> (build 1415, voir `GUIDE.md`), puis organisÃ© en phases avec prioritÃ©s, dÃ©pendances et livrables.
>
> **LÃ©gende Ã©tat** : âœ… Fait Â· ðŸŸ¡ Partiel Â· âŒ Ã€ faire

---

## 1. Vue d'ensemble des objectifs

| # | Objectif | Ã‰tat | Commentaire (build 1415) |
|---|---|---|---|
| 1 | Connexion Â« infinie Â» via 4G | ðŸŸ¡ | Tailscale via hotspot tÃ©lÃ©phone (pas de 4G direct sur Pico W). Reconnexion auto OK, keepalive 10 s. |
| 2 | Transmission vidÃ©o â†’ plateforme de commande | âœ… | MJPEG push tÃ©lÃ©phoneâ†’PC :9090 (~15 fps) + pull :8081. Onglet ðŸ“· dans l'app PC. |
| 3 | Analyse des donnÃ©es sur la plateforme | ðŸŸ¡ | TÃ©lÃ©mÃ©trie 50 ms, HUD pose/cap/batterie, Mapper (odomÃ©trie+gyro). Pas d'analyse avancÃ©e (stats, alertes, historique). |
| 4 | DÃ©placement fluide, prÃ©cision maximale | âœ… | Roues mecanum, correction de dÃ©rive (`rover_calib.json`), `go`/`turn` boucle fermÃ©e encodeurs+gyro, anti-patinage. |
| 5 | Interface graphique belle et ergonomique | ðŸŸ¡ | App PC tkinter thÃ¨me sombre (5 onglets), webapp GitHub Pages, Android. **Page Carte supprimÃ©e â€” Ã  recrÃ©er.** |
| 6 | Traitement vidÃ©o â†’ monde virtuel 3D (carte 3D) | âŒ | Non implÃ©mentÃ©. Scan ultrason 19 points existe (`scan`), mais pas de reconstruction 3D. |
| 7 | Moyens de contrÃ´le multiples (tÃ©lÃ©phone, PCâ€¦) | âœ… | PC (tkinter + CLI), webapp navigateur, Android (joysticks), BLE NUS, console USB. |
| 8 | App tÃ©lÃ©phone : tÃªte de robot minimaliste rÃ©active | âœ… | `FaceView.kt` : 6 Ã©tats (IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR), yeux qui suivent, clignement. |
| 9 | Suivi de personne via traitement vidÃ©o | âŒ | Non implÃ©mentÃ©. NÃ©cessite dÃ©tection (ex: YOLO/MobileNet sur tÃ©lÃ©phone ou PC). |
| 10 | DÃ©placement auto (exploration, retour base) | ðŸŸ¡ | `go`/`turn`/macros existent. Pas d'exploration autonome intelligente ni de Â« retour Ã  la base Â» GPS. |
| 11 | ArrÃªt d'urgence via capteur ultrason | âœ… | Anti-collision SRF05 < 25 cm â†’ `err obstacle` bloque `move`. BOOTSEL > 2 s = e-stop. |
| 12 | **Radar ultrason Â« radar-like Â» + alerte sonore Â« ronronnement Â»** | ðŸŸ¡ | Balayage servo `scan` 19 points existe (firmware), mais pas d'affichage radar ni d'alerte sonore. Buzzer absent du hardware. |
| 13 | **Visualisation 3D temps rÃ©el + jumeau numÃ©rique** â­ **OBJECTIF PRINCIPAL** | âŒ | Supersede #6. Reconstruction 3D live de l'environnement + reprÃ©sentation 3D temps rÃ©el du rover (jumeau numÃ©rique) dans l'interface. |
| 14 | Commande vocale (micro du tÃ©lÃ©phone) | âŒ | Reconnaissance vocale Android â†’ commande texte vers le rover ("avance", "stop", "scan"â€¦). |
| 15 | Ã‰vitement d'obstacle avancÃ© | ðŸŸ¡ | Anti-collision SRF05 < 25 cm existe (rÃ©actif). Ã€ rendre prÃ©dictif : radar continu + vidÃ©o + multi-capteurs. |
| 16 | Manette Bluetooth (PS4/Xbox) | âŒ | ContrÃ´le prÃ©cis au stick analogique depuis le PC (pygame/hidapi). |
| 17 | **Multirover via BLE** (roverâ†”rover Ã©change de donnÃ©es) | âŒ | Le rover doit recevoir ET envoyer des donnÃ©es Ã  d'autres rovers (positions, carte, alertes) en BLE mesh. |
| 18 | Geste de la main (commande par gestes) | âŒ | MediaPipe sur tÃ©lÃ©phone : la main pilote le rover (haut/bas/stop/scan). |
| 19 | Mode tour de garde / patrouille | âŒ | Circuit dÃ©fini en boucle + scan Ã  chaque arrÃªt + alerte si mouvement dÃ©tectÃ©. |

---

## 2. Phases de dÃ©veloppement

### ðŸ”µ Phase 1 â€” Fondations & FiabilitÃ© (Sprint 1-2)
**Objectif : fiabiliser ce qui existe avant d'ajouter du nouveau.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 1.1 Vraie connexion 4G Â« infinie Â» : Ã©valuer module 4G (SIM7600/A7670) sur Pico W, ou fiabiliser relais Tailscale/frp avec reconnexion agresive + file d'attente de commandes | #1 | Rapport comparatif + PoC | Aucune |
| 1.2 Remettre `bat_crit_v=6.4` + `conf save` (protection batterie 2S) | #11 | Config flash sÃ©curisÃ©e | Aucune |
| 1.3 Changer le token par dÃ©faut (`settoken`) | #1 | Token prod en flash | Aucune |
| 1.4 Corriger N1 : garde `cyw43_up` sur les 3 sites `cyw43_arch_poll()` | #1 | Patch firmware + tests host | Aucune |
| 1.5 Tests de robustesse rÃ©seau : perte WiFi, reconnexion, CGNAT | #1 | Suite de tests automatisÃ©s | 1.1 |

**ðŸŽ¯ CritÃ¨re de sortie Phase 1** : rover joignable H24 depuis n'importe oÃ¹ sans intervention manuelle, batterie protÃ©gÃ©e.

---

### ðŸŸ¢ Phase 2 â€” ExpÃ©rience utilisateur (Sprint 3-4)
**Objectif : rendre l'interface complÃ¨te et agrÃ©able.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 2.1 RecrÃ©er la **page Carte 2D** dans l'app PC (radar polar depuis `scan` + pose Mapper) | #5, #6 | Onglet ðŸ—ºï¸ dans `rover_app.py` | Phase 1 |
| 2.2 AmÃ©liorer l'app Android : ajouter onglet carte + rÃ©glages avancÃ©s | #5, #7 | Nouvel onglet Android | 2.1 |
| 2.3 Webapp : ajouter mini-carte + historique de session | #5 | `index.html` v2 | 2.1 |
| 2.4 Analyse des donnÃ©es : dashboard avec graphiques temps rÃ©el (vitesse, batterie, RSSI, tilt) + export CSV | #3 | Onglet ðŸ“Š dans l'app PC | Aucune |
| 2.5 Affiner le visage robot : plus d'Ã©tats (sleep, scan, macro en cours), sons optionnels | #8 | `FaceView.kt` v2 | Aucune |
| 2.6 Module **autonomie** : estimation du temps restant batterie (ETA = Ã©nergie restante 2S / conso moyenne glissante depuis `tl vbat`) affichÃ©e cockpit PC + mobile + webapp, avec alerte proactive Â« retour base conseillÃ© Â» (dÃ©tail dans `SCHEMA_INTERFACE.md` Â§3.1b, module RADAR associÃ© en 2.1) | #3, #11 | Widget ETA autonomie dans l'UI (jauge + pastille + seuils `bat_warn_v`/`bat_crit_v`) | 2.4 |
| 2.6 **Radar-like UI** : affichage polar temps rÃ©el du balayage `scan` (0â€“180Â°, points `pt <angle> <cm>`) faÃ§on sonar/radar, avec traÃ®nÃ©e (afterglow), dans l'app PC + mobile | #12, #5 | Widget radar canvas dans l'app PC + Android | 2.1 |
| 2.7 **Buzzer Â« ronronnement Â»** : ajouter un buzzer piezo sur GPIO libre (ex: GP18), frÃ©quence/intensitÃ© proportionnelle Ã  la distance obstacle (ex: 1 kHz loin â†’ 4 kHz + continu Ã  < 25 cm), pilotÃ© par le firmware (`sensors.c`/`alerts.c`) | #12, #11 | Buzzer cÃ¢blÃ© + commande firmware `buzz <freq> <ms>` + son auto en conduite | Aucune |
| 2.8 **Manette Bluetooth** (PS4/Xbox) : sticks analogiques â†’ vx/vy/w, gÃ¢chette = vitesse, bouton = STOP. Driver `pygame`/`hidapi` cÃ´tÃ© PC | #16, #4 | Module `app/gamepad.py` + testÃ© avec manette rÃ©elle | Aucune |
| 2.9 **Commande vocale** : micro du tÃ©lÃ©phone Android (SpeechRecognizer hors-ligne si possible) â†’ intent â†’ commande texte TCP (`avance`=`move 50 0 0`, `stop`, `scan`â€¦) + retour TTS optionnel | #14 | Service Android `VoiceCommand.kt` + mapping commandes | Aucune |

**ðŸŽ¯ CritÃ¨re de sortie Phase 2** : l'opÃ©rateur a toutes les infos nÃ©cessaires visibles en un coup d'Å“il, sur PC comme sur tÃ©lÃ©phone.

---

### ðŸŸ  Phase 3 â€” Intelligence embarquÃ©e (Sprint 5-7)
**Objectif : le rover devient autonome.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 3.1 **Carte 3D / monde virtuel** : SLAM lÃ©ger depuis la camÃ©ra (tÃ©lÃ©phone) ou lidar 2D â†’ reconstruction 3D (ex: point cloud ou voxels) affichÃ©e dans l'app PC | #6 | Module Python (Open3D / viser) + onglet 3D | 2.1, vidÃ©o stable |
| 3.2 **Suivi de personne** : dÃ©tection + tracking (YOLOv8-nano ou MobileNet-SSD) tournant sur le tÃ©lÃ©phone Android, coordonnÃ©es envoyÃ©es au rover pour orienter la tourelle/camÃ©ra | #9 | Service Android + commande firmware `track <x,y>` | VidÃ©o OK |
| 3.3 **Exploration autonome** : algorithme de couverture (ex: boustrophedon) utilisant la carte 2D/3D, Ã©vitement d'obstacles ultrason | #10 | Commande firmware `explore` + UI | 2.1, 3.1 |
| 3.4 **Retour Ã  la base** : mÃ©moriser la pose de dÃ©part, `return_home` = navigation vers ce point avec Ã©vitement | #10 | Commande firmware `home` | 3.3, Mapper fiable |
| 3.5 Modes auto dans l'UI : boutons Exploration / Retour base / Suivi personne / Manuel | #10, #9 | SegmentedControl dans app PC + Android | 3.2-3.4 |
| 3.6 **Radar embarquÃ© dans l'Ã©vitement autonome** : le balayage `scan` continu alimente la carte 2D en temps rÃ©el pendant l'exploration (obstacles dynamiques), le buzzer Â« ronronne Â» quand un obstacle approche en mode auto | #12, #10 | Firmware : scan continu + `alerts.c` pilote le buzzer selon distance | 2.6, 2.7 |
| 3.7 â­ **Jumeau numÃ©rique 3D temps rÃ©el** (OBJECTIF PRINCIPAL) : reconstruction 3D live (point cloud/voxels depuis camÃ©ra tÃ©lÃ©phone ou lidar) + modÃ¨le 3D du rover animÃ© en temps rÃ©el dans l'interface (Three.js dans l'app/web) | #13 | Module Python (Open3D/viser) + viewer Three.js intÃ©grÃ© | 2.1, vidÃ©o stable |
| 3.8 **Ã‰vitement d'obstacle prÃ©dictif** : fusion radar ultrason + vision (dÃ©tection profondeur) + vitesse â†’ freinage anticipÃ©, pas juste rÃ©action Ã  25 cm | #15 | Algorithme de fusion capteurs + commande firmware `evite` | 2.6, 3.7 |
| 3.9 **Geste de la main** : MediaPipe Hands sur le tÃ©lÃ©phone, gestes reconnus (ðŸ‘† avance, âœ‹ stop, ðŸ‘‰ droite, ðŸ¤™ scan) â†’ commandes rover + le visage rÃ©agit | #18 | Service Android `HandGesture.kt` (MediaPipe) | VidÃ©o OK |
| 3.10 **Multirover BLE** : protocole roverâ†”rover sur BLE (positions, carte partagÃ©e, alertes) â€” le rover sait recevoir ET Ã©mettre ; flotte de N rovers visible dans l'UI | #17 | Firmware BLE mesh lÃ©ger + UI liste des rovers | BLE NUS existant |
| 3.11 **Mode patrouille / tour de garde** : circuit de waypoints en boucle, scan radar Ã  chaque arrÃªt, alerte mouvement (diffÃ©rence d'images vidÃ©o) â†’ notification opÃ©rateur | #19 | Commande firmware `patrol <waypoints>` + UI mission | 2.6, 3.3 |

**ðŸŽ¯ CritÃ¨re de sortie Phase 3** : le rover explore une piÃ¨ce seul, revient Ã  sa base, suit une personne, patrouille en boucle â€” le tout visualisÃ© en 3D temps rÃ©el (jumeau numÃ©rique).

---

### ðŸ”´ Phase 4 â€” Polish & DÃ©ploiement (Sprint 8+)
**Objectif : prÃªt pour la dÃ©mo / compÃ©tition.**

| TÃ¢che | Obj. | Livrable | DÃ©pendance |
|---|---|---|---|
| 4.1 Application PC packagÃ©e (PyInstaller) + installeur | #5, #7 | `.exe` autonome | Toutes phases |
| 4.2 APK signÃ©e release sur le tÃ©lÃ©phone de dÃ©mo | #7, #8 | APK release | 2.2 |
| 4.3 Documentation utilisateur (vidÃ©o/tuto) | Tous | Guide utilisateur + vidÃ©o | Toutes phases |
| 4.4 SÃ©curitÃ© renforcÃ©e : OTA signÃ©e prod (clÃ© non-dev), TLS obligatoire, ACL Tailscale | #1 | ProcÃ©dure de dÃ©ploiement sÃ©curisÃ© | 1.2, 1.3 |
| 4.5 Batterie : jauge prÃ©cise + autonomie mesurÃ©e + charge auto | #11 | Rapport autonomie | Aucune |

---

## 3. Matrice de dÃ©pendances

```
Phase 1 (fondations)
    â”‚
    â–¼
Phase 2 (UI/carte 2D) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
    â”‚                               â”‚
    â–¼                               â–¼
Phase 3 (3D + autonomie + suivi) â—„â”€â”€â”˜ (nÃ©cessite carte 2D + vidÃ©o stable)
    â”‚
    â–¼
Phase 4 (packaging + dÃ©mo)
```

---

## 4. KPIs / jalons mesurables

| Jalon | MÃ©trique | Cible |
|---|---|---|
| DisponibilitÃ© 4G | Uptime connexion sans intervention | > 99% sur 1h |
| Latence commande | RTT PCâ†’rover (Tailscale direct) | < 50 ms |
| PrÃ©cision dÃ©placement | Erreur position aprÃ¨s `go 1m` + `turn 90Â°` | < 5 cm / < 3Â° |
| VidÃ©o | FPS reÃ§u sur PC + latence | > 10 fps, < 500 ms |
| Autonomie exploration | Surface couverte sans collision | > 10 mÂ² |
| Suivi personne | Distance de tracking stable | 1-3 m, < 10% perte de lock |
| ArrÃªt d'urgence | Distance d'arrÃªt devant obstacle | < 25 cm (seuil actuel) |
| Radar ultrason | FraÃ®cheur de la carte radar + portÃ©e balayage | scan 180Â° en < 3 s, portÃ©e 4 m (SRF05) |
| Buzzer ronronnement | FrÃ©quence selon distance | 1 kHz Ã  2 m â†’ 4 kHz continu < 25 cm |
| â­ Jumeau numÃ©rique 3D | Latence affichage + densitÃ© du nuage de points | < 500 ms, > 10 000 points live |
| Commande vocale | Taux de reconnaissance + latence commande | > 90 %, < 1 s voixâ†’commande |
| Manette Bluetooth | Latence stickâ†’moteurs | < 30 ms |
| Ã‰vitement prÃ©dictif | Distance d'arrÃªt anticipÃ© vs rÃ©actif | arrÃªt Ã  > 40 cm au lieu de 25 cm |
| Multirover BLE | Nombre de rovers dans la flotte + portÃ©e | â‰¥ 3 rovers, > 10 m |
| Gestes main | Taux de reconnaissance geste | > 85 % |
| Patrouille | Surface couverte par cycle + alertes | > 10 mÂ²/cycle, 0 fausse alerte/h |

---

## 5. Backlog technique (hors objectifs mais important)

- [ ] Corriger le bug N1 (`cyw43_arch_poll` sans garde)
- [ ] Remplacer clÃ© OTA dev par clÃ© prod
- [ ] Tests end-to-end automatisÃ©s (CI GitHub Actions sur le firmware)
- [ ] Suppression du dossier `reste/` des secrets avant tout partage
- [ ] Optimisation conso (powersave auto) pour missions longues

---

*DerniÃ¨re mise Ã  jour : roadmap initiale basÃ©e sur l'Ã©tat build 1415 (voir `GUIDE.md` Â§4).*
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
