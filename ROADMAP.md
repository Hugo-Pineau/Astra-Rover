# 🗺️ ROADMAP — Projet Astra-Rover

> Document de planification stratégique. Chaque objectif est mappé à l'état actuel du code
> (build 1415, voir `GUIDE.md`), puis organisé en phases avec priorités, dépendances et livrables.
>
> **Légende état** : ✅ Fait · 🟡 Partiel · ❌ À faire

---

## 1. Vue d'ensemble des objectifs

| # | Objectif | État | Commentaire (build 1415) |
|---|---|---|---|
| 1 | Connexion « infinie » via 4G | 🟡 | Tailscale via hotspot téléphone (pas de 4G direct sur Pico W). Reconnexion auto OK, keepalive 10 s. |
| 2 | Transmission vidéo → plateforme de commande | ✅ | MJPEG push téléphone→PC :9090 (~15 fps) + pull :8081. Onglet 📷 dans l'app PC. |
| 3 | Analyse des données sur la plateforme | 🟡 | Télémétrie 50 ms, HUD pose/cap/batterie, Mapper (odométrie+gyro). Pas d'analyse avancée (stats, alertes, historique). |
| 4 | Déplacement fluide, précision maximale | ✅ | Roues mecanum, correction de dérive (`rover_calib.json`), `go`/`turn` boucle fermée encodeurs+gyro, anti-patinage. |
| 5 | Interface graphique belle et ergonomique | 🟡 | App PC tkinter thème sombre (5 onglets), webapp GitHub Pages, Android. **Page Carte supprimée — à recréer.** |
| 6 | Traitement vidéo → monde virtuel 3D (carte 3D) | ❌ | Non implémenté. Scan ultrason 19 points existe (`scan`), mais pas de reconstruction 3D. |
| 7 | Moyens de contrôle multiples (téléphone, PC…) | ✅ | PC (tkinter + CLI), webapp navigateur, Android (joysticks), BLE NUS, console USB. |
| 8 | App téléphone : tête de robot minimaliste réactive | ✅ | `FaceView.kt` : 6 états (IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR), yeux qui suivent, clignement. |
| 9 | Suivi de personne via traitement vidéo | ❌ | Non implémenté. Nécessite détection (ex: YOLO/MobileNet sur téléphone ou PC). |
| 10 | Déplacement auto (exploration, retour base) | 🟡 | `go`/`turn`/macros existent. Pas d'exploration autonome intelligente ni de « retour à la base » GPS. |
| 11 | Arrêt d'urgence via capteur ultrason | ✅ | Anti-collision SRF05 < 25 cm → `err obstacle` bloque `move`. BOOTSEL > 2 s = e-stop. |
| 12 | **Radar ultrason « radar-like » + alerte sonore « ronronnement »** | 🟡 | Balayage servo `scan` 19 points existe (firmware), mais pas d'affichage radar ni d'alerte sonore. Buzzer absent du hardware. |
| 13 | **Visualisation 3D temps réel + jumeau numérique** ⭐ **OBJECTIF PRINCIPAL** | ❌ | Supersede #6. Reconstruction 3D live de l'environnement + représentation 3D temps réel du rover (jumeau numérique) dans l'interface. |
| 14 | Commande vocale (micro du téléphone) | ❌ | Reconnaissance vocale Android → commande texte vers le rover ("avance", "stop", "scan"…). |
| 15 | Évitement d'obstacle avancé | 🟡 | Anti-collision SRF05 < 25 cm existe (réactif). À rendre prédictif : radar continu + vidéo + multi-capteurs. |
| 16 | Manette Bluetooth (PS4/Xbox) | ❌ | Contrôle précis au stick analogique depuis le PC (pygame/hidapi). |
| 17 | **Multirover via BLE** (rover↔rover échange de données) | ❌ | Le rover doit recevoir ET envoyer des données à d'autres rovers (positions, carte, alertes) en BLE mesh. |
| 18 | Geste de la main (commande par gestes) | ❌ | MediaPipe sur téléphone : la main pilote le rover (haut/bas/stop/scan). |
| 19 | Mode tour de garde / patrouille | ❌ | Circuit défini en boucle + scan à chaque arrêt + alerte si mouvement détecté. |

---

## 2. Phases de développement

### 🔵 Phase 1 — Fondations & Fiabilité (Sprint 1-2)
**Objectif : fiabiliser ce qui existe avant d'ajouter du nouveau.**

| Tâche | Obj. | Livrable | Dépendance |
|---|---|---|---|
| 1.1 Vraie connexion 4G « infinie » : évaluer module 4G (SIM7600/A7670) sur Pico W, ou fiabiliser relais Tailscale/frp avec reconnexion agresive + file d'attente de commandes | #1 | Rapport comparatif + PoC | Aucune |
| 1.3 Changer le token par défaut (`settoken`) | #1 | Token prod en flash | Aucune |
| 1.4 Corriger N1 : garde `cyw43_up` sur les 3 sites `cyw43_arch_poll()` | #1 | Patch firmware + tests host | Aucune |
| 1.5 Tests de robustesse réseau : perte WiFi, reconnexion, CGNAT | #1 | Suite de tests automatisés | 1.1 |

**🎯 Critère de sortie Phase 1** : rover joignable H24 depuis n'importe où sans intervention manuelle.

> ⚠️ **DÉCISION ACTÉE (07/12/2026)** : **ne JAMAIS remettre de protection batterie** — `bat_crit_v` reste à **0** (lockout batterie désactivé, voir `firmware_c/src/cfgstore.c` et `config.h`). Ne pas rouvrir ce point. Conséquence acceptée : risque de décharge profonde de la 2S → **charger la batterie avant chaque session**.

---

### 🟢 Phase 2 — Expérience utilisateur (Sprint 3-4)
**Objectif : rendre l'interface complète et agréable.**

| Tâche | Obj. | Livrable | Dépendance |
|---|---|---|---|
| 2.1 Recréer la **page Carte 2D** dans l'app PC (radar polar depuis `scan` + pose Mapper) | #5, #6 | Onglet 🗺️ dans `rover_app.py` | Phase 1 |
| 2.2 Améliorer l'app Android : ajouter onglet carte + réglages avancés | #5, #7 | Nouvel onglet Android | 2.1 |
| 2.3 Webapp : ajouter mini-carte + historique de session | #5 | `index.html` v2 | 2.1 |
| 2.4 Analyse des données : dashboard avec graphiques temps réel (vitesse, batterie, RSSI, tilt) + export CSV | #3 | Onglet 📊 dans l'app PC | Aucune |
| 2.5 Affiner le visage robot : plus d'états (sleep, scan, macro en cours), sons optionnels | #8 | `FaceView.kt` v2 | Aucune |
| 2.6 Module **autonomie** : estimation du temps restant batterie (ETA = énergie restante 2S / conso moyenne glissante depuis `tl vbat`) affichée cockpit PC + mobile + webapp, avec alerte proactive « retour base conseillé » (détail dans `SCHEMA_INTERFACE.md` §3.1b, module RADAR associé en 2.1) | #3, #11 | Widget ETA autonomie dans l'UI (jauge + pastille + seuils `bat_warn_v`/`bat_crit_v`) | 2.4 |
| 2.6 **Radar-like UI** : affichage polar temps réel du balayage `scan` (0–180°, points `pt <angle> <cm>`) façon sonar/radar, avec traînée (afterglow), dans l'app PC + mobile | #12, #5 | Widget radar canvas dans l'app PC + Android | 2.1 |
| 2.7 **Buzzer « ronronnement »** : ajouter un buzzer piezo sur GPIO libre (ex: GP18), fréquence/intensité proportionnelle à la distance obstacle (ex: 1 kHz loin → 4 kHz + continu à < 25 cm), piloté par le firmware (`sensors.c`/`alerts.c`) | #12, #11 | Buzzer câblé + commande firmware `buzz <freq> <ms>` + son auto en conduite | Aucune |
| 2.8 **Manette Bluetooth** (PS4/Xbox) : sticks analogiques → vx/vy/w, gâchette = vitesse, bouton = STOP. Driver `pygame`/`hidapi` côté PC | #16, #4 | Module `app/gamepad.py` + testé avec manette réelle | Aucune |
| 2.9 **Commande vocale** : micro du téléphone Android (SpeechRecognizer hors-ligne si possible) → intent → commande texte TCP (`avance`=`move 50 0 0`, `stop`, `scan`…) + retour TTS optionnel | #14 | Service Android `VoiceCommand.kt` + mapping commandes | Aucune |

**🎯 Critère de sortie Phase 2** : l'opérateur a toutes les infos nécessaires visibles en un coup d'œil, sur PC comme sur téléphone.

---

### 🟠 Phase 3 — Intelligence embarquée (Sprint 5-7)
**Objectif : le rover devient autonome.**

| Tâche | Obj. | Livrable | Dépendance |
|---|---|---|---|
| 3.1 **Carte 3D / monde virtuel** : SLAM léger depuis la caméra (téléphone) ou lidar 2D → reconstruction 3D (ex: point cloud ou voxels) affichée dans l'app PC | #6 | Module Python (Open3D / viser) + onglet 3D | 2.1, vidéo stable |
| 3.2 **Suivi de personne** : détection + tracking (YOLOv8-nano ou MobileNet-SSD) tournant sur le téléphone Android, coordonnées envoyées au rover pour orienter la tourelle/caméra | #9 | Service Android + commande firmware `track <x,y>` | Vidéo OK |
| 3.3 **Exploration autonome** : algorithme de couverture (ex: boustrophedon) utilisant la carte 2D/3D, évitement d'obstacles ultrason | #10 | Commande firmware `explore` + UI | 2.1, 3.1 |
| 3.4 **Retour à la base** : mémoriser la pose de départ, `return_home` = navigation vers ce point avec évitement | #10 | Commande firmware `home` | 3.3, Mapper fiable |
| 3.5 Modes auto dans l'UI : boutons Exploration / Retour base / Suivi personne / Manuel | #10, #9 | SegmentedControl dans app PC + Android | 3.2-3.4 |
| 3.6 **Radar embarqué dans l'évitement autonome** : le balayage `scan` continu alimente la carte 2D en temps réel pendant l'exploration (obstacles dynamiques), le buzzer « ronronne » quand un obstacle approche en mode auto | #12, #10 | Firmware : scan continu + `alerts.c` pilote le buzzer selon distance | 2.6, 2.7 |
| 3.7 ⭐ **Jumeau numérique 3D temps réel** (OBJECTIF PRINCIPAL) : reconstruction 3D live (point cloud/voxels depuis caméra téléphone ou lidar) + modèle 3D du rover animé en temps réel dans l'interface (Three.js dans l'app/web) | #13 | Module Python (Open3D/viser) + viewer Three.js intégré | 2.1, vidéo stable |
| 3.8 **Évitement d'obstacle prédictif** : fusion radar ultrason + vision (détection profondeur) + vitesse → freinage anticipé, pas juste réaction à 25 cm | #15 | Algorithme de fusion capteurs + commande firmware `evite` | 2.6, 3.7 |
| 3.9 **Geste de la main** : MediaPipe Hands sur le téléphone, gestes reconnus (👆 avance, ✋ stop, 👉 droite, 🤙 scan) → commandes rover + le visage réagit | #18 | Service Android `HandGesture.kt` (MediaPipe) | Vidéo OK |
| 3.10 **Multirover BLE** : protocole rover↔rover sur BLE (positions, carte partagée, alertes) — le rover sait recevoir ET émettre ; flotte de N rovers visible dans l'UI | #17 | Firmware BLE mesh léger + UI liste des rovers | BLE NUS existant |
| 3.11 **Mode patrouille / tour de garde** : circuit de waypoints en boucle, scan radar à chaque arrêt, alerte mouvement (différence d'images vidéo) → notification opérateur | #19 | Commande firmware `patrol <waypoints>` + UI mission | 2.6, 3.3 |

**🎯 Critère de sortie Phase 3** : le rover explore une pièce seul, revient à sa base, suit une personne, patrouille en boucle — le tout visualisé en 3D temps réel (jumeau numérique).

---

### 🔴 Phase 4 — Polish & Déploiement (Sprint 8+)
**Objectif : prêt pour la démo / compétition.**

| Tâche | Obj. | Livrable | Dépendance |
|---|---|---|---|
| 4.1 Application PC packagée (PyInstaller) + installeur | #5, #7 | `.exe` autonome | Toutes phases |
| 4.2 APK signée release sur le téléphone de démo | #7, #8 | APK release | 2.2 |
| 4.3 Documentation utilisateur (vidéo/tuto) | Tous | Guide utilisateur + vidéo | Toutes phases |
| 4.4 Sécurité renforcée : OTA signée prod (clé non-dev), TLS obligatoire, ACL Tailscale | #1 | Procédure de déploiement sécurisé | 1.2, 1.3 |
| 4.5 Batterie : jauge précise + autonomie mesurée + charge auto | #11 | Rapport autonomie | Aucune |

---

## 3. Matrice de dépendances

```
Phase 1 (fondations)
    │
    ▼
Phase 2 (UI/carte 2D) ─────────────┐
    │                               │
    ▼                               ▼
Phase 3 (3D + autonomie + suivi) ◄──┘ (nécessite carte 2D + vidéo stable)
    │
    ▼
Phase 4 (packaging + démo)
```

---

## 4. KPIs / jalons mesurables

| Jalon | Métrique | Cible |
|---|---|---|
| Disponibilité 4G | Uptime connexion sans intervention | > 99% sur 1h |
| Latence commande | RTT PC→rover (Tailscale direct) | < 50 ms |
| Précision déplacement | Erreur position après `go 1m` + `turn 90°` | < 5 cm / < 3° |
| Vidéo | FPS reçu sur PC + latence | > 10 fps, < 500 ms |
| Autonomie exploration | Surface couverte sans collision | > 10 m² |
| Suivi personne | Distance de tracking stable | 1-3 m, < 10% perte de lock |
| Arrêt d'urgence | Distance d'arrêt devant obstacle | < 25 cm (seuil actuel) |
| Radar ultrason | Fraîcheur de la carte radar + portée balayage | scan 180° en < 3 s, portée 4 m (SRF05) |
| Buzzer ronronnement | Fréquence selon distance | 1 kHz à 2 m → 4 kHz continu < 25 cm |
| ⭐ Jumeau numérique 3D | Latence affichage + densité du nuage de points | < 500 ms, > 10 000 points live |
| Commande vocale | Taux de reconnaissance + latence commande | > 90 %, < 1 s voix→commande |
| Manette Bluetooth | Latence stick→moteurs | < 30 ms |
| Évitement prédictif | Distance d'arrêt anticipé vs réactif | arrêt à > 40 cm au lieu de 25 cm |
| Multirover BLE | Nombre de rovers dans la flotte + portée | ≥ 3 rovers, > 10 m |
| Gestes main | Taux de reconnaissance geste | > 85 % |
| Patrouille | Surface couverte par cycle + alertes | > 10 m²/cycle, 0 fausse alerte/h |

---

## 5. Backlog technique (hors objectifs mais important)

- [ ] Corriger le bug N1 (`cyw43_arch_poll` sans garde)
- [ ] Remplacer clé OTA dev par clé prod
- [ ] Tests end-to-end automatisés (CI GitHub Actions sur le firmware)
- [ ] Suppression du dossier `reste/` des secrets avant tout partage
- [ ] Optimisation conso (powersave auto) pour missions longues
- [x] ⚠️ **NE JAMAIS remettre de protection batterie** (`bat_crit_v=0`, désactivé volontairement le 07/12/2026 — ne pas rouvrir)

---

*Dernière mise à jour : roadmap initiale basée sur l'état build 1415 (voir `GUIDE.md` §4).*
