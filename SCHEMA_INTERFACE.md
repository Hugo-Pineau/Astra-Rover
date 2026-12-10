# 🛰️ SCHEMA_INTERFACE.md — Interface finale « Astra-Rover Command Deck »

> Conception from scratch (feuille blanche) de l'interface de commande du projet Astra-Rover.
> Couvre la roadmap Phases 1–4 + idées originales. Aucun code existant n'a été repris comme base.
> Maquette interactive associée : [`mockup_interface.html`](mockup_interface.html) (ouvrir dans un navigateur).
>
> Matériel cible : Raspberry Pi Pico W + roues mecanum + IMU MPU-6050 + ultrason SRF05 sur servo +
> caméra (téléphone embarqué, flux MJPEG push/pull). Canaux : TCP 4242 / TLS 4243 / HTTP 8080 / BLE NUS / USB CDC.
> Pilotable depuis **PC (desktop)**, **mobile (Android, aussi « tête du robot »)** et **web (navigateur)**.

---

## 0bis. 📌 Changements v3 — scan vidéo (audit massif pipeline caméra, 4 sous-sessions deepseek/glm)

Retours intégrés au schéma + à la maquette (`mockup_interface.html` = `webapp_v2.html`, octet-pour-octet identiques) :

| Recommandation du scan | Où dans ce schéma / la maquette |
|---|---|
| **HUD lien direct vs relais DERP** (depuis `CurAddr` Tailscale) + *last seen* du peer | Nouveau widget HUD **haut-droite du panneau FPV** (`#h-link` : `🔗 direct <addr>` / `🔗 relai DERP "par"` / `🔗 téléphone hors ligne`), rempli en live par le pont |
| **Seuil de watchdog adaptatif affiché** (4 s en direct / 10 s en relais) | Caption fixe sous le HUD (`#h-preset` : `preset auto · watchdog 4 s direct / 10 s relais`) |
| **Presets vidéo dynamiques** `full` 1280×720 q80 / `hd` 640×480 q75 / `sd` 320×240 q55 / `relaysd` 480×270 q… @ 8–12 fps, avec **auto-downgrade** si stall en DERP et **remontée après 30 s stables** | Preset actif affiché dans le panneau FPV (`#h-preset`) ; sélection par commande Dev/Test (`pull full\|hd\|sd\|relaysd`) et auto au lancement (direct → `full`, relais → `relaysd`/`relayhd`) |
| **Panneau FPV honnête** : NO SIGNAL seulement si vraiment aucune frame (204 + âge > 3 s) ; **fps compté au décodage** ; **âge de la dernière frame** affiché (`X-Frame-Age-Ms`) | HUD bas-gauche complété : `… · frame <âge> ms` (`#h-age`) ; pastille `● LIVE` / `○ NO SIGNAL` selon flux réel |
| **Mode `/stream.mjpg`** (multipart/x-mixed-replace servi par le PC, `<img src>` direct) en remplacement du polling `/frame.jpg` à 15 Hz → latence = 1 frame, zéro polling | Double mode dans PC-1 : **pull direct** (téléphone → navigateur) ou **push stream** (téléphone → PC :9090 → `/stream.mjpg`) ; pastille « push :9090 actif » vs « pull direct » dans le HUD |
| **Diagnostics exposés** : `/api/video_state` (PushReader vivant, seq, fps, âge de frame), `/api/log`, `/api/tailscale` **caché en arrière-plan** (réponse < 100 ms, jamais bloquant) | Onglet 🛠️ Dev/Test : pastilles d'état vidéo + lien + console de logs réels |
| **Console bornée à 120 lignes** (évite le ralentissement après des heures) | `pushLogText()` de la maquette coupe à 120 entrées |

> Corrections d'audit déjà actées côté code (hors périmètre de ce doc) : cache Tailscale non bloquant, ordre des candidats réseau (CurAddr direct d'abord, IPv6 entre crochets, IPs Tailscale, fallback LAN), failover multi-adresses + watchdog anti-stall, service foreground caméra Android (`CamService`, `foregroundServiceType=camera`), keepAlive + `tcpNoDelay` sur les sockets MJPEG, `?w=&h=&q=&fps=` réglables sur l'URL du flux, watchdog caméra (restart si 0 frame > 3 s), headers CORS + preflight OPTIONS sur :8081.

---

## 0. 📌 Changements v2 — intégration roadmap objectifs #12–#19

| Ajout (roadmap) | Où dans ce schéma |
|---|---|
| ⭐ **#13 Jumeau numérique 3D temps réel** (objectif principal, supersede #6) | Nouvel écran **PC-7 « 🥽 Jumeau 3D »** : viewer Three.js avec environnement reconstruit en live (nuage de points > 10 000 pts, latence < 500 ms) + **modèle 3D du rover animé** (position/orientation, tourelle, roues qui tournent) + bascule 2D/3D dans PC-2 |
| #14 **Commande vocale** (micro téléphone) | Bouton 🎙️ + affichage de la commande reconnue dans **M-5 (mobile)** et mode « Vocal » de PC-1 |
| #15 **Évitement d'obstacle prédictif** | **Trajectoire prévue + zone de freinage anticipée** dessinées sur la mini-carte/radar de PC-1, la carte PC-2 et le jumeau 3D (arrêt à > 40 cm au lieu de 25 cm, KPI) |
| #16 **Manette Bluetooth** (PS4/Xbox) | **Indicateur manette** (icône 🎮 + axes sticks live) dans PC-1 ; mode « Manette » du sélecteur (déjà prévu) |
| #17 **Multirover via BLE** | Nouvel écran **PC-8 « 👥 Flotte »** : liste des rovers voisins (nom, distance BLE, batterie, mission en cours), positions sur une carte flotte, alertes échangées rover↔rover |
| #18 **Geste de la main** (MediaPipe) | Nouvel onglet **M-5 « ✋ Gestes »** (mobile) : vue caméra + squelette de la main (21 landmarks) + geste reconnu affiché ; overlay aussi dispo en mode spectateur sur PC-1 |
| #19 **Patrouille / tour de garde** | Type de mission **Patrouille** dans l'éditeur PC-3 + tuile M-3 : circuit de waypoints en boucle, scan radar à chaque arrêt, **alerte mouvement** (différence d'images) → notification opérateur |
| #12 Radar « radar-like » + alerte sonore | Module RADAR déjà intégré en v1.1 (§3.1b) : balayage 180° avec traînée (afterglow), seuil 25 cm ; l'alerte sonore « ronronnement » buzzer est pilotée par le firmware (`alerts.c`, tâche 3.6) |

> **v3 — ajustements d'architecture (maquette)** : le **jumeau 3D (#13) est intégré à l'interface principale** — bascule 🎥 FPV / 🥽 3D dans le panneau central du cockpit PC-1 (PC-7 = plein écran) ; **Flotte (#17) et Gestes (#18) deviennent des sous-vues de l'onglet « 🚀 Missions »** (PC-3 / M-3) ; onglet **🛠️ Dev/Test caché** (déverrouillé par 5 clics sur le logo ou `d` × 3) : commandes brutes, ping ×10, simulations de panne (perte lien, obstacle, bat_crit).

---

## 1. 🎨 Philosophie de design — 5 principes directeurs

| # | Principe | Ce que ça veut dire concrètement |
|---|---|---|
| P1 | **« Safety glanceable »** (DJI / cockpit avion) | Le bouton **STOP** est toujours visible, toujours à la même place, assez grand pour un pouce ou un clic approximatif. Les états critiques (LOCKOUT, obstacle, batterie critique) sont lisibles en un coup d'œil : codes couleur + bandeau, jamais uniquement du texte. |
| P2 | **« Un écran = un job »** (Tesla OS) | Pas de modales qui cachent la vidéo. Navigation par onglets persistants : **Cockpit / Carte / Missions / Données / Robot / Réglages**. On ne change jamais de « pièce », on change d'écran. |
| P3 | **« La vidéo FPV est le héros »** | Sur PC, le flux caméra occupe le centre de l'écran en permanence ; toute la télémétrie (jauges, carte, console) flotte **autour** en panneaux, jamais à la place. HUD incrusté dans la vidéo (réticule, vitesse, distance obstacle). |
| P4 | **« Autonomie avec une laisse »** (NASA JPL / rovers martiens) | Les modes autonomes (exploration, retour base, suivi) affichent toujours ce que le rover « voit et décide » (carte, plan, prochaine action) + un bouton **« Reprendre en manuel »** instantané. L'opérateur n'est jamais aveugle. |
| P5 | **« Même langage sur toutes les surfaces »** | PC = cockpit de supervision complet ; Mobile = tête réactive + télécommande ; Web = accès rapide invité. Même vocabulaire, mêmes couleurs, mêmes gestes (STOP rouge en bas, jauges identiques), adaptés à la taille de l'écran. |

### 🎨 Design tokens (communs PC / Mobile / Web)

| Token | Valeur | Usage |
|---|---|---|
| Fond principal | `#0B0F14` (ardoise très sombre) | toutes les surfaces |
| Fond panneau | `#121822` + bordure `#1F2937` | cartes, panneaux |
| Accent / OK | `#4ADE80` (vert) | connecté, nominal, mode actif |
| Info | `#38BDF8` (bleu) | données neutres, liens, vidéo |
| Warning | `#FACC15` (ambre) | batterie < 6,8 V, RSSI faible, obstacle proche |
| Danger / STOP | `#F87171` (rouge) | lockout, e-stop, batterie critique, perte lien |
| Texte | `#E5E7EB` / secondaire `#9CA3AF` | — |
| Police données | monospace (chiffres stables, ex: `JetBrains Mono`, `Consolas`) | télémétrie, console |
| Police UI | sans-serif système (`Segoe UI`, `Roboto`, `SF Pro`) | titres, boutons |
| Rayon coins | 10 px panneaux, 999 px pilules/boutons | — |
| Grille | espacement 8 px, padding panneaux 12–16 px | — |

**Règles d'interaction globales**
- Toute action à risque (OTA, reboot, bootloader, effacer macros/blackbox) = **double confirmation** + champ à cocher « je comprends » (règle de sécurité projet §3).
- **Aucune consigne moteur n'est jamais rejouée automatiquement** après reconnexion (comportement volontaire du firmware) : l'UI affiche « Lien rétabli — reprise manuelle requise ».
- Raccourci universel **ESPACE = STOP** (PC), bouton STOP fixe (toutes surfaces), **BOOTSEL > 2 s = e-stop** côté rover (inchangé).
- Dead-man : l'UI envoie `stop` au relâché des touches/joystick, à la perte de focus de la fenêtre, et à la déconnexion.

---

## 2. 🧭 Architecture de navigation complète

### 2.1 PC — Desktop « Command Deck » (fenêtre plein écran, 6 écrans + écran de connexion)

```
┌─ Astra-Rover Command Deck ─────────────────────────────────────┐
│ [Connexion PC-0]  [🖥️ Cockpit PC-1] [🗺️ Carte PC-2] [🚀 Missions PC-3]│
│                  [📊 Données PC-4] [🤖 Robot PC-5] [⚙️ Réglages PC-6]│
│                  [🥽 3D plein écran PC-7] · 🛠️ Dev/Test (onglet caché)│
<<<<<<< Updated upstream
│  barre d'état : ● connecté <IP-ROVER-LOCAL> · RTT 23 ms · canal TCP 4242 · [STOP ■]
=======
│  barre d'état : ● connecté 10.194.178.52 · RTT 23 ms · canal TCP 4242 · [STOP ■]
>>>>>>> Stashed changes
└─────────────────────────────────────────────────────────────────┘
```

| Écran | Rôle |
|---|---|
| **PC-0 Connexion** | Profils (local / Tailscale / relais VPS frp), token, test de lien (RTT, gigue), preflight automatique, découverte `astra-rover.local` (mDNS), QR-code pour appairer le mobile. |
| **PC-1 Cockpit** | Conduite manuelle FPV + supervision temps réel (écran principal, voir §3.1). |
| **PC-2 Carte & Navigation** | Carte 2D (odométrie + scan) plein écran, radar polar, couche 3D, waypoints, base, géo-fence, traces. |
| **PC-3 Missions** | Bibliothèque de missions, éditeur de mission, supervision live d'une mission en cours, **replay** de mission. |
| **PC-4 Données & Télémétrie** | Graphiques temps réel (vitesse, conso, RSSI, tilt, température), historique de session, blackbox, export CSV. |
| **PC-5 Robot, Firmware & Système** | Visage du robot (aperçu + personnalisation), macros, OTA signée, config firmware (`set`/`get`), canaux actifs, console texte brute, logs. |
| **PC-6 Réglages** | Thème, raccourcis clavier, manette, commande vocale, unités, langue, profils sonores du visage, mode nuit, partage spectateur. |
| **PC-7 🥽 3D plein écran** | Version plein écran du jumeau 3D ; en utilisation normale le viewer 3D est **intégré au cockpit PC-1** (bascule 🎥 FPV / 🥽 3D dans le panneau central). **Objectif principal #13.** |
| **Sous-vue 👥 Flotte** (dans PC-3 Missions) | Multirover BLE (#17) : rovers voisins, carte flotte, alertes rover↔rover, prise de contrôle à distance. |
| **Sous-vue ✋ Gestes** (dans PC-3 Missions / M-3 mobile) | Overlay MediaPipe + vocal (#18/#14). |
| **🛠️ Dev/Test (caché)** | Onglet caché (5 clics sur le logo ou `d` × 3) : commandes brutes TCP, ping ×10, simulations de panne (perte lien, obstacle, bat_crit), infos build. |

### 2.2 Mobile — App Android (5 onglets, barre du bas)

```
┌──────────────────────────┐
│  🤖 Visage M-0           │  ← plein écran paysage, tête réactive
│  🎮 Conduite M-1         │  ← joysticks + mini vidéo + STOP
│  🗺️ Carte M-2            │  ← mini-carte + actions rapides
│  🚀 Missions M-3         │  ← 4 gros boutons : Explorer / Retour base / Suivre / Patrouiller
│  ⚙️ Réglages M-4         │  ← connexion (IP+token), push vidéo, réglages visage
│  ✋ Gestes/Vocal M-5      │  ← caméra + squelette main (MediaPipe) + 🎙️ vocal
└──────────────────────────┘
```

### 2.3 Web — Webapp navigateur (GitHub Pages, 3 vues, aucune installation)

```
Nav: [🎮 Pilotage W-1] [🗺️ Carte W-2] [📜 Historique W-3]
```

- **W-1 Pilotage** : joystick virtuel + STOP + slider vitesse + vidéo MJPEG + bandeau télémétrie (bat/RSSI/lockout) — accessible invité, token en `localStorage`.
- **W-2 Carte** : mini-carte 2D + pose + scan radar + bouton « Définir base ici ».
- **W-3 Historique** : historique de la session courante (commandes envoyées, alertes, durée) + lien « copier le lien spectateur ».
- **Non disponibles sur Web** (réservé PC natif) : OTA, flash, blackbox, macros flash, configuration WiFi — pour des raisons de sécurité.

### 2.4 Correspondance surfaces

| Capacité | PC | Mobile | Web |
|---|---|---|---|
| Conduite manuelle (clavier / joystick / manette) | ✅ | ✅ | ✅ |
| Vidéo FPV | ✅ héros | ✅ mini | ✅ |
| Carte 2D/3D, waypoints | ✅ | ✅ (2D) | ✅ (2D mini) |
| Missions autonome (explore/home/track/patrol) | ✅ création + supervision | ✅ lancement rapide | ✅ lancement rapide (boutons) |
| Données graphiques, export CSV, blackbox | ✅ | ❌ (résumé) | ❌ (session courante) |
| Macros, OTA, config firmware, console | ✅ | ⚠️ macros only | ❌ |
| Visage robot plein écran | ✅ aperçu | ✅ héros | ❌ |
| Commande vocale | ✅ | ✅ | ❌ |
| Manette (gamepad) | ✅ (+ indicateur axes) | ❌ | ❌ |
| Jumeau 3D / viewer Three.js | ✅ PC-7 | aperçu | 3D light | ✅ via flux SLAM |
| Flotte multirover BLE | ✅ PC-8 | liste compacte | lecture | ✅ BLE mesh |
| Gestes main / vocal | overlay spectateur | ✅ M-5 | ❌ | — |

---

## 3. 🖥️ Écrans détaillés — PC Desktop

### 3.1 PC-1 — COCKPIT (écran principal, conduite manuelle FPV)

Wireframe :

```
┌──────────────────────────────────────────────────────────────────────────┐
<<<<<<< Updated upstream
│ ● CONNECTÉ <IP-ROVER-LOCAL> · tailnet · RTT 23 ms · canal TCP 4242          │
=======
│ ● CONNECTÉ 10.194.178.52 · tailnet · RTT 23 ms · canal TCP 4242          │
>>>>>>> Stashed changes
│ ┌──────────┐ ┌──────────────────────────────────────┐ ┌───────────────┐  │
│ │ JAUGES   │ │                                      │ │ MINI-CARTE    │  │
│ │ ◉ Bat    │ │        FLUX VIDÉO FPV (MJPEG)       │ │  ┌─────────┐  │  │
│ │ 📶 RSSI  │ │   ┌──────────────────────────────┐   │ │  │rover ▲  │  │  │
│ │ ⏱ RTT    │ │   │  ✛ réticule   REC ● 15 fps      │   │ │  │  · · │  │  │
│ │ 🌡 Temp   │ │   │  v=0,42 m/s  dist=38 cm  cap 127°│   │ │  └─────────┘  │  │
│ │ 📐 Tilt   │ │   └──────────────────────────────┘   │ │  BASE ★       │  │
│ │ 🔋 conso  │ │                                      │ │               │  │
│ │ ⏳ ETA 1h24│ │  [ZQSD] hint clavier + manette     │ │ RADAR ◠      │  │
│ └──────────┘ └──────────────────────────────────────┘ │  ○25cm ·· 38cm│  │
│ ┌──────────────────────────────────────────────────────┐ │ CONSOLE       │  │
│ │ [Manuel ZQSD] [Manette] [Vocal]   vitesse ▓▓▓░ 28%  │ │ > tl …        │  │
│ │                                    [■ STOP ■]  ␣    │ │ > err obstacle│  │
│ └──────────────────────────────────────────────────────┘ │ > warn bat…   │  │
│                                                          └───────────────┘  │
└──────────────────────────────────────────────────────────────────────────┘
```

Widgets :

| # | Widget | Fonction | Donnée affichée | Source |
|---|---|---|---|---|
| 1 | Flux vidéo FPV (centre) | Pilotage immersif | MJPEG push `:9090` ou pull `:8081` | caméra téléphone |
| 2 | HUD incrusté sur vidéo | Infos de conduite sans quitter la vidéo | réticule, vitesse estimée, distance ultrason, cap, fps, REC | `telemetry` + `dist` + `odo` |
| 3 | Jauge batterie (anneau) | Surveiller l'autonomie | `bat` V + % estimé 2S (6,0–8,4 V) + conso W | `status`/`tl vbat` |
| 4 | Jauge RSSI | Qualité lien WiFi/4G | dBm + barre + type de lien (direct/DERP) | `status rssi` |
| 5 | Jauge RTT / latence | Sensibilité des commandes | ms + gigue | ping keepalive 10 s |
| 6 | Température | Santé du Pico W | °C | `status temp_c` |
| 7 | Jauge tilt (inclinomètre) | Détection renversement | ° + pictogramme | `status tilt` / IMU |
| 8 | Sélecteur de mode | Choisir le mode de pilotage | Manuel ZQSD / Manette / Vocal / Autonome | UI interne |
| 9 | Slider vitesse | Limiter la vitesse max | 15–40 % | `speed` |
| 10 | Mini-carte | Orientation spatiale | pose (x,y,cap) + base ★ + obstacles récents | `odo` + `scan` |
| 11 | Console événements | Voir ce que dit le rover | lignes `tl`, `warn`, `err`, horodatées | flux télémétrie + réponses |
| 12 | Bouton STOP géant + ESPACE | Arrêt d'urgence immédiat | envoie `stop` + coupe envoi `move` | `stop` |
| 13 | Bandeau LOCKOUT / obstacle | Alerte critique plein écran | « LOCKOUT — batterie critique » / « OBSTACLE < 25 cm » | `status lockout`, `err obstacle` |
| 14 | Indicateur dead-man | Voir que le rover nous écoute | point vert « live » qui pulse à chaque `pong` | keepalive |
| 15 | Indicateur canal actif | Savoir par quel canal on pilote | TCP / TLS / BLE / HTTP | config connexion |
| 16 | **Module RADAR** (panneau dédié entre mini-carte et console) | Visualiser l'environnement proche en polaire, connecté au capteur ultrason | balayage 180° du servo, 19 points `pt <angle> <cm>`, cercle seuil 25 cm, distance mini en gros | `scan` / `scan_start` (SRF05 + SG90) |
| 17 | **Module AUTONOMIE (ETA)** | Estimer le temps restant avant batterie vide | `ETA = énergie restante 2S / conso moyenne glissante` → « 1 h 24 min », barre %, code couleur (vert > 45 %, ambre > 25 %, rouge sinon) + alerte « retour base conseillé » | `tl vbat` + conso estimée (encodeurs/vitesse) |
| 18 | **Indicateur manette (#16)** | Voir la manette BT connectée et ses axes en live | icône 🎮 + nom (PS4/Xbox) + sticks LX/LY/RX + gâchette = vitesse | Gamepad API / `app/gamepad.py` → `move` |
| 19 | **Trajectoire prévue + zone de freinage (#15)** | Évitement d'obstacle prédictif visuel | sur mini-carte + radar : vecteur vitesse du rover + cône/zone de freinage anticipée (arrêt > 40 cm) | fusion `scan` continu + vision + vitesse → `evite` |

### 3.1b 🔌 Module RADAR (connecté à l'ultrason) et 🔋 Module AUTONOMIE

**Module RADAR** — panneau dédié du cockpit (colonne de droite, **entre la mini-carte et la console**) :
- Affichage **polaire 180°** (servo SG90 balaie le SRF05) : chaque point = `pt <angle> <cm>` reçu de `scan` (19 points) ou `scan_start` en continu.
- Anneaux de portée 25 / 50 / 100 / 200 cm ; l'anneau **25 cm est rouge** (seuil anti-collision firmware : `err obstacle` si < 25 cm).
- Balayage animé façon radar + **distance mini en lecture géante** + point le plus proche clignotant si < 40 cm.
- Boutons : `scan` (one-shot) / `scan_start` / `scan_stop` ; la dernière mesure alimente aussi le HUD vidéo (`dist=38 cm`).
- Sur mobile (M-2) et web (W-2) : version compacte du même radar sous la mini-carte.

**Module AUTONOMIE (ETA batterie)** — jauge dans le cockpit (colonne jauges + pastille dans la barre du haut) :
- Calcul : `énergie restante = (Vbat − 6,0 V) / (8,4 − 6,0 V) × capacité 2S` ; `ETA = énergie restante / conso moyenne glissante` (conso mesurée via `tl vbat` + vitesse/encodeurs, moyenne sur 60 s).
- Affichage : « ⏳ 1 h 24 min » + barre de pourcentage + couleur (vert/ambre/rouge) ; seuils d'alerte calés sur `bat_warn_v=6,8` / `bat_crit_v=6,4`.
- Alerte proactive (idée I4) : « ⚠ retour base conseillé dans ~X min » quand l'ETA descend sous la durée estimée de la mission en cours (visible aussi dans PC-3 Missions : « batterie prévue fin 7,1 V »).
- Mobile M-0 : ETA dans le bandeau d'état du visage ; Web W-1 : dans le bandeau télémétrie.

### 3.2 PC-2 — CARTE & NAVIGATION (2D plein écran + couche 3D)

```
┌────────────────────────────────────────────────────────────────┐
│ 🗺️ Carte   [2D | 3D | Scan brut]   échelle ▓░ 1 px = 5 cm      │
│ ┌──────────────────────────────────────┐ ┌────────────────────┐ │
│ │                                      │ │ Waypoints          │ │
│ │   grille SLAM/odométrie             │ │  ★ BASE (0,0)      │ │
│ │        ▲ rover (pose odo)           │ │  ① (1,2 m) ② (3,0) │ │
│ │   · · scan ultrason 19 pts (radar)  │ │  [＋ Ajouter]       │ │
│ │   ░ zone explorée (exploration)     │ │  🚧 géo-fence      │ │
│ │   ── trajectoire mission en cours   │ │                    │ │
│ │                                      │ │ [Définir base ici]│ │
│ │                                      │ │ [Tracer zone interdite]│ │
│ └──────────────────────────────────────┘ │ [Envoyer waypoints]│ │
│  couches: ☑ obstacles ☑ scan ☑ trace ☑  │ └────────────────────┘ │
│  [Centrer sur rover] [Exporter PNG/GeoJSON]                        │
└────────────────────────────────────────────────────────────────┘
```

Widgets : carte 2D canvas (pose `odo`, scan `pt <angle> <cm>` en radar polar autour du rover, grille occupancy SLAM léger Phase 3) · **vue 3D** (point cloud / voxels Phase 3.1, caméra orbitale) · panneau waypoints (clic carte = ajout, drag = déplacer, envoi au rover) · bouton « Définir base » (mémorise la pose courante pour `home`) · géo-fence (polygone interdit, le rover ralentit/contourne) · export PNG/GeoJSON · couches commutables · zoom/échelle · « centrer sur rover ».

### 3.3 PC-3 — MISSIONS (bibliothèque + éditeur + supervision + replay)

```
┌────────────────────────────────────────────────────────────────┐
│ 🚀 Missions   [Bibliothèque] [Éditeur] [En cours] [Replay]    │
│ ┌──────────────┐ ┌──────────────────────────┐ ┌─────────────┐  │
│ │ 📋 Bibliothèque││  MISSION EN COURS        │ │ Prochaine   │  │
│ │ • Exploration ││  EXPLORATION — Zone salon │ │ action      │  │
│ │ • Patrouille  ││  ▓▓▓▓▓▓░░░░ 62 %         │ │ « tourner   │  │
│ │ • Retour base ││  surface: 7,3 m² · durée │ │  à droite   │  │
│ │ • Suivi pers. ││  04:12 · obstacles: 0    │ │  90° »      │  │
│ │ • Waypoints   ││  batterie prévue fin:    │ │             │  │
│ │ [+ Nouvelle]  ││  7,1 V → ⚠ retour conseillé││ Carte live │  │
│ └──────────────┘│  [⏸ Pause] [▶ Reprendre]  │ │ mini + log  │  │
│                  │  [⌂ Retour base] [■ STOP] │ │             │  │
│                  │  [👁 Reprendre en manuel] │ └─────────────┘  │
│                  └──────────────────────────┘                  │
└────────────────────────────────────────────────────────────────┘
```

Widgets : bibliothèque de missions (prédéfinies + personnalisées, sauvegardées) · éditeur (type : exploration boustrophedon / **patrouille = tour de garde (#19) : waypoints en boucle, scan radar à chaque arrêt, alerte mouvement par différence d'images vidéo → notification opérateur** / suivi de personne / waypoints / retour base ; paramètres : vitesse, rayon de sécurité obstacle, durée max, zone, déclencheur horaire, nombre de tours) · panneau « en cours » (progression %, surface couverte, durée, obstacles évités, **estimation batterie restante**, prochaine action prévue lisible, log de décision) · boutons Pause / Reprendre / Retour base / **Reprendre en manuel** (takeover instantané, principe P4) / STOP · **replay** : rejouer une mission enregistrée (blackbox + odométrie + scan) sur la carte, avec timeline scrubber, vitesse de replay, vue 3D.

### 3.4 PC-4 — DONNÉES & TÉLÉMÉTRIE

Widgets : graphiques temps réel scrollants (vitesse 4 roues, vx/vy/w consigne, batterie V + conso, RSSI, RTT, température, tilt, distance ultrason) · plage temporelle (live / 1 min / session) · curseur de lecture sur l'historique · **export CSV** (comme `client_pc.py --csv`) · **blackbox** (liste des enregistrements flash, `log dump`, lecture, effacement avec double confirmation) · statistiques de session (distance parcourue, vitesse max/moyenne, événements obstacle, uptime) · alertes reçues (`warn bat_low`, `warn tilt`, `warn stall`).

### 3.5 PC-5 — ROBOT, FIRMWARE & SYSTÈME

```
┌────────────────────────────────────────────────────────────────┐
│ 🤖 Robot   [Visage] [Macros] [Firmware OTA] [Canaux] [Console] │
│ ┌─────────┐ ┌──────────────────────────────────────────────┐  │
│ │ aperçu  │ │  Onglet actif selon sous-menu :              │  │
│ │ visage  │ │  • Visage : aperçu FaceView + thèmes + états │  │
│ │ (mini)  │ │  • Macros : liste, rec/play, save/load flash │  │
│ │ état:   │ │  • OTA : build courant (diag), envoyer UF2   │  │
│ │ HAPPY 😊│ │    signé (flashs), barre progression,       │  │
│ └─────────┘ │    double confirmation + avertissement bat   │  │
│             │  • Canaux : TCP/TLS/BLE/HTTP/USB actifs, clients│  │
│             │  • Console : terminal texte brut (auth, commandes)│ │
│             │  • Config : set/get, conf save, wifi list, token │  │
│             └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────────────────┘
```

### 3.6 PC-0 — CONNEXION & PREFLIGHT

<<<<<<< Updated upstream
Profils de connexion (local `<IP-ROVER-LOCAL>`, tailnet `100.x`, relais VPS frp) éditables + test « Tester le lien » (`relay_check` : auth + RTT + gigue + verdict) · champ token (masqué, env `ROVER_TOKEN` possible) · découverte mDNS `astra-rover.local` · **preflight automatique** avant conduite : batterie > 6,8 V, lockout=0, vidéo OK, ultrason OK, WiFi RSSI > -70, OTA slot OK (`diag`) → checklist verte ou bloque le départ avec les points rouges · QR code à scanner depuis le mobile pour appairer (IP + token) · historique des connexions.
=======
Profils de connexion (local `10.194.178.52`, tailnet `100.x`, relais VPS frp) éditables + test « Tester le lien » (`relay_check` : auth + RTT + gigue + verdict) · champ token (masqué, env `ROVER_TOKEN` possible) · découverte mDNS `astra-rover.local` · **preflight automatique** avant conduite : batterie > 6,8 V, lockout=0, vidéo OK, ultrason OK, WiFi RSSI > -70, OTA slot OK (`diag`) → checklist verte ou bloque le départ avec les points rouges · QR code à scanner depuis le mobile pour appairer (IP + token) · historique des connexions.
>>>>>>> Stashed changes

### 3.7 PC-6 — RÉGLAGES

Thème (sombre/clair/haute visibilité) · raccourcis clavier personnalisables (ZQSD, Q/E, ESPACE, macros) · calibration manette (axes, deadzone, courbes) · commande vocale (liste des commandes reconnues, micro, test) · unités (m/cm, °, km/h) · langue FR/EN · mode nuit automatique · profil sonore du visage (sons on/off) · lien spectateur (partage read-only) · à propos / version app + firmware.

---

### 3.7 PC-1 / PC-7 — 🥽 JUMEAU 3D INTÉGRÉ AU COCKPIT + plein écran (⭐ objectif principal #13, supersede #6)

> Le viewer 3D vit **dans le panneau central du cockpit PC-1** : bascule 🎥 FPV / 🥽 3D (le HUD vidéo laisse place à un HUD 3D : pose, roues, tourelle, nuage de points, latence). Bouton caméra pour cycler Orbite / FPV / Dessus. PC-7 = la même scène en plein écran.

Wireframe :

```
┌────────────────────────────────────────────────────────────────┐
│ 🥽 Jumeau 3D   [Live | Replay]   caméra: [🌐 Orbite|🎥 FPV|⬆️ Dessus]│
│ ┌────────────────────────────────┐ ┌────────────────────────┐   │
│ │                                │ │ nuage live : 12 480 pts│   │
│ │   SCÈNE 3D (Three.js)          │ │ latence : 180 ms ✅    │   │
│ │   · nuage de points/voxels     │ │ (< 500 ms, KPI #13)    │   │
│ │     environnement reconstruit  │ │ rover : x,y,cap        │   │
│ │   · rover 3D animé : pose odo  │ │ roues c0..c3 (qui     │   │
│ │     + IMU, tourelle orientée,  │ │ tournent), tourelle    │   │
│ │     4 roues qui tournent       │ │ batterie, état mission │   │
│ │   · base ★, waypoints, traj.   │ │ [Exporter frame GLB]   │   │
│ │   · zone de freinage (#15)     │ │ [Plein écran]          │   │
│ └────────────────────────────────┘ └────────────────────────┘   │
│ glisser = orbite · molette = zoom · [Centrer sur le rover]      │
└────────────────────────────────────────────────────────────────┘
```

Widgets : viewer **Three.js** (point cloud/voxels live depuis caméra téléphone ou lidar 2D — module Open3D/viser, tâche 3.7) · **modèle 3D du rover animé** : position/orientation depuis `odo` + IMU, tourelle selon `track`, roues selon vitesses encodeurs `tl c0..c3` · couches commutables (environnement, base ★, waypoints, trajectoire de mission, zone de freinage prédictive #15) · caméras Orbite / FPV (1ʳᵉ personne derrière le rover) / Dessus · mode **Live / Replay** (rejoue une mission depuis la blackbox en 3D, idée I3) · export de frame (GLB/PNG) · panneau stats (nb points, latence d'affichage, FPS du viewer).

### 3.8 Sous-vue « 👥 Flotte » de l'onglet Missions (PC-3 / M-3) — multirover BLE (#17)

```
┌────────────────────────────────────────────────────────────────┐
│ 👥 Flotte — 3 rovers détectés en BLE        [🔄 Actualiser scan] │
│ ┌──────────────┐ ┌──────────────┐ ┌──────────────┐ ┌──────────┐ │
│ │ 🤖 ASTRA-1   │ │ 🤖 ASTRA-2   │ │ 🤖 ASTRA-3   │ │ 🗺️ Carte │ │
│ │ 📶 12 m      │ │ 📶 8 m       │ │ 📶 25 m      │ │ flotte   │ │
│ │ 🔋 7,62 V    │ │ 🔋 6,92 V ⚠  │ │ 🔋 7,95 V    │ │ 3 rovers │ │
│ │ 🛡️ patrouille│ │ ■ STOP       │ │ 🧭 exploration│ │ + base ★ │ │
│ │ [Contrôler]  │ │ [Contrôler]  │ │ [Contrôler]  │ │          │ │
│ └──────────────┘ └──────────────┘ └──────────────┘ └──────────┘ │
│ alertes reçues : ASTRA-2 « warn bat_low » · ASTRA-3 « evt mouvement »│
│ [📤 Diffuser ma carte à la flotte] [🚨 Diffuser une alerte]        │
└────────────────────────────────────────────────────────────────┘
```

Widgets : liste des rovers voisins détectés en BLE (nom, distance via RSSI BLE, batterie, état/mission en cours, dernière position reçue) · carte flotte (positions de tous les rovers + base ★, carte partagée) · **échange rover↔rover** : positions, carte, alertes (protocole BLE mesh léger, tâche 3.10 — le rover émet ET reçoit) · alertes reçues avec horodatage · actions : diffuser sa carte, diffuser une alerte, **prendre le contrôle d'un rover** (ouvre un cockpit PC-1 connecté à ce rover) · KPI : ≥ 3 rovers, portée > 10 m.

### 3.9 🛠️ DEV/TEST — onglet caché (PC uniquement)

Bouton d'accès **caché** : 5 clics sur le logo (ou touche `d` × 3) dans la barre de titre → l'onglet « 🛠️ Dev/Test » apparaît. Contenu : console de **commandes brutes** (champ texte + boutons rapides `ping`/`status`/`scan`/`dist`/`bat`/`telemetry 1`/`stop` + réponses), **ping ×10** (moy/min/max RTT), **simulations de panne** (perte de lien 5 s avec reconnexion, obstacle à 18 cm → `err obstacle`, batterie critique 6,35 V → `warn bat_crit` + LOCKOUT, remise à nominal), infos build (firmware, canaux, version Three.js). Jamais exposé sur mobile/web.

---

## 4. 📱 Écrans détaillés — Mobile (Android)

### 4.1 M-0 — VISAGE (tête du robot, plein écran paysage)

```
┌──────────────────────────────┐
│  ┌─────┐        ┌─────┐      │
│  │ ● ● │  ← yeux│qui suivent│ │  état : MOVING   🚗
│  │  ●● │  le joystick +     │  🔋 7,6 V  📶 -52   │
│  └─────┘  clignement       │  [😊 Heureux] [😴 Veille]
│     ◡  ← bouche selon état  │  thème: [Néon] [Rétro] [Minimal]
│  (IDLE/HAPPY/MOVING/OBSTACLE/│  [🔊 sons ON]       │
│   LOWBAT/ERROR/SLEEP/SCAN)   │  [PUSH vidéo ▶]     │
└──────────────────────────────┘
```

Widgets : `FaceView` géant (yeux qui suivent le joystick de conduite, clignement aléatoire, bouche animée par état — Phase 2.5 ajoute SLEEP/SCAN/MACRO) · bandeau d'état (état courant + batterie + RSSI) · boutons rapides : état manuel, thème du visage, sons, **PUSH vidéo vers PC** · le visage réagit aussi aux alertes rover (OBSTACLE si `err obstacle`, LOWBAT si `warn bat_low`, ERROR si perte lien).

### 4.2 M-1 — CONDUITE

Deux joysticks (gauche = vx/vy déplacement mecanum, droit = w rotation) envoyant `move` à 20 Hz + `stop` au relâché · mini fenêtre vidéo MJPEG · **STOP géant fixe** · slider vitesse 15–40 % · mode : Manuel / Autonome (boutons Exploration, Retour base, Suivre, Patrouiller en raccourci) · boussole cap.

### 4.3 M-2 — CARTE

Mini-carte 2D plein écran (pose, base ★, scan radar, trajectoire) · boutons : centrer, définir base, lancer mission depuis la carte (toucher une zone = « explorer ici »).

### 4.4 M-3 — MISSIONS RAPIDES

4 grandes tuiles : **🧭 Exploration** · **⌂ Retour base** · **👤 Suivi de personne** · **🛡️ Patrouille** + état de la mission en cours (progression, pause/reprendre, STOP). Un appui = confirmation puis lancement (principe P4 : supervision visible ensuite dans M-1/M-2).

### 4.5 M-4 — RÉGLAGES & CONNEXION

IP rover + token + profil (local/tailnet) + test connexion · PUSH vidéo (IP du PC :9090) · réglages visage (thèmes, sons, vitesse de clignement) · luminosité, mode nuit · à propos.

---

### 4.6 Sous-vue « ✋ Gestes » de l'onglet Missions mobile (M-3) — MediaPipe (#18) & 🎙️ VOCAL (#14)

- **Vue gestes** : caméra du téléphone en plein écran + **overlay MediaPipe Hands** : squelette de la main (21 landmarks) dessiné par-dessus la vidéo + **geste reconnu affiché en gros** (👆 AVANCE → `move 50 0 0`, ✋ STOP, 👉 DROITE, 🤙 SCAN) + bannière de la commande envoyée au rover. Le visage (M-0) réagit (état SCAN, HAPPY…).
- **Vocal** : bouton 🎙️ (SpeechRecognizer hors-ligne Android, tâche 2.9) → affichage de la **phrase reconnue** (« avance », « stop », « scan »…) → commande envoyée → feedback visuel + TTS optionnel. KPI : > 90 % de reconnaissance, < 1 s voix→commande.
- Sur PC : le même overlay gestes est disponible en mode spectateur sur la vidéo de PC-1.

---

## 5. 🌐 Écrans Web (navigateur)

- **W-1 Pilotage** : joystick unique (drag) → `/move` 20 Hz, STOP géant, slider vitesse `/speed`, vidéo MJPEG `<img>`, bandeau `/status.json` à 2 Hz (bat < 6,4 V en rouge, RSSI, LOCKOUT avec auto-stop visuel).
- **W-2 Carte** : mini-carte canvas (pose + scan via `scan`), « Définir base ici ».
- **W-3 Historique** : session courante (commandes, alertes, durée, distance) + bouton « Copier le lien spectateur » (URL read-only, sans token d'écriture).

---

## 6. 🔁 Flux utilisateur clés (step by step)

### F1 — Connexion & départ (PC)
1. Ouvrir Command Deck → PC-0 → choisir profil « tailnet » → token → **Tester le lien** (RTT/gigue OK).
2. Preflight auto : batterie, lockout, vidéo, ultrason, RSSI → checklist verte.
3. Bascule auto sur **PC-1 Cockpit** ; vidéo FPV démarre (push :9090 ou pull :8081).
4. Choisir mode « Manuel ZQSD », régler vitesse, conduire. ESPACE = STOP à tout moment.

### F2 — Lancer une mission d'exploration autonome
1. PC-2 Carte → tracer la zone à explorer (polygone) ou choisir « pièce entière ».
2. PC-3 Missions → Nouvelle mission → type **Exploration** → paramètres (vitesse 20 %, marge obstacle 30 cm, durée max 10 min).
3. **Lancer** → confirmation → le rover passe en mode autonome, PC-1 Cockpit affiche la carte live + « prochaine action : avancer 1,2 m ».
4. Supervision : progression %, surface couverte, alerte « retour base conseillé » si batterie prévue < 6,8 V.
5. **Reprendre en manuel** à tout moment (ZQSD) ou **STOP** ; fin de mission → bilan + **replay** disponible dans PC-3.

### F3 — Retour à la base
1. La base a été définie au départ (PC-2 « Définir base ici » ou pose au boot).
2. Depuis n'importe quel écran : bouton **⌂ Retour base** (PC-1 raccourci clavier, M-3 tuile, W-1 bouton) → confirmation.
3. Le rover navigue vers ★ avec évitement d'obstacles (scan ultrason) ; carte live montre le cap vers la base ; arrivée → « Base atteinte » + rover à l'arrêt.

### F4 — Suivi de personne
1. PC-1 ou M-3 : activer **👤 Suivi** → la détection (YOLOv8-nano sur le téléphone, Phase 3.2) envoie les coordonnées de la cible.
2. Le rover oriente la caméra/tourelle (`track <x,y>`) et maintient la distance 1–3 m.
3. Indicateur de lock (vert/rouge) + compteur de pertes ; « Perdre la cible 5 s » → rover s'arrête et scanne.

### F5 — Arrêt d'urgence / incident
- **Manuel** : ESPACE / STOP / BOOTSEL > 2 s côté rover.
- **Auto** : obstacle < 25 cm → `err obstacle` + arrêt ; batterie < 6,4 V → `warn bat_crit` + stop + lockout ; tilt > seuil → `warn tilt`.
- L'UI : bandeau rouge + visage ERROR + **clip incident auto** (30 s de vidéo + blackbox marquées, idée I8) + le rover reste verrouillé tant que lockout=1.

### F6 — Mise à jour firmware (OTA signée)
1. PC-5 → Firmware → vérifier `diag` (slot B libre, ota_code=0).
2. Choisir UF2 signé → avertissement batterie > 6,4 V obligatoire → **double confirmation** → `flashs <len> <sig>`.
3. Barre de progression (hash SHA-512 pass 1, puis écriture slot B, vérif CRC avant erase) → `reboot` (double confirmation) → reconnexion auto → PC-0 preflight re-vérifie.

### F7 — Macro
1. PC-5 → Macros → **● Rec** (nom) → conduire la séquence (`go 1`, `turn 90`, `scan`…) → **■ Stop rec**.
2. Tester avec **▶ Play** ; sauvegarder en flash (`macro save`) ; rejouer depuis PC-1 (raccourci clavier) ou M-3.

---

## 7. 🧩 Tableau récapitulatif — fonctionnalité → écran → plateforme

| Fonctionnalité (roadmap) | Écran PC | Mobile | Web | Source firmware |
|---|---|---|---|---|
| Connexion 4G / Tailscale / relais VPS, reconnexion auto (Ph.1) | PC-0 | M-4 | W-1 (config) | profils connexion + keepalive 10 s |
| Preflight automatique | PC-0 | M-4 | — | `status`, `diag`, `dist` |
| Vidéo FPV MJPEG push/pull (Ph.1) | PC-1 (héros), PC-3 (mini) | M-1 (mini), M-0 (push) | W-1 | :9090 push / :8081 pull |
| Conduite mecanum ZQSD / joystick / manette (Ph.1) | PC-1 | M-1 | W-1 | `move` 20 Hz + `stop` |
| Slider vitesse 15–40 % | PC-1 | M-1 | W-1 | `speed` |
| Arrêt d'urgence (ESPACE, STOP, BOOTSEL, dead-man) | PC-1 (partout via barre) | M-1, M-0 | W-1 | `stop`, e-stop HW |
| Anti-collision ultrason < 25 cm (Ph.1) | PC-1 (bandeau + HUD distance) | M-1 | W-1 | `err obstacle` |
| Télémétrie 50 ms (IMU, encodeurs, bat, temp) | PC-1 jauges, PC-4 graphes | M-0 bandeau | W-1 bandeau | `telemetry 1` |
| Jauge batterie + seuils warn/crit 2S (Ph.1, 4.5) | PC-1, PC-0 preflight | M-0, M-1 | W-1 | `status bat`, `warn bat_*` |
| RSSI / RTT / canal actif | PC-1, PC-0 | M-0, M-4 | W-1 | `status rssi` + ping |
| Odométrie + `go`/`turn` boucle fermée (Ph.1) | PC-2 (pose), PC-4 | M-2 | W-2 | `odo`, `go`, `turn` |
| Scan ultrason 19 points → radar polar (Ph.2) | PC-2, PC-1 mini-carte | M-2 | W-2 | `scan` → `pt` |
| **Module RADAR dédié** (entre console et carte, cockpit) | PC-1 panneau radar | M-2 (compact) | W-2 (compact) | `scan` / `scan_start`, seuil 25 cm |
| **Module AUTONOMIE** : ETA batterie (conso glissante) + alerte retour base | PC-1 jauge + pastille, PC-3 mission | M-0 bandeau, M-1 | W-1 bandeau | `tl vbat` + `bat_warn_v`/`bat_crit_v` |
| Carte 2D SLAM (Ph.2/3) | PC-2 | M-2 | W-2 | odo + scan |
| Carte / monde 3D (Ph.3.1) | PC-2 vue 3D, PC-3 replay 3D | — | — | SLAM caméra (à implémenter) |
| Exploration autonome (Ph.3.3) | PC-3, PC-2 | M-3, M-2 | W-1 (bouton) | `explore` (à implémenter) |
| Retour à la base (Ph.3.4) | PC-1 ⌂, PC-2 ★, PC-3 | M-3 | W-1 | `home` (à implémenter) |
| Suivi de personne (Ph.3.2) | PC-3, PC-1 (HUD lock) | M-3 | — | `track x y` (à implémenter) |
| Patrouille (idée, Ph.3) | PC-3 éditeur | M-3 | — | boucle waypoints (à implémenter) |
| Waypoints / géo-fence / définir base | PC-2 | M-2 | W-2 (base) | odo pose (à implémenter côté UI) |
| Modes auto segmentés (Manuel/Exploration/Retour/Suivi) (Ph.3.5) | PC-1 sélecteur + PC-3 | M-1/M-3 | W-1 | UI + commandes firmware |
| Macros rec/play/save (Ph.1) | PC-5, PC-1 (raccourcis) | M-3 | — | `rec`, `play`, `macro` |
| Blackbox + export CSV + graphes (Ph.2.4) | PC-4 | — | W-3 (session) | `log dump`, `telemetry` |
| OTA signée + rollback + bootloader (Ph.1/4) | PC-5 | — | — | `flashs`, `diag`, `bootloader` |
| Config firmware (token, wifi, seuils, powersave) (Ph.1) | PC-5 | M-4 (lecture) | — | `set/get`, `conf save`, `wifi`, `settoken` |
| Multi-canaux TCP/TLS/BLE/HTTP/USB (Ph.1) | PC-0, PC-5 (canaux actifs) | M-4 | W-1 (HTTP) | 4 canaux natifs |
| Visage robot réactif (Ph.2.5) | PC-5 aperçu | M-0 (héros) | — | états FaceView + `status` |
| Multi-contrôle PC/mobile/web simultané (Ph.1) | PC-0 (profils) | M-4 | W-1 | canaux parallèles |
| Commande vocale (idée I9) | PC-1, PC-6 | M-1 | — | reconnaissance locale → commandes texte |
| Manette (gamepad) (Ph.1) | PC-1, PC-6 | — | — | Gamepad API → `move` |
| Partage lien spectateur read-only (idée I10) | PC-6 | M-4 | W-3 | HTTP read-only |
| ⭐ Jumeau numérique 3D live + rover 3D animé (#13) | **PC-7** (bascule 3D aussi dans PC-2) | aperçu dans M-2 | W-2 (3D light) | SLAM caméra/lidar + `odo`/`tl`, viewer Three.js |
| Commande vocale micro téléphone (#14) | PC-1 (mode Vocal) | **M-5** bouton 🎙️ | — | SpeechRecognizer → commandes texte TCP |
| Évitement d'obstacle prédictif (#15) | PC-1 (mini-carte + radar), PC-2, PC-7 | M-2 | W-2 | fusion scan continu + vision + vitesse → `evite` |
| Manette Bluetooth PS4/Xbox (#16) | PC-1 (indicateur 🎮 + axes), PC-6 calibrage | — | — | Gamepad API → `move`, KPI < 30 ms stick→moteurs |
| Multirover BLE — flotte (#17) | **PC-8** | M-3 (liste compacte) | W-3 (lecture seule) | BLE mesh rover↔rover (émet + reçoit) |
| Geste de la main MediaPipe (#18) | PC-1 (overlay spectateur) | **M-5** (héros) | — | MediaPipe Hands → commandes rover |
| Patrouille / tour de garde (#19) | PC-3 (éditeur + supervision + alerte mouvement) | M-3 (tuile 🛡️) | W-1 (bouton) | `patrol <waypoints>` + diff d'images vidéo |

---

## 8. 💡 Idées originales à ajouter (10 propositions inédites)

| # | Idée | Description | Faisabilité matérielle |
|---|---|---|---|
| I1 | **🌙 Mode nuit automatique** | Selon l'heure ou un capteur de luminosité du PC/téléphone, bascule en thème « haute visibilité » (fond noir pur, STOP encore plus gros, jauges en couleurs vives) et baisse la luminosité de l'écran du téléphone-tête pour rouler de nuit. | 100 % logiciel (UI). |
| I2 | **🤖 Astra Copilot — assistant IA intégré** | Panneau latéral qui résume les alertes en langage clair (« Batterie à 6,5 V : branche le chargeur ou lance Retour base »), explique chaque `err …`, propose la prochaine action, et répond à des questions vocales/texte sur l'état du rover. | LLM léger embarqué ou API distante côté PC ; données = flux télémétrie. |
| I3 | **🎬 Replay 3D de mission** | Chaque mission enregistre blackbox + odométrie + scans ; on rejoue la mission dans la vue 3D avec une timeline (scrubber, vitesse ×0,5–×8), comme un « flight replay » de drone. Parfait pour la démo/compéition (Ph.4). | PC + données existantes (`log`, `odo`, `scan`). |
| I4 | **🔮 Alertes proactives prédictives** | « Retour base conseillé dans 3 min 40 s » (calcul conso moyenne vs capacité 2S), « Lien 4G dégradé, DERP actif : latence +120 ms », « Obstacle fréquent dans cette direction ». | Algorithme simple sur historique télémétrie (moyennes glissantes). |
| I5 | **🎨 Personnalisation du visage du robot** | Boutique de thèmes de visage (yeux, bouche, couleurs, animations), voix/sons custom, et **expressions déclenchées par événements** (ex: grand sourire quand la mission réussit, sourcil froncé en exploration). Le visage devient la « jauge émotionnelle » du rover. | `FaceView.kt` Phase 2.5, ressources embarquées dans l'APK. |
| I6 | **🎯 Stand d'entraînement « Précision 5 cm »** | Mini-jeu intégré : parcours chronométré (`go 1 m` + `turn 90°` ×4), score = erreur de position/angle (KPI roadmap < 5 cm / < 3°), classement local, calibration de dérive guidée étape par étape. Entraîne le pilote avant une démo. | Firmware existant (`go`/`turn`/`odo`), UI seule. |
| I7 | **🛡️ Patrouille intelligente avec points photo** | Mission patrouille : boucle de waypoints + à chaque point, le rover s'arrête, fait un `scan` + une photo (frame MJPEG sauvegardée), et signale toute anomalie (obstacle nouveau vs carte mémorisée). Mini « security robot ». | `scan` + caméra téléphone + stockage PC. |
| I8 | **📼 Clip d'incident automatique** | Sur e-stop / `err obstacle` / `warn bat_crit` / perte de lien : l'UI marque les 30 dernières secondes de vidéo + la blackbox, les exporte en un clic (« clip_incident_14h32.mp4 ») pour le diagnostic ou la démo. | Buffer circulaire côté PC + `log` flash. |
| I9 | **🗣️ Commande vocale hors-ligne** | Reconnaissance vocale locale (pas de cloud) : « stop », « avance », « tourne à gauche », « retour base », « explore », « scan », « batterie ». Grand bouton micro avec retour visuel de la commande comprise. | Module de reco locale (ex: Vosk) sur PC/Android. |
| I10 | **👥 Mode spectateur + convoy multi-rovers** | Lien web read-only pour montrer le rover en live à un public (démo) ; et écran « convoy » PC qui supervise plusieurs Astra-Rover (cartes côte à côte, alertes agrégées) pour une flotte. | HTTP read-only + liste de profils côté PC. |

---

## 9. 🛠️ Notes d'implémentation (mapping commandes firmware build 1415 + Ph.3)

- Toute l'UI parle au firmware via le **protocole texte existant** (`move`, `stop`, `speed`, `telemetry 1`, `scan`, `odo`, `go`, `turn`, `status`, `rec`/`play`, `macro`, `log`, `set`/`get`, `flashs`, `diag`, `wifi`, `reboot`…) — aucun changement de protocole requis pour les Phases 1–2.
- Commandes **à ajouter côté firmware** pour la Phase 3 : `explore <zone|all>`, `home`, `track <x> <y>`, `patrol <waypoints>` (#19), `evite` (évitement prédictif #15), `scan_cont` (scan continu pendant mouvement, alimente radar + carte + zone de freinage), protocole **BLE mesh rover↔rover** (#17 : émettre/recevoir position, carte, alertes), plus événements push (`evt obstacle`, `evt lock`, `evt mouvement`, `evt mission_done`) pour les alertes proactives. Le jumeau 3D (#13) consomme le flux SLAM (point cloud) + `odo`/`tl`.
- La vidéo reste **MJPEG** (push téléphone→PC :9090 retenu, pull :8081 en fallback) — l'UI s'adapte aux deux.
- Persistance UI : profils connexion, missions, thèmes de visage, raccourcis → JSON local (comme `rover_conn.json` / `rover_calib.json` existants).

*Maquette interactive (également servie telle quelle comme page web) : [`mockup_interface.html`](mockup_interface.html) = [`webapp_v2.html`](webapp_v2.html) (copie identique — interface unique PC/web : cockpit FPV/🥽3D, radar, autonomie ETA, missions + sous-vues flotte/gestes, données, mobile, dev/test caché).*
