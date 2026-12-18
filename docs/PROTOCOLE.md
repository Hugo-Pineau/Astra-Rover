# PROTOCOLE P2 — contrat d'interface entre tâches

> **But** : permettre à plusieurs sessions de travailler en parallèle sans se marcher dessus.
> Chaque tâche ne touche QUE les fichiers qui lui sont attribués (voir `TASKS_PROJET2.md`).
> Toute modification de ce contrat doit être validée dans une issue dédié "protocole".

## 1. Transport

- PC ↔ relais Android : TCP local (port **4242**), puis Tailscale vers le téléphone.
- Relais Android ↔ Pico W : BLE GATT **NUS** (service `6E400001-b5a3-f393-e0a9-e50e24dcca9e`,
  RX `6E400002-…` écritures, TX `6E400003-…` notifications), **MTU 247**.
- Authentification : token dans la première trame (`HELLO`).
- Framing : une trame = une ligne JSON terminée par `\n`, UTF-8, ≤ 240 octets (fragmentation
  gérée par `ble_frag` côté firmware si dépassement).

## 2. Trames commande (PC → Pico)

Toutes les commandes sont des objets JSON : `{"v":2,"cmd":"<COMMANDE>", ...params}`.

| Commande | Params | Réponse | Description |
|---|---|---|---|
| `HELLO` | `{token}` | `{"ok":true,"fw":"<version>"}` | auth + version firmware |
| `PING` | `{seq}` | `{"cmd":"PONG","seq":n,"t":ms}` | mesure RTT |
| `MOVE_DIST` | `{d, tol}` | ack puis `EVENT` de fin | avancer de `d` mètres (odométrie encodeurs) |
| `HOLD` | `{t}` | ack puis `EVENT` de fin | immobile `t` secondes, moteurs coupés/freinés |
| `TURN` | `{angle, tol, sur_place, recul}` | ack puis `EVENT` de fin | rotation de `angle` degrés (+ = gauche) |
| `SCAN` | `{range, step, dwell_ms, confirm, ecart_cm}` | `SCAN_RESULT` | balayage servo ±`range`°, détection confirmée par `confirm` mesures cohérentes (écart < `ecart_cm`) |
| `APPROACH` | `{stop_cm, plage:[min,max], min_cm}` | ack puis `EVENT` de fin | approche obstacle, arrêt à `stop_cm`, jamais < `min_cm` |
| `APPROACH_SLOW` | `{stop_cm, plage:[min,max], urgence_cm}` | ack puis `EVENT` de fin | approche avec ralentissement progressif, arrêt d'urgence < `urgence_cm` |
| `MANUAL` | `{v, omega}` | ack | commande manuelle vitesse (m/s) / rotation (rad/s) |
| `STOP` | `{}` | `{"ok":true}` | **arrêt d'urgence immédiat**, prioritaire sur tout |
| `CALIB_SET` | `{...}` | `{"ok":true}` | calibration live (voir §4) |
| `STATUS` | `{}` | `TELEMETRY` immédiate | demande de télémétrie ponctuelle |

## 3. Trames télémétrie (Pico → PC), émises à 10 Hz en mission, 2 Hz au repos

```json
{"v":2,"type":"TELEMETRY","t":1718000000,
 "odo":{"x":0.000,"y":0.000,"theta":0.0,"v":0.00},
 "wheels":{"vG":0.00,"vD":0.00,"ticks":[0,0,0,0]},
 "sonar":{"dist_cm":42.5,"servo_deg":0,"confirmed":false},
 "bat_v":7.40,"rssi_dbm":-62,"mission":{"state":"IDLE","step":0,"elapsed_s":0.0}}
```

Événements de fin d'étape : `{"v":2,"type":"EVENT","evt":"STEP_DONE","step":n,"result":{...}}`.

## 4. Calibration (JSON, `CALIB_SET` / fichier `rover_calib.json`)

```json
{"version":2,"trim_lr_pct":0.0,"pid_cap_kp":1.0,
 "wheel_diam_mm":65.0,"encoder_ticks_per_rev":20,"track_mm":160}
```

## 5. Règles d'or (rappel des anti-patterns interdits)

- Jamais de poll réseau (`cyw43_arch_poll`, recv bloquant…) dans la boucle principale firmware.
- Un seul writer sur la characteristic TX (mutex `tx_lock`), réponses sérialisées.
- `STOP` est traité en priorité absolue, y compris pendant une étape de mission.
- La correction de trajectoire (dérive) est embarquée dans le firmware ; le PC ne fait qu'afficher et calibrer.
