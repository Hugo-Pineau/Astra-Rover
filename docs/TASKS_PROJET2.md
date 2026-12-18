# TÂCHES PROJET 2 — découpage pour sessions parallèles

> **Mise à jour P2.1** : la chaîne de connexion PC → téléphone → rover et le contrôle de dérive
> **ont été récupérés de la v1** (elle fonctionnait très bien) et sont désormais dans ce dépôt :
> - `pc-app/` : `rover_app.py`, `rover_webui.py`, `rover_ble_relay.py` (relais local 127.0.0.1:14243 →
>   téléphone Tailscale:19091), `rover_conn.py`/`rover_conn.json`, `rover_calib.json` (dérive),
>   `client_pc.py`, `client_ble.py`, et l'UI `webapp_v2.html` (cockpit **strictement inchangé**,
>   couleurs rappelant subtilement Mistral ; blocs mission désormais **odométrie encodeurs via
>   diamètre de roue** + **télémétrie concurrente** aux déplacements).
> - `android/` : service BLE du téléphone (`BleRelay.kt`, TCP 19091 → GATT NUS, MTU 247).
> - `firmware/` : `firmware_ble_native` (BLE NUS « AstraRover »).
> - Protocole réel de cette chaîne : **lignes texte** (`move`, `dist`, `odo`, `tl …`) — voir
>   `docs/CONNEXION_BLE.md`. Le `PROTOCOLE.md` JSON ci-dessous reste la cible pour les **nouveaux**
>   modules uniquement.
> - En cours (sous-agent) : port firmware de l'**odométrie encodeurs** (registres Yahboom 0x20+i,
>   `dist_m = ticks × π × diamètre / ticks_par_tour`, commande `odo`) et de la **télémétrie
>   autonome périodique `tl`** (émise pendant les déplacements, sans consommer le budget de
>   commandes entrantes). ⚠ À valider sur le rover réel : les registres encodeurs 0x20+i peuvent
>   lire 0 sur certaines cartes Yahboom 4CH.
>
> **Mise à jour P2.2 — firmware + PC terminés et poussés** (commits `d59b902` et suivant) :
> - `firmware/src/odo.c` : odométrie encodeurs (registre `0x20+i`, `ODO_M_PAR_TICK = π×0,068/585`),
>   commande `odo` → `odo c0 c1 c2 c3 dist_m` ; `main.c` : télémétrie autonome `tl` toutes les 100 ms
>   (`tl bat=.. dist=.. odo=.. c0..c3=.. v=..`), non bloquante, garde-fou file TX. **Revu par un
>   sous-agent reviewer** (verdict OK) + correctifs appliqués (faux positif « 4 zéros » au boot,
>   snapshot c[]/dist cohérent). Build re-vérifié : UF2 VALIDE (`firmware/build/rover_fw.uf2`, local).
> - `pc-app/rover_app.py` : parseur du nouveau format `tl` (`feed_tl_kv`), Mapper alimenté par
>   **deltas de ticks via diamètre de roue** (`_integre_odo`, repli ancien format conservé).
> - `pc-app/rover_webui.py` : BRIDGE_JS parse `tl` (`odoPose`), gardes `driveActive()` **levées**
>   sur les polls odo/status/ping → télémétrie réellement concurrente aux déplacements
>   (garde conservée sur le poll `dist`, redondant avec `tl`). Vérifié : py_compile ×2,
>   node --check sur le BRIDGE_JS extrait, tests sous-agent 22/22 Python + 17/17 JS.
> - **Reste uniquement du banc réel** : voir issue GitHub #8 (campagne de validation CDC §7) :
>   registres encodeurs, calibration 585 ticks/68 mm, signes de comptage (`ODO_TICK_SIGN`/
>   `ODO_CAP_SIGN`), charge du lien en conduite, mission complète chronométrée.

> Chaque tâche est **autonome** : fichiers attribués exclusifs, contrat d'interface figé dans
> [`PROTOCOLE.md`](PROTOCOLE.md), critères de validation mesurables.
> **Règle d'or** : une session ne modifie QUE les fichiers de sa tâche. Tout besoin de modifier
> le contrat ou les fichiers d'une autre tâche → commentaire sur l'issue concernée, on arbitre.
> Branches : une branche par tâche, nommée `task/<numero>-<slug>`, à partir de `projet2`.

## Vue d'ensemble

| # | Tâche | Fichiers exclusifs | Dépend de | Validation |
|---|---|---|---|---|
| T1 | Code connexion BLE (firmware + relais + CLI) | `firmware/src/ble_service.*`, `firmware/src/main.c`, `android/**`, `pc-app/relay_tcp.py`, `pc-app/cli.py` | — | RTT < 150 ms, 0 freeze > 1 h, reconnexion < 5 s |
| T2 | Protocole de trames | `firmware/src/protocol.*`, `pc-app/protocol.py`, `docs/PROTOCOLE.md` | T1 (pour tester) | 100 % des trames §2/§3 aller-retour sans erreur |
| T3 | Moteurs + encodeurs + odométrie | `firmware/src/motors.*`, `firmware/src/encoders.*`, `firmware/include/config.h` | T1 | 1,00 m mesuré ± 1 cm ; sens 4 moteurs/4 encodeurs OK |
| T4 | Correction de dérive (PID trajectoire) | `firmware/src/pid.*` | T3 | déviation latérale ≤ 3 cm sur 3 m ; cap ± 5° |
| T5 | Déplacement via distance en mètres | `firmware/src/mission_move.*` (module dédié) | T3, T4 | 3,00 m ± 5 cm, dépassement ≤ 2 cm |
| T6 | Distance via module ultrason + servo | `firmware/src/sonar.*`, `firmware/src/servo.*` | T1 | ± 1 cm à 10/30 cm ; balayage ±60° < 2 s ; 0 mesure fantôme / 100 |
| T7 | Mission autonome complète (state machine) | `firmware/src/mission.*` | T2, T5, T6 | mission CDC complète < 60 s, toutes tolérances |
| T8 | ~~UI web from-scratch~~ **Remplacée** : UI v1 récupérée (`pc-app/webapp_v2.html`), cockpit inchangé, couleurs Mistral subtiles, blocs mission odométrie + télémétrie concurrente | `pc-app/webapp_v2.html` | chaîne v1 récupérée | **FAITE** — cockpit vérifié identique à la v1, JS validé (node --check) |

## Détails par tâche

### T1 — Code connexion BLE
- Firmware : GATT server NUS, btstack `threadsafe_background`, mutex `tx_lock`, file d'événements
  vers le main. **Aucun `cyw43_arch_poll` nulle part.**
- Android : service foreground, connexion/MTU 247/reconnexion auto, pont TCP 4242 ↔ BLE,
  un seul écrivain BLE.
- PC : `relay_tcp.py` (TCP local ↔ Tailscale) + `cli.py` (ping/echo).
- Hors scope : toute logique métier (mission, moteurs, sonar).

### T2 — Protocole de trames
- Implémente exactement §2/§3/§4 de `PROTOCOLE.md` (parseur + sérialiseur, versioning `v:2`).
- Fournit les tests unitaires `tests/unit/test_protocol.*` (miroir C côté firmware simulé et Python).

### T3 — Moteurs + encodeurs + odométrie
- I2C0 @0x26 : reg 0x07 (moteurs int16 BE, signe « avancer » = négatif), reg 0x08 (batterie /10),
  reg 0x01–0x04 (ticks encodeurs — **à confirmer au banc, jalon bloquant**).
- Odométrie `x, y, theta` publiée dans la trame `TELEMETRY` (structure figée §3).
- Calibration diamètre roue / ticks-par-tour lue depuis `CALIB_SET`.

### T4 — Correction de dérive (PID trajectoire)
- PID cap basé sur `theta` odométrie + trim G/D (`trim_lr_pct`), anti-windup.
- Interface : `pid_reset()`, `pid_update(theta_mesure, theta_cible) -> correction_vD`.
- Ne touche ni aux moteurs (T3) ni à la mission (T5/T7) : fonction pure + état interne.

### T5 — Déplacement via une distance en mètres
- Module `mission_move` : `move_dist_start(d_m, tol_m)` non bloquant, callback de fin.
- Utilise l'odométrie (T3) et le PID (T4) via leurs interfaces publiques uniquement.
- Décélération en approche du point pour garantir « aucun dépassement » (≤ 2 cm).

### T6 — Distance via module ultrason (+ servo)
- SRF05 : TRIG GP16, ECHO GP17 (**pont diviseur 1k/2k obligatoire**), timeout hardware, jamais bloquant.
- Servo SG90 GP22, PWM 50 Hz, alim 5 V séparée.
- Filtrage : détection confirmée par ≥ 3 mesures consécutives cohérentes (écart < 3 cm).
- Expose `sonar_read_cm()` et `scan_start(range, step, dwell, cb)` non bloquants.

### T7 — Mission autonome complète
- State machine des 10 étapes du CDC, séquencement des modules T5/T6, gestion du `STOP` prioritaire.
- Journal d'événements `EVENT/STEP_DONE` conforme §3.

### T8 — UI web (faite)
- `pc-app/web/index.html` : cockpit (jauges, radar ultrason, mini-carte odo, console, ZQSD),
  mission autonome (palette de blocs CDC, programme, ▶ Exécuter, 🏁 parcours CDC complet,
  journal, log de décision), télémétrie, calibration live (sliders + export JSON).
- Mode simulation autonome ; branchement sur le vrai flux TCP à faire quand T1/T2 sont livrées
  (point d'entrée unique : fonction `sendCommand(cmd, params)` à remplacer).

## Ordre de démarrage conseillé

1. **T1 + T8** en parallèle (T8 est déjà livrée en simulation).
2. **T2** dès que T1 permet un aller-retour.
3. **T3** et **T6** en parallèle (matériels différents, fichiers disjoints).
4. **T4** puis **T5** (dépendent de T3).
5. **T7** en dernier (intégration).
