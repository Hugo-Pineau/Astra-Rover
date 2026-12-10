# PHASE1_RAPPORT.md — Phase 1 « Fondations & Fiabilité » (Sprint 1-2)

**Date** : 2026-12-07 · **Base** : build 1415 (GUIDE.md §4) · **Branche de travail** : copie publique `github/` (la source privée `reste/` n'a JAMAIS été touchée, aucun push GitHub effectué).

---

## 1. Récapitulatif des 5 tâches

| Tâche | Statut | Livrable |
|---|---|---|
| 1.1 Connexion « infinie » | ✅ rapport + PoC | `PHASE1_4G_RAPPORT.md`, `infra/pc/conn_watchdog.py` |
| 1.2 `bat_crit_v = 6.4` | ✅ code + doc runtime | `github/firmware_c/src/cfgstore.c`, `config.h` |
| 1.3 Token par défaut placeholder | ✅ code + doc settoken | `github/firmware_c/src/config.h` |
| 1.4 Bug N1 gardes `cyw43_up` | ✅ patch + build OK | `github/firmware_c/src/wifi.c` (net.c déjà gardé, vérifié) |
| 1.5 Tests robustesse réseau | ✅ 7/7 OK en sim | `tests_robustesse/test_robustesse.py` |

---

## 2. Tâche 1.1 — Connexion « infinie » (option A 4G vs option B relais)

Rapport comparatif complet : **`PHASE1_4G_RAPPORT.md`** (câblage UART SIM7600/A7670,
conso 2 A pics, intégration PPP-vs-AT, CGNAT, coûts, tableau comparatif).

**Décision : Option B (fiabiliser le relais Tailscale/frp actuel), recommandée.**
Justification : 0 € matériel, aucun risque flash (build 493 704 o < SLOT_B_MAX 520 192 o),
le CGNAT 4G n'est de toute façon résolu en option A que par une SIM à IP publique payante,
et le critère de sortie « joignable H24 » est atteint par le watchdog + double relais.
Option A conservée en piste Phase 4+.

**PoC logiciel livré** : `infra/pc/conn_watchdog.py`
- heartbeat `ping` toutes les `--heartbeat` s (défaut 10), lien déclaré mort au-delà de `--hb-timeout` ;
- **reconnexion agressive** backoff 1 s → 30 s, `--max-retry 0` = infini ;
- **file d'attente offline** : commandes non dangereuses rejouées proprement à la reco ;
  consignes moteur (`move/mot/go/turn/play`) **jamais rejouées** (refus `offline_motion`)
  et `stop` émis à chaque reconnexion ; `--no-queue` = échec propre immédiat ;
- `--simulate` : faux rover embarqué avec pertes scriptées (`--sim-drop T:D`) et latence
  (`--sim-latency`, simule CGNAT/DERP) — démo sans matériel.

Démo exécutée : `py infra\pc\conn_watchdog.py --simulate --sim-drop 2:5 --sim-drop 12:3 --cmd "status" --cmd-delay 4 --cmd "move 30 0 0" --cmd-delay 5 --duration 20 --json`
→ reconnexions pendant les pertes, `status` en file puis rejoué, `move` refusé, `stop` émis, bilan JSON (dispo %, RTT, downtime).

---

## 3. Tâche 1.2 — Protection batterie `bat_crit_v = 6.4`

**Fichiers modifiés**
- `github/firmware_c/src/cfgstore.c` (`cfg_defaults`) : `cfg.bat_crit_v = 6.4f;` explicite
  (l'ancienne valeur 0 = lockout désactivé, risque de décharge profonde — une 2S à 4,0 V
  avait déjà été constatée, GUIDE §3.4).
- `github/firmware_c/src/config.h` : `CFG_BAT_CRIT_V_DEF` aligné 6,6 f → **6,4 f** (cohérence ;
  le défaut effectif est le littéral 6,4 f de `cfg_defaults`).

**Vérification alerts.c (lockout à 6,4 V)** ✅ : `poll_bat()` compare `v < cfg.bat_crit_v`
→ `bat_crit=1` + `warn bat_crit <V>` ; `alerts_poll()` : `lockout = bat_crit || tilt_active`,
`moteurs_stop()` ré-affirmé à chaque poll ; `net.c:544` et `net.c:573` : `move`/`mot` →
`err lockout` tant que `lockout=1` ; `status` rapporte `lockout=`. Hystérésis de relâchement
compile-time inchangée : crit à ≥ 6,8 V (`BAT_CRIT_CLR_V`), warn à ≥ 7,0 V. `cfg_sane()`
accepte 6,4 (plage 0–25 V) → l'image flash reste valide.

**Procédure runtime (rover flashé, console TCP/USB)** :
```
auth <token>
set bat_crit_v 6.4
conf save          # persiste en flash (secteur 0x1F0000, core1 parké pendant l'écriture)
get bat_crit_v     # -> cfg bat_crit_v 6.4
status             # lockout=1 si bat < 6.4 V
```
⚠️ Ne JAMAIS flasher (OTA/BOOTSEL) sous 6,4 V (GUIDE §3.1).

---

## 4. Tâche 1.3 — Token par défaut placeholder

**Fichier modifié** : `github/firmware_c/src/config.h`
```c
#define ROVER_TOKEN     "ASTRA-SET-PROD-TOKEN-HERE"   // PHASE1 [1.3] PLACEHOLDER, pas un secret
```
(la copie publique contenait déjà `***REMOVED***` ; aucun vrai secret n'a été introduit).
Longueur 23 < `CFG_TOKEN_LEN`=64, `cfg_sane()` OK (token non vide).

**Procédure `settoken` (runtime, dès le 1er boot du nouveau firmware)** :
```
auth ASTRA-SET-PROD-TOKEN-HERE     # token placeholder du build frais
settoken <TOKEN_PROD>              # RAM + flash
conf save                          # persistance secteur 0x1F0000
# puis se reconnecter : auth <TOKEN_PROD>
```
Rappel : lockout anti-bruteforce 5 échecs → 60 s (`err lockout <s>`), partagé TCP/BLE.

---

## 5. Tâche 1.4 — Bug N1 : gardes sur `cyw43_arch_poll()`

**Constat** : `cyw43_is_up()` n'existe PAS dans le SDK local (`C:\pico-sdk`, vérifié) ;
le projet utilise son propre flag global `bool cyw43_up` (`wifi.c`, `extern` dans `wifi.h`),
posé à `false` par `wifi_hard_recover()` après `cyw43_arch_deinit()`. C'est ce flag qui est
utilisé comme garde partout ailleurs (`net.c`, `power.c`, `tls.c`, `cfgstore.c`) → la garde
ajoutée est `if (cyw43_up)`, cohérente avec le code existant.

**Les 3 sites** (tous dans `wifi.c` ; `net.c` était déjà entièrement gardé — 5 appels, vérifié) :
1. `wifi_scan_run()` — 3 expressions d'appel (boucle scan, boucle drain timeout, boucle finale) ;
2. `wifi_ap_start()` — boucle de pompage x200 ;
3. `wifi_keepalive()` — 2 boucles (avant `watchdog_reboot`, après `cyw43_arch_disable_sta_mode()`).

**Scénario du bug** : si `wifi_hard_recover()` échoue à ré-initialiser le CYW43
(`cyw43_up = false`, async_context détruit), la boucle principale continue d'appeler
`wifi_keepalive()` → `cyw43_arch_poll()` sur un contexte nul → **HardFault**. Idem pendant
la fenêtre deinit→reinit. Les 6 expressions d'appel de `wifi.c` sont maintenant gardées
`if (cyw43_up) cyw43_arch_poll();   // PHASE1 [1.4] garde N1`.

Hors périmètre déclaré mais noté : `sensors.c`, `odo.c`, `macro.c`, `ota.c`, `blackbox.c`,
`main.c` ont aussi des poll non gardés, dans des contextes où le lien est actif par
construction (boucle principale post-init, ou opération nécessitant déjà une connexion TCP).
Une sweep globale de la même garde reste possible en chantier ultérieur (liste pour le backlog).

---

## 6. Tâche 1.5 — Tests de robustesse réseau

**Livré** : `tests_robustesse/test_robustesse.py`
- **Mode simulation (défaut, sans matériel)** : faux rover TCP local fidèle au protocole
  (`hello`/`auth`/`pong`/`status`/`err lockout`…) avec pertes scriptées et latence, testé
  contre le vrai `ConnWatchdog` :
  - T1 perte WiFi → reconnexion auto + heartbeat repart ✅
  - T2 commande pendant la perte → file puis rejouée ; consigne `move` → refusée, jamais rejouée, `stop` émis ✅
  - T3 `--no-queue` → échec propre immédiat ✅
  - T4 latence 300 ms (CGNAT/DERP) → lien tenu, RTT max mesuré 301 ms ✅
  - T5 mauvais token → `err auth`, pas de bruteforce (max-retry borné) ✅
  - T6 3 cycles perte/reco → 4 connexions, dispo mesurée ✅
  - T7 `bat_crit` actif → `move` → `err lockout` remonté ✅
<<<<<<< Updated upstream
- **Mode réel** : `py tests_robustesse\test_robustesse.py --host <IP-ROVER-LOCAL> --token $env:ROVER_TOKEN`
  (ou `--host <IP-TAILSCALE>` via tailnet) → R1 auth + 10 ping (RTT min/moy/max/gigue) + `status` + `stop` ;
=======
- **Mode réel** : `py tests_robustesse\test_robustesse.py --host 10.194.178.52 --token $env:ROVER_TOKEN`
  (ou `--host 100.75.57.23` via tailnet) → R1 auth + 10 ping (RTT min/moy/max/gigue) + `status` + `stop` ;
>>>>>>> Stashed changes
  R2 perte côté client → le rover accepte un nouveau client.

**Résultat d'exécution (2026-12-07)** : `py -3.12 tests_robustesse\test_robustesse.py` → **7/7 PASS, exit 0**.

---

## 7. Build firmware (toolchain disponible : `C:\pico-sdk`, `C:\tools`)

`build.ps1` du dépôt `github/` pointe vers l'ancien chemin `_work\p-logbox` (absent ici) :
le build a été lancé **directement sur `github/firmware_c`** avec les mêmes flags
(cmake Ninja, `PICO_BOARD=pico_w`, `PICO_SDK_PATH=C:/pico-sdk`, `PICO_NO_PICOTOOL=1`,
CC/CXX mingw + `-include cstdint` pour pioasm, `PICO_STDIO_USB=ON`).

| Build | Résultat | Taille .bin | Warnings |
|---|---|---|---|
| `build_baseline` (avant modifs) | ninja exit 0 | 493 600 o | 7 (préexistants) |
| `build_phase1` (après modifs) | **ninja exit 0** | **493 704 o** (+104 o) | **7 = identiques, aucun dans cfgstore.c/wifi.c/config.h** |

493 704 o < `SLOT_B_MAX` 520 192 o → **build valide pour l'OTA slot B**. ✅ Le build existant n'est pas cassé.

---

## 8. Fichiers modifiés / créés

| Fichier | Action |
|---|---|
| `github/firmware_c/src/cfgstore.c` | modifié (1.2 : `bat_crit_v = 6.4f` + commentaire) |
| `github/firmware_c/src/config.h` | modifié (1.2 macro 6,4 f ; 1.3 `ROVER_TOKEN` placeholder + doc settoken) |
| `github/firmware_c/src/wifi.c` | modifié (1.4 : 6 gardes `if (cyw43_up)` sur 3 sites) |
| `github/firmware_c/build_baseline/`, `build_phase1/` | créés (artefacts de vérification, non poussés) |
| `infra/pc/conn_watchdog.py` | créé (1.1 PoC) |
| `tests_robustesse/test_robustesse.py` | créé (1.5) |
| `PHASE1_4G_RAPPORT.md` | créé (1.1 comparatif) |
| `PHASE1_RAPPORT.md` | créé (ce rapport) |

`reste/` : **untouché**. Aucun push GitHub. `net.c` : vérifié, aucune modif nécessaire (déjà gardé).

---

## 9. Reste à faire (hors livraison code, actions matérielles à valider)

1. **Flasher** le build `build_phase1` par BOOTSEL + USB (`flash_watcher3.ps1`) — PAS fait ici (pas d'action matérielle autorisée).
2. Sur le rover flashé : `set bat_crit_v 6.4` + `conf save` ; `settoken <PROD>` + `conf save` (procédures §3/§4).
<<<<<<< Updated upstream
3. Lancer les tests en mode réel : `py tests_robustesse\test_robustesse.py --host <IP-TAILSCALE>` (tailnet) puis `--host <IP-VPS>` (frp).
=======
3. Lancer les tests en mode réel : `py tests_robustesse\test_robustesse.py --host 100.75.57.23` (tailnet) puis `--host <IP-VPS>` (frp).
>>>>>>> Stashed changes
4. Point d'attention : le token par défaut côté **clients** (`infra/pc/relay_check.py` `TOKEN_DEFAUT`, `app/rover_conn.json`) pointe encore l'ancien placeholder — à aligner via `ROVER_TOKEN` au déploiement (hors périmètre 1.3, laissé tel quel pour ne rien casser).
5. Backlog : sweep globale des gardes `cyw43_up` (fichiers listés §5), option 4G en Phase 4+ (voir `PHASE1_4G_RAPPORT.md`), puis Phase 2 (carte 2D…).

**Critère de sortie Phase 1** : atteint côté logiciel (watchdog + tests + durcissements + build OK) ; la dispo H24 réelle se mesurera après flash + `settoken`/`bat_crit_v` en prod (KPI > 99 %/h, RTT < 50 ms tailnet direct).
