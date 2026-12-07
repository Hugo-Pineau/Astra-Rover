# PHASE1_RAPPORT.md â€” Phase 1 Â« Fondations & FiabilitÃ© Â» (Sprint 1-2)

**Date** : 2026-12-07 Â· **Base** : build 1415 (GUIDE.md Â§4) Â· **Branche de travail** : copie publique `github/` (la source privÃ©e `reste/` n'a JAMAIS Ã©tÃ© touchÃ©e, aucun push GitHub effectuÃ©).

---

## 1. RÃ©capitulatif des 5 tÃ¢ches

| TÃ¢che | Statut | Livrable |
|---|---|---|
| 1.1 Connexion Â« infinie Â» | âœ… rapport + PoC | `PHASE1_4G_RAPPORT.md`, `infra/pc/conn_watchdog.py` |
| 1.2 `bat_crit_v = 6.4` | âœ… code + doc runtime | `github/firmware_c/src/cfgstore.c`, `config.h` |
| 1.3 Token par dÃ©faut placeholder | âœ… code + doc settoken | `github/firmware_c/src/config.h` |
| 1.4 Bug N1 gardes `cyw43_up` | âœ… patch + build OK | `github/firmware_c/src/wifi.c` (net.c dÃ©jÃ  gardÃ©, vÃ©rifiÃ©) |
| 1.5 Tests robustesse rÃ©seau | âœ… 7/7 OK en sim | `tests_robustesse/test_robustesse.py` |

---

## 2. TÃ¢che 1.1 â€” Connexion Â« infinie Â» (option A 4G vs option B relais)

Rapport comparatif complet : **`PHASE1_4G_RAPPORT.md`** (cÃ¢blage UART SIM7600/A7670,
conso 2 A pics, intÃ©gration PPP-vs-AT, CGNAT, coÃ»ts, tableau comparatif).

**DÃ©cision : Option B (fiabiliser le relais Tailscale/frp actuel), recommandÃ©e.**
Justification : 0 â‚¬ matÃ©riel, aucun risque flash (build 493 704 o < SLOT_B_MAX 520 192 o),
le CGNAT 4G n'est de toute faÃ§on rÃ©solu en option A que par une SIM Ã  IP publique payante,
et le critÃ¨re de sortie Â« joignable H24 Â» est atteint par le watchdog + double relais.
Option A conservÃ©e en piste Phase 4+.

**PoC logiciel livrÃ©** : `infra/pc/conn_watchdog.py`
- heartbeat `ping` toutes les `--heartbeat` s (dÃ©faut 10), lien dÃ©clarÃ© mort au-delÃ  de `--hb-timeout` ;
- **reconnexion agressive** backoff 1 s â†’ 30 s, `--max-retry 0` = infini ;
- **file d'attente offline** : commandes non dangereuses rejouÃ©es proprement Ã  la reco ;
  consignes moteur (`move/mot/go/turn/play`) **jamais rejouÃ©es** (refus `offline_motion`)
  et `stop` Ã©mis Ã  chaque reconnexion ; `--no-queue` = Ã©chec propre immÃ©diat ;
- `--simulate` : faux rover embarquÃ© avec pertes scriptÃ©es (`--sim-drop T:D`) et latence
  (`--sim-latency`, simule CGNAT/DERP) â€” dÃ©mo sans matÃ©riel.

DÃ©mo exÃ©cutÃ©e : `py infra\pc\conn_watchdog.py --simulate --sim-drop 2:5 --sim-drop 12:3 --cmd "status" --cmd-delay 4 --cmd "move 30 0 0" --cmd-delay 5 --duration 20 --json`
â†’ reconnexions pendant les pertes, `status` en file puis rejouÃ©, `move` refusÃ©, `stop` Ã©mis, bilan JSON (dispo %, RTT, downtime).

---

## 3. TÃ¢che 1.2 â€” Protection batterie `bat_crit_v = 6.4`

**Fichiers modifiÃ©s**
- `github/firmware_c/src/cfgstore.c` (`cfg_defaults`) : `cfg.bat_crit_v = 6.4f;` explicite
  (l'ancienne valeur 0 = lockout dÃ©sactivÃ©, risque de dÃ©charge profonde â€” une 2S Ã  4,0 V
  avait dÃ©jÃ  Ã©tÃ© constatÃ©e, GUIDE Â§3.4).
- `github/firmware_c/src/config.h` : `CFG_BAT_CRIT_V_DEF` alignÃ© 6,6 f â†’ **6,4 f** (cohÃ©rence ;
  le dÃ©faut effectif est le littÃ©ral 6,4 f de `cfg_defaults`).

**VÃ©rification alerts.c (lockout Ã  6,4 V)** âœ… : `poll_bat()` compare `v < cfg.bat_crit_v`
â†’ `bat_crit=1` + `warn bat_crit <V>` ; `alerts_poll()` : `lockout = bat_crit || tilt_active`,
`moteurs_stop()` rÃ©-affirmÃ© Ã  chaque poll ; `net.c:544` et `net.c:573` : `move`/`mot` â†’
`err lockout` tant que `lockout=1` ; `status` rapporte `lockout=`. HystÃ©rÃ©sis de relÃ¢chement
compile-time inchangÃ©e : crit Ã  â‰¥ 6,8 V (`BAT_CRIT_CLR_V`), warn Ã  â‰¥ 7,0 V. `cfg_sane()`
accepte 6,4 (plage 0â€“25 V) â†’ l'image flash reste valide.

**ProcÃ©dure runtime (rover flashÃ©, console TCP/USB)** :
```
auth <token>
set bat_crit_v 6.4
conf save          # persiste en flash (secteur 0x1F0000, core1 parkÃ© pendant l'Ã©criture)
get bat_crit_v     # -> cfg bat_crit_v 6.4
status             # lockout=1 si bat < 6.4 V
```
âš ï¸ Ne JAMAIS flasher (OTA/BOOTSEL) sous 6,4 V (GUIDE Â§3.1).

---

## 4. TÃ¢che 1.3 â€” Token par dÃ©faut placeholder

**Fichier modifiÃ©** : `github/firmware_c/src/config.h`
```c
#define ROVER_TOKEN     "ASTRA-SET-PROD-TOKEN-HERE"   // PHASE1 [1.3] PLACEHOLDER, pas un secret
```
(la copie publique contenait dÃ©jÃ  `***REMOVED***` ; aucun vrai secret n'a Ã©tÃ© introduit).
Longueur 23 < `CFG_TOKEN_LEN`=64, `cfg_sane()` OK (token non vide).

**ProcÃ©dure `settoken` (runtime, dÃ¨s le 1er boot du nouveau firmware)** :
```
auth ASTRA-SET-PROD-TOKEN-HERE     # token placeholder du build frais
settoken <TOKEN_PROD>              # RAM + flash
conf save                          # persistance secteur 0x1F0000
# puis se reconnecter : auth <TOKEN_PROD>
```
Rappel : lockout anti-bruteforce 5 Ã©checs â†’ 60 s (`err lockout <s>`), partagÃ© TCP/BLE.

---

## 5. TÃ¢che 1.4 â€” Bug N1 : gardes sur `cyw43_arch_poll()`

**Constat** : `cyw43_is_up()` n'existe PAS dans le SDK local (`C:\pico-sdk`, vÃ©rifiÃ©) ;
le projet utilise son propre flag global `bool cyw43_up` (`wifi.c`, `extern` dans `wifi.h`),
posÃ© Ã  `false` par `wifi_hard_recover()` aprÃ¨s `cyw43_arch_deinit()`. C'est ce flag qui est
utilisÃ© comme garde partout ailleurs (`net.c`, `power.c`, `tls.c`, `cfgstore.c`) â†’ la garde
ajoutÃ©e est `if (cyw43_up)`, cohÃ©rente avec le code existant.

**Les 3 sites** (tous dans `wifi.c` ; `net.c` Ã©tait dÃ©jÃ  entiÃ¨rement gardÃ© â€” 5 appels, vÃ©rifiÃ©) :
1. `wifi_scan_run()` â€” 3 expressions d'appel (boucle scan, boucle drain timeout, boucle finale) ;
2. `wifi_ap_start()` â€” boucle de pompage x200 ;
3. `wifi_keepalive()` â€” 2 boucles (avant `watchdog_reboot`, aprÃ¨s `cyw43_arch_disable_sta_mode()`).

**ScÃ©nario du bug** : si `wifi_hard_recover()` Ã©choue Ã  rÃ©-initialiser le CYW43
(`cyw43_up = false`, async_context dÃ©truit), la boucle principale continue d'appeler
`wifi_keepalive()` â†’ `cyw43_arch_poll()` sur un contexte nul â†’ **HardFault**. Idem pendant
la fenÃªtre deinitâ†’reinit. Les 6 expressions d'appel de `wifi.c` sont maintenant gardÃ©es
`if (cyw43_up) cyw43_arch_poll();   // PHASE1 [1.4] garde N1`.

Hors pÃ©rimÃ¨tre dÃ©clarÃ© mais notÃ© : `sensors.c`, `odo.c`, `macro.c`, `ota.c`, `blackbox.c`,
`main.c` ont aussi des poll non gardÃ©s, dans des contextes oÃ¹ le lien est actif par
construction (boucle principale post-init, ou opÃ©ration nÃ©cessitant dÃ©jÃ  une connexion TCP).
Une sweep globale de la mÃªme garde reste possible en chantier ultÃ©rieur (liste pour le backlog).

---

## 6. TÃ¢che 1.5 â€” Tests de robustesse rÃ©seau

**LivrÃ©** : `tests_robustesse/test_robustesse.py`
- **Mode simulation (dÃ©faut, sans matÃ©riel)** : faux rover TCP local fidÃ¨le au protocole
  (`hello`/`auth`/`pong`/`status`/`err lockout`â€¦) avec pertes scriptÃ©es et latence, testÃ©
  contre le vrai `ConnWatchdog` :
  - T1 perte WiFi â†’ reconnexion auto + heartbeat repart âœ…
  - T2 commande pendant la perte â†’ file puis rejouÃ©e ; consigne `move` â†’ refusÃ©e, jamais rejouÃ©e, `stop` Ã©mis âœ…
  - T3 `--no-queue` â†’ Ã©chec propre immÃ©diat âœ…
  - T4 latence 300 ms (CGNAT/DERP) â†’ lien tenu, RTT max mesurÃ© 301 ms âœ…
  - T5 mauvais token â†’ `err auth`, pas de bruteforce (max-retry bornÃ©) âœ…
  - T6 3 cycles perte/reco â†’ 4 connexions, dispo mesurÃ©e âœ…
  - T7 `bat_crit` actif â†’ `move` â†’ `err lockout` remontÃ© âœ…
- **Mode rÃ©el** : `py tests_robustesse\test_robustesse.py --host 10.194.178.52 --token $env:ROVER_TOKEN`
  (ou `--host <IP-TEL-TAILSCALE>` via tailnet) â†’ R1 auth + 10 ping (RTT min/moy/max/gigue) + `status` + `stop` ;
  R2 perte cÃ´tÃ© client â†’ le rover accepte un nouveau client.

**RÃ©sultat d'exÃ©cution (2026-12-07)** : `py -3.12 tests_robustesse\test_robustesse.py` â†’ **7/7 PASS, exit 0**.

---

## 7. Build firmware (toolchain disponible : `C:\pico-sdk`, `C:\tools`)

`build.ps1` du dÃ©pÃ´t `github/` pointe vers l'ancien chemin `_work\p-logbox` (absent ici) :
le build a Ã©tÃ© lancÃ© **directement sur `github/firmware_c`** avec les mÃªmes flags
(cmake Ninja, `PICO_BOARD=pico_w`, `PICO_SDK_PATH=C:/pico-sdk`, `PICO_NO_PICOTOOL=1`,
CC/CXX mingw + `-include cstdint` pour pioasm, `PICO_STDIO_USB=ON`).

| Build | RÃ©sultat | Taille .bin | Warnings |
|---|---|---|---|
| `build_baseline` (avant modifs) | ninja exit 0 | 493 600 o | 7 (prÃ©existants) |
| `build_phase1` (aprÃ¨s modifs) | **ninja exit 0** | **493 704 o** (+104 o) | **7 = identiques, aucun dans cfgstore.c/wifi.c/config.h** |

493 704 o < `SLOT_B_MAX` 520 192 o â†’ **build valide pour l'OTA slot B**. âœ… Le build existant n'est pas cassÃ©.

---

## 8. Fichiers modifiÃ©s / crÃ©Ã©s

| Fichier | Action |
|---|---|
| `github/firmware_c/src/cfgstore.c` | modifiÃ© (1.2 : `bat_crit_v = 6.4f` + commentaire) |
| `github/firmware_c/src/config.h` | modifiÃ© (1.2 macro 6,4 f ; 1.3 `ROVER_TOKEN` placeholder + doc settoken) |
| `github/firmware_c/src/wifi.c` | modifiÃ© (1.4 : 6 gardes `if (cyw43_up)` sur 3 sites) |
| `github/firmware_c/build_baseline/`, `build_phase1/` | crÃ©Ã©s (artefacts de vÃ©rification, non poussÃ©s) |
| `infra/pc/conn_watchdog.py` | crÃ©Ã© (1.1 PoC) |
| `tests_robustesse/test_robustesse.py` | crÃ©Ã© (1.5) |
| `PHASE1_4G_RAPPORT.md` | crÃ©Ã© (1.1 comparatif) |
| `PHASE1_RAPPORT.md` | crÃ©Ã© (ce rapport) |

`reste/` : **untouchÃ©**. Aucun push GitHub. `net.c` : vÃ©rifiÃ©, aucune modif nÃ©cessaire (dÃ©jÃ  gardÃ©).

---

## 9. Reste Ã  faire (hors livraison code, actions matÃ©rielles Ã  valider)

1. **Flasher** le build `build_phase1` par BOOTSEL + USB (`flash_watcher3.ps1`) â€” PAS fait ici (pas d'action matÃ©rielle autorisÃ©e).
2. Sur le rover flashÃ© : `set bat_crit_v 6.4` + `conf save` ; `settoken <PROD>` + `conf save` (procÃ©dures Â§3/Â§4).
3. Lancer les tests en mode rÃ©el : `py tests_robustesse\test_robustesse.py --host <IP-TEL-TAILSCALE>` (tailnet) puis `--host <IP-VPS>` (frp).
4. Point d'attention : le token par dÃ©faut cÃ´tÃ© **clients** (`infra/pc/relay_check.py` `TOKEN_DEFAUT`, `app/rover_conn.json`) pointe encore l'ancien placeholder â€” Ã  aligner via `ROVER_TOKEN` au dÃ©ploiement (hors pÃ©rimÃ¨tre 1.3, laissÃ© tel quel pour ne rien casser).
5. Backlog : sweep globale des gardes `cyw43_up` (fichiers listÃ©s Â§5), option 4G en Phase 4+ (voir `PHASE1_4G_RAPPORT.md`), puis Phase 2 (carte 2Dâ€¦).

**CritÃ¨re de sortie Phase 1** : atteint cÃ´tÃ© logiciel (watchdog + tests + durcissements + build OK) ; la dispo H24 rÃ©elle se mesurera aprÃ¨s flash + `settoken`/`bat_crit_v` en prod (KPI > 99 %/h, RTT < 50 ms tailnet direct).
