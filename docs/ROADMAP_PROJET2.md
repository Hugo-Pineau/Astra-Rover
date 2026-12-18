# ROADMAP — Astra-Rover PROJET 2 (réécriture from-scratch)

> Version 1.0 — document de cadrage. Aucune implémentation dans ce document.
> Source d'autorité : `Cahier_des_charges_rover.pdf` (IPSA Lyon 2026/2027, 5 pages, lu depuis l'archive v1).
> Référence historique (inspiration uniquement, jamais copiée) : `_archive_Astra-Rover_v1_20261216/`.

---

## 0. Leçons du projet 1 à graver dans le marbre

| Problème v1 | Conséquence | Règle projet 2 |
|---|---|---|
| Firmware WiFi + lwIP gelait le core0 (watchdog wd=1) | Freeze complet du rover | **100 % BLE natif** (btstack `threadsafe_background`), **aucun `cyw43_arch_poll`** dans le main |
| Polling réseau mélangé à la boucle principale | Watchdog, latences | **Jamais de poll réseau dans la boucle principale** ; tout passe par IRQ/callbacks btstack |
| Relay multi-clients avec broadcast |Réponses qui se volent entre threads | **Un verrou par flux de réponse** : sérialisation stricte, une seule file de sortie |
| Dérive de trajectoire non corrigée | Déviation latérale > 3 cm | **Odometry encodeurs + correction PID embarquée**, calibration JSON côté client |

---

## 1. Architecture cible en couches

```
┌────────────────────────────────────────────────────────────┐
│  PC-App (Python CLI + web UI)  ── TCP local ──► Relais      │
│       ▲                                    Android (TCP↔BLE) │
│       │ télémétrie JSON                                    │
│       └────────── Tailscale (WAN) ─────────┘               │
│                          │ BLE GATT NUS 6E400001-… MTU 247 │
│                          ▼                                 │
│              ┌───────────────────────┐                     │
│              │  FIRMWARE Pico W      │◄── token / auth BLE   │
│              │  (C/C++ SDK Pico,    │                       │
│              │   btstack threadsafe) │                       │
│              └───────────────────────┘                     │
└────────────────────────────────────────────────────────────┘
         ▲ I2C0 @0x26 ( moteurs 0x07 / batterie 0x08 / encodeurs )
         ▲ GPIO : TRIG GP16, ECHO GP17 (pont 1k/2k), servo GP22
```

### 1.1 Firmware Pico W (`firmware/`)
- **Responsabilités** : pile BLE (GATT server NUS), protocole de commandes JSON binaire-léger, pilotes matériels (I2C Yahboom, SRF05, servo PWM 50 Hz), **machine à états de la mission autonome**, odométrie (encodeurs), PID de trajectoire, télémétrie périodique.
- **Structure interne** : un seul core applicatif ; btstack tourne en `threadsafe_background` ; la boucle principale ne fait **que** consommer une file d'événements (commandes BLE reçues, fins de mesure sonar, ticks encodeurs). Aucun appel bloquant réseau dans cette boucle.
- **Anti-patterns interdits** :
  - ❌ `cyw43_arch_poll()` / tout poll WiFi dans le main ou un handler.
  - ❌ Deux threads écrivant simultanément sur la characteristic TX (un seul mutex `tx_lock`, sérialisation des réponses).
  - ❌ Bloquer la boucle principale sur une mesure sonar (timeout hardware + callback).
  - ❌ Logique métier de mission dans le handler BLE (déléguer à la state machine via file d'événements).

### 1.2 Relais Android (`android/`)
- **Responsabilités** : service foreground BLE GATT client (connexion, MTU 247, reconnexion auto, heartbeat), pont TCP local ↔ BLE, framing des messages, **un seul écrivain** sur le socket BLE par connexion.
- **Anti-patterns interdits** : ❌ broadcast de réponses vers plusieurs clients sans sérialisation ; ❌ reconnexion dans le callback GATT (déléguer à un handler dédié).

### 1.3 Appli PC + web (`pc-app/`)
- **Responsabilités** : CLI de pilotage, web UI (onglets Manuel / Autonome / Télémétrie / Calibration), relais TCP local vers Tailscale, affichage odométrie live, blocs de mission, sliders de calibration (JSON) envoyés au firmware.
- **Anti-patterns interdits** : ❌ correction de trajectoire côté client comme seule correction (le firmware corrige en temps réel ; le client ne fait qu'afficher/calibrer) ; ❌ parsing de trames sans validation de version de protocole.

---

## 2. Arborescence du nouveau dépôt

```
astra-rover-p2/
├── firmware/                  # Pico W — C/C++, Pico SDK + btstack
│   ├── CMakeLists.txt
│   ├── src/
│   │   ├── main.c             # init + boucle principale (file d'événements seule)
│   │   ├── ble_service.c/h    # GATT NUS, mutex TX, threadsafe_background
│   │   ├── protocol.c/h       # trame <-> JSON, versioning
│   │   ├── motors.c/h         # I2C 0x26, reg 0x07, 0x08, encodeurs
│   │   ├── encoders.c/h       # lecture reg encodeurs + odométrie (x, y, theta)
│   │   ├── sonar.c/h          # SRF05 TRIG/ECHO, timeout HW, filtrage 3 mesures
│   │   ├── servo.c/h          # SG90 PWM 50 Hz
│   │   ├── pid.c/h            # PID générique (distance, cap, vitesse)
│   │   └── mission.c/h        # machine à états des 10 étapes du CDC
│   └── include/config.h       # broches, adresses, constantes CDC
├── android/                   # Kotlin, service BLE + relais TCP
│   └── app/src/main/java/com/astrarover/p2/ (BleRelay.kt, TcpBridge.kt, MainService.kt)
├── pc-app/
│   ├── cli.py                 # pilotage ligne de commande
│   ├── relay_tcp.py           # relais TCP local <-> Tailscale
│   ├── protocol.py            # miroir Python du protocole trame
│   └── web/                   # UI web (Manuel / Autonome / Télémétrie / Calibration)
├── docs/
│   ├── ROADMAP_PROJET2.md     # ce document
│   ├── PROTOCOLE.md           # trame BLE détaillée
│   └── CDC_rover.pdf          # copie du cahier des charges
└── tests/
    ├── unit/                  # tests unitaires (protocol, pid, odométrie, mission)
    ├── sim/                   # simulation sans hardware (mock I2C/GPIO/BLE, scénario CDC complet)
    └── bench/                 # scripts de banc réel (vérifs de validation §7 du CDC)
```

---

## 3. Plan de développement en phases

| Phase | Contenu | Critères de validation mesurables |
|---|---|---|
| **P0 — Liaison BLE MVP** | Firmware BLE GATT NUS minimal + relais Android + CLI PC « ping/echo » | RTT PC↔Pico < 150 ms (v1 mesurait 60–100 ms) ; 0 freeze sur **> 1 h** de connexion ; reconnexion auto < 5 s après coupure |
| **P1 — Moteurs + encodeurs** | Pilote I2C 0x26, lecture encodeurs, odométrie, commande vitesse individuelle M1–M4 | Sens des 4 moteurs et 4 encodeurs vérifié (CDC §7.1) ; odométrie : 1,00 m mesuré ± 1 cm sur banc ; écart gauche/droite < 2 % sur 3 m |
| **P2 — Sonar + servo** | SRF05 (pont diviseur ECHO), balayage servo ±60°, filtrage ≥ 3 mesures cohérentes (< 3 cm) | Précision ± 1 cm à 10 cm et 30 cm (CDC §7.6) ; balayage complet ±60° en < 2 s ; 0 mesure fantôme sur 100 tirs à vide |
| **P3 — Mission autonome (étapes 1–4)** | Line 3 m + arrêt 10 s + rotation 90° + balayage, pilotés par la state machine embarquée | 3,00 m ± 5 cm, déviation latérale ≤ 3 cm, dépassement ≤ 2 cm (0 visé) ; immobilité 10,0–11,0 s, dérive ≤ 1 cm ; rotation 85–95° |
| **P4 — Mission autonome (étapes 5–10)** | Approche obstacle 1, arrêt 30 cm, demi-tour 180°, approche obstacle 2, arrêt 10 cm | Arrêt à 27–33 cm, jamais < 25 cm ; demi-tour 180° ± 5° ; arrêt final 8–12 cm, arrêt d'urgence < 7 cm ; immobile ≥ 5 s ; **mission complète < 60 s** (bonus +30 pts) |
| **P5 — UI blocs « Autonome » + calibration** | Onglet Autonome (blocs = étapes CDC), télémétrie live, sliders calibration JSON | Séquence complète rejouable depuis l'UI sans recompilation ; calibration live appliquée < 200 ms |

Chaque phase se termine par un **run de banc réel** + mise à jour des tests de simulation.

---

## 4. Mapping CDC → blocs « Autonome » + télémétrie

### 4.1 Blocs de l'onglet Autonome (1 bloc = 1 étape CDC)

| # | Bloc UI | Commande BLE associée | Télémétrie requise |
|---|---|---|---|
| 1 | `Avancer 3,00 m` | `MOVE_DIST {d:3.00, tol:0.05}` + PID latéral actif | odométrie x/y/θ, vitesses roues, écart G/D |
| 2 | `Attendre 10 s` | `HOLD {t:10.0}` | dérive odométrie pendant le hold |
| 3 | `Tourner 90° G` | `TURN {angle:+90, tol:5, sur_place:true}` | θ odométrie, vitesses différentielles |
| 4 | `Balayer ±60°` | `SCAN {range:60, step:5..10, dwell:50..100ms, confirm:3, ecart:3cm}` | tableau angle→distance filtré |
| 5 | `Approcher obstacle → 30 cm` | `APPROACH {stop:30, plage:[27,33], min:25}` | distance sonar live, vitesse, arrêt d'urgence < 25 cm |
| 6 | `Demi-tour 180°` | `TURN {angle:180, tol:5, recul_auto:true}` | θ, distance arrière si recul |
| 7 | `Avancer → obstacle 2 → 10 cm` | `APPROACH_SLOW {stop:10, plage:[8,12], urgence:7, ralenti:true}` + `HOLD {t:5}` | distance sonar, rampe de vitesse, temps d'immobilité final |

### 4.2 Protocole encodeurs Yahboom (à définir — absent du projet 1)

Le driver Yahboom 4CH expose les compteurs encodeurs par I2C0 @0x26, registres **0x01–0x04** (un int32 signé par moteur, M1=AR-G … M4=AV-D, en ticks ; signe cohérent avec le sens moteur, « avancer » = négatif côté puissance reg 0x07). Lecture périodique (10–50 Hz) → odométrie :

- `ticks → mètres` : `d = 2πR_eff / ticks_par_tour` (R_eff calibré, CDC §7.2) ;
- `x += d·cos θ`, `y += d·sin θ`, `θ += (d_D − d_G) / entraxe` ;
- télémétrie émise en JSON : `{x, y, theta, v, vG, vD, batterie (reg 0x08 /10), dist_sonar, angle_servo}`.

> À confirmer sur le banc dès P1 (lire 0x01–0x04 et corréler avec un déplacement mesuré) — c'est le **premier jalon bloquant** de P1.

---

## 5. Stratégie de test

1. **Unitaires** (`tests/unit/`) : parsing/trame (protocole versionné), PID (stabilité, anti-windup), odométrie (trajectoire carrée simulée), filtrage sonar (rejet de mesure isolée), state machine mission (transitions + timeouts).
2. **Simulation sans hardware** (`tests/sim/`) : mock I2C/GPIO/BLE + scénario CDC complet en accéléré ; assertions sur chaque tolérance du CDC (3 m ±5 cm, dérive ≤ 1 cm, 85–95°, 27–33 cm, 8–12 cm…). Objectif : rejouer la mission complète en boucle (≥ 100 runs) sans régression.
3. **Banc réel** (`tests/bench/`) : scripts guidés correspondant exactement aux 7 essais de validation du CDC §7 (sens moteurs/encodeurs, calibration roue, 1 m puis 3 m, PID, rotations 90°/180°, sonar 10/30 cm, arrêt d'urgence), plus run longue durée > 1 h pour la stabilité BLE.

### 5.1 Risques matériels connus

- **ECHO du SRF05 = 5 V sur GPIO RP2040 non tolérant** → pont diviseur **1k/2k obligatoire** sur GP17.
- Servo SG90 alimenté en **5 V séparé**, masse commune, PWM 50 Hz sur GP22.
- I2C0 @ 10 kHz avec **pull-ups** ; adresse driver **0x26** ; registres 16 bits big-endian (reg 0x07 moteurs, 0x08 batterie /10 V).
- Batterie : surveiller reg 0x08, seuil bas → arrêt moteurs.
- Câblage éloigné des roues ; châssis rigide.

---

## 6. Estimation de taille (lisibilité du code)

Objectif : chaque fichier < ~300 lignes, chaque composant chargeable dans un contexte d'agent sans dilution.

| Composant | Fichiers | ~lignes | ~tokens/contexte |
|---|---|---|---|
| firmware core (main, ble, protocol) | 3 | ~600 | ~6–8 k |
| firmware drivers (motors, encoders, sonar, servo, pid) | 5 | ~800 | ~8–10 k |
| firmware mission (state machine) | 1–2 | ~300 | ~4 k |
| android relay | 3 | ~500 | ~6 k |
| pc-app (cli + relay + protocol) | 3 | ~600 | ~7 k |
| pc-app web UI | 1–2 | ~400 | ~5 k |
| tests sim + unit | 4–6 | ~700 | ~8 k |

**Règle** : aucun fichier > 400 lignes ; au-delà, splitter. La mission autonome tient dans un seul fichier `mission.c` lisible de bout en bout (~4 k tokens) — c'est le cœur du projet 2.
