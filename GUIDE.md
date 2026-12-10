# 🤖 GUIDE ULTRA-DÉTAILLÉ — Projet Astra-Rover

> **Le seul fichier de documentation du projet.** Tout ce qui était avant dans les
> README.md / CALIBRAGE.md / RAPPORT_CODE.md / rapports d'agents est fusionné ici.
> Date de consolidation : session de nettoyage complet. Firmware de référence : **build 1415**.

---

## 0. Sommaire

1. [Vue d'ensemble](#1-vue-densemble)
2. [Arborescence](#2-arborescence)
3. [Règles de sécurité](#3-règles-de-sécurité-à-ne-jamais-transgresser)
4. [État actuel du rover](#4-état-actuel-du-rover-build-1415-flashé)
5. [Matériel, brochage et pièges](#5-matériel-brochage-et-pièges-ex-calibragemd)
6. [Firmware C — architecture](#6-firmware-c-build-1415--architecture)
7. [Rapport code ligne par ligne](#7-rapport-code--ligne-par-ligne-ex-rapport_codemdb-build-1415) — §7.5 à §7.9 : **liste complète de chaque fonction, repliable (cliquer pour déplier)**
8. [Connexion depuis Internet](#8-connexion-depuis-internet-ex-infraconnexion_internetmd)
9. [Application PC](#9-application-pc-app--rover_app-py)
10. [Webapp GitHub Pages](#10-webapp-github-pages)
11. [Application Android](#11-application-android-tête-du-robot-android)
12. [Vidéo téléphone → PC](#12-vidéo-téléphone--pc-intégrée)
13. [Tests, revues et historique](#13-tests-revues-et-historique-résultats-clés)
14. [Repos GitHub & push](#14-repos-github--procédure-de-push)
15. [Checklist flash / rollback](#15-checklist-flash--rollback)
16. [Diagramme UML](#16-diagramme-uml-du-rover-app--firmware)

> **Comment lire ce guide** : §1–6 = contexte et utilisation rapide. §7 = référence exhaustive du code
> (chaque fonction décrite, triée par ligne — listes repliées pour ne pas noyer la lecture).
> §8–12 = les 4 applications. §13–15 = historique, repos, procédures. §16 = diagrammes UML.

---

## 1. Vue d'ensemble

Rover Astra = **Raspberry Pi Pico W** + driver moteurs **Yahboom Quad-MD** (STM32F103, I2C 0x26)
+ IMU **MPU-6050** + ultrason **SRF05** sur servo **SG90**. Roues mecanum 4×.

Pilotagemulti-canal : **TCP 4242** (texte, auth token), **HTTP 8080** (webapp, `?token=`),
**TLS 4243** (option build), **BLE NUS « AstraRover »**, **console USB CDC**.
<<<<<<< Updated upstream
Chaîne de connexion actuelle : **PC (<PC>) → Tailscale → Téléphone Android (<TEL>, hotspot « RoverPC ») → Rover (<IP-ROVER-LOCAL>)**.
=======
Chaîne de connexion actuelle : **PC (victus-hugo) → Tailscale → Téléphone Android (a37-de-hugo, hotspot « RoverPC ») → Rover (10.194.178.52)**.
>>>>>>> Stashed changes

Applications de contrôle : **app PC tkinter** (`app/rover_app.py`), **webapp GitHub Pages**
(https://hugo-pineau.github.io/Astra-Rover/), **app Android « tête de robot »** (`android/`).

---

## 2. Arborescence

```
Astra-Rover/
├── GUIDE.md                 ← CE FICHIER (unique doc du projet)
├── github/                  ← arbre à pousser sur GitHub (dépollué, secrets ***REMOVED***)
│   ├── firmware_c/          ← source firmware C (build 1415) : src/, diag/, CMakeLists, build.ps1, make_uf2.py
│   ├── tools/               ← sign_ota.py, ed25519_pure.py, gen_cert.py…
│   ├── webapp/              ← index.html → GitHub Pages (repo public Hugo-Pineau/Astra-Rover)
│   ├── client_pc.py, client_ble.py, ota_flash.py, docs/, .gitignore
├── app/                     ← application desktop Python (tkinter)
│   ├── rover_app.py         ← lancer : py app\rover_app.py   (pages: conduite/moteurs/capteurs/vidéo/console)
│   ├── rover_ui_theme.py, rover_ui_layout.py, rover_widget.py (+ rover_widgets.py alias)
│   ├── rover_conn.py / rover_conn.json   ← profils de connexion local/relais/tailnet
│   ├── rover_calib.json     ← calibration dérive (voir §9.3)
│   └── client_pc.py
├── android/                 ← appli Android « tête de robot » (Kotlin, build_apk.bat)
├── infra/                   ← lien PC→Internet→téléphone→rover (tailscale/, frp/, pc/relay_check.py)
└── reste/                   ← LOCAL UNIQUEMENT — ne JAMAIS pousser (secrets réels, clés, UF2)
    ├── source-integration2/ ← source complète NON dépolluée = build 1415 flashé
    ├── firmwares/           ← UF2/bin : BUILD1415 (flashé) + BUILD1397_rollback (secours BOOTSEL)
    └── outils/              ← flash_watcher3.ps1 (flash USB supervisé), scripts
```

> Depuis le nettoyage Phase 1 (§17, 2026-12-07) : `android/`, `github/webapp/` et `infra/frp/`
> sont déplacés dans `_hors_phase1/` (voir §17 pour restaurer).

**Règle d'or des dossiers** : `github/` seul va sur GitHub. `reste/` contient les vrais
secrets (WiFi, token, clé Ed25519) — jamais de push, jamais de partage.

---

## 3. Règles de sécurité (à ne jamais transgresser)

1. **Flash = BOOTSEL + câble USB uniquement.** Ne JAMAIS faire d'OTA WiFi si batterie < 6,4 V
   (la flash écrit pendant que core1 tourne → brick si l'alim lâche). `bootloader` (TCP)
   = BOOTSEL à distance, puis flasher en USB via `reste/outils/flash_watcher3.ps1`.
2. **OTA WiFi = signée uniquement** : `flashs <len> <sig_hex>` (Ed25519), `flash` brut →
   `err need_sign` tant que `ota_allow_unsigned=0`.
<<<<<<< Updated upstream
3. **Token obligatoire** sur TCP/TLS/BLE/HTTP. Changer le défaut `ASTRA-SET-PROD-TOKEN-HERE` :
=======
3. **Token obligatoire** sur TCP/TLS/BLE/HTTP. Changer le défaut `ASTRA-CHANGE-ME-7f3d9a2c` :
>>>>>>> Stashed changes
   `auth <actuel>` → `settoken <nouveau>` → `conf save`. Lockout anti-bruteforce : 5 échecs → 60 s.
4. **Batterie 2S LiPo** : 6,0 V = vide, < 6,4 V = danger de décharge profonde. Une batterie à
   4,0 V a déjà été constatée → **charger avant toute conduite**. `bat_crit_v` est actuellement
   à **0 (lockout désactivé)** — à remettre à 6.4 (`set bat_crit_v 6.4` + `conf save`) pour protéger la batterie.
5. Commandes à risque (`reboot`, `bootloader`, `flashs`) : double confirmation côté appli.
6. Le rover s'arrête seul : dead-man 3 s (plus de consigne = stop), client inactif 60 s →
   déconnexion + stop, perte de client → stop, BOOTSEL maintenu > 2 s → e-stop.
7. Ne jamais pousser : `reste/`, les `*.pem` / `ota_dev_key.txt`, les `*.uf2`, la source non dépolluée.
8. Un seul client TCP à la fois sur le rover.

---

## 4. État actuel du rover (build 1415, flashé)

| Élément | Valeur |
|---|---|
| Firmware | build 1415 (CORS webapp + `rssi`/`lockout` dans `/status.json`) — `diag ota_code=0` = boot normal |
<<<<<<< Updated upstream
| WiFi | **RoverPC** (hotspot du PC/téléphone), mdp `***REMOVED***` — seule entrée de la liste WiFi |
| IP rover | **<IP-ROVER-LOCAL>** (hotspot RoverPC 10.194.178.x) — aussi `astra-rover.local` (mDNS) |
| IP téléphone (Tailscale) | **<IP-TAILSCALE>** (`<TEL>`) — hotspot RoverPC dessus |
| IP PC (Tailscale) | **<IP-TAILSCALE>** (`<PC>`) — annonce la route <IP-ROVER-LOCAL>/24 |
| Ports | TCP **4242**, HTTP **8080**, TLS 4243 (build C only), BLE NUS, MJPEG tel **8081** |
| Token | `ASTRA-SET-PROD-TOKEN-HERE` (défaut — à changer) |
| Conf flash actuelle | `bat_crit_v=0.00`, `tilt_threshold_g=5.00` (lockouts désactivés), `ota_allow_unsigned=0`, `powersave off`, wifi = RoverPC seul, CFG_VERSION=3 |
| `status` typique | `uptime_s=… wifi=sta ssid=RoverPC ip=<IP-ROVER-LOCAL> rssi=-45 bat=… temp_c=… tilt=0 lockout=0 ota=none vbus=1 pm=off` |

**Chaîne réseau** : PC →(Tailscale WireGuard)→ Téléphone →(hotspot RoverPC)→ Rover.
`tailscale ping <IP-ROVER-LOCAL>` doit répondre depuis PC et téléphone. Le sens PC→téléphone
=======
| WiFi | **RoverPC** (hotspot du PC/téléphone), mdp `rover1234` — seule entrée de la liste WiFi |
| IP rover | **10.194.178.52** (hotspot RoverPC 10.194.178.x) — aussi `astra-rover.local` (mDNS) |
| IP téléphone (Tailscale) | **100.75.57.23** (`a37-de-hugo`) — hotspot RoverPC dessus |
| IP PC (Tailscale) | **100.88.201.6** (`victus-hugo`) — annonce la route 10.194.178.0/24 |
| Ports | TCP **4242**, HTTP **8080**, TLS 4243 (build C only), BLE NUS, MJPEG tel **8081** |
| Token | `ASTRA-CHANGE-ME-7f3d9a2c` (défaut — à changer) |
| Conf flash actuelle | `bat_crit_v=0.00`, `tilt_threshold_g=5.00` (lockouts désactivés), `ota_allow_unsigned=0`, `powersave off`, wifi = RoverPC seul, CFG_VERSION=3 |
| `status` typique | `uptime_s=… wifi=sta ssid=RoverPC ip=10.194.178.52 rssi=-45 bat=… temp_c=… tilt=0 lockout=0 ota=none vbus=1 pm=off` |

**Chaîne réseau** : PC →(Tailscale WireGuard)→ Téléphone →(hotspot RoverPC)→ Rover.
`tailscale ping 10.194.178.52` doit répondre depuis PC et téléphone. Le sens PC→téléphone
>>>>>>> Stashed changes
en entrée est filtré (pare-feu Android) : d'où la **vidéo en PUSH** téléphone→PC (§12).

---

## 5. Matériel, brochage et pièges (ex-CALIBRAGE.md)

| Élément | Référence | Bus / broches | Adresse |
|---|---|---|---|
| Carte | Raspberry Pi Pico W | — | — |
| Driver moteurs + encodeurs | Yahboom Quad-MD (STM32F103RCT6) | **I2C0 : SDA=GP4, SCL=GP5** | **0x26** |
| IMU | MPU-6050 (gyro seul, pas de magnéto) | I2C1 : SDA=GP6, SCL=GP7 | 0x68 |
| Ultrason SRF05 | Trig GP16, Echo GP17 | — | — |
| Servo SG90 | PWM 50 Hz | GP22 | — |

⚠️ Ne PAS utiliser GP0/GP1 ni l'adresse 0x08 (hypothèses initiales fausses). Ne pas utiliser
GP3/GP15 comme bouton (tirées à 0 en permanence). Bouton = **BOOTSEL** (`rp2.bootsel_button()`,
logique inversée : relâché = 0).

**Protocole I2C driver Yahboom (0x26)** : pull-ups internes + **10 kHz** obligatoires
(à 400 kHz sans pull-ups externes → `EIO`). Registre vitesse **`0x06`** : 8 octets =
4 moteurs × int16 **big-endian**, plage −1000…+1000. Registre encodeurs `0x20+`
(45×13 imp/tour, roue 68 mm). Toujours alimenter la carte driver séparément (borne DC IN).

**Canaux → roues** : octet 0-1 = M1 = arrière gauche, 2-3 = M2 = avant gauche,
4-5 = M3 = arrière droit, 6-7 = M4 = avant droit.
**Signes constatés** : `avancer` = vitesses **négatives** ; `translater_droite = (v,-v,-v,v)` ;
`tourner_droite = (v,v,-v,-v)`. VITESSE_MAX pratique = 900. Symptôme « carré = escalier »
= signe de drift inversé.

**Pièges résolus** : EIO I2C → pull-ups + 10 kHz ; scan vide → batterie < 6,4 V (buck HW-316E
ne sort plus 5 V) ; moteurs muets → mauvais registre (0x06, 8 octets) ou alim driver absente ;
freeze WiFi CYW43 → power-save du chip (fix : PM off, d'où `powersave off` par défaut) ;
brownout → condensateur 1000 µF VSYS-GND.

---

## 6. Firmware C (build 1415) — architecture

- **core1** : boucle moteurs 100 Hz (I2C0 0x26), rampe, dead-man 3 s, anti-patinage (encodeurs),
  **parké EN RAM pendant TOUTE écriture flash** (OTA/config/blackbox/macros).
- **core0** : WiFi STA WPA2 (scan + join, reconnexion auto, fallback AP `RoverAP`),
  serveur TCP 4242 + TLS 4243 (option) + BLE NUS + console USB CDC, HTTP 8080, mDNS
  `astra-rover.local` + `_rover._tcp`, watchdog 8 s.
- **Sécurité** : auth token obligatoire TCP/TLS/BLE (lockout 5 échecs/60 s partagé,
  rate-limit 20 cmd/s/canal), stop à la perte du client, clamp moteurs ±3600,
  anti-collision ultrason (`err obstacle` sur `move`/`mot`/`go` si < 25 cm).

### 6.1 Canaux de commande (même protocole texte, lignes `\n`)

| Canal | Comment | Auth |
|---|---|---|
| TCP 4242 | `client_pc.py --host … --token …` | oui (`auth <token>` 1re ligne) |
| TLS 4243 (`-DROVER_TLS=ON`) | `client_pc.py --tls [--cacert …]` | oui (cert auto-signé embarqué) |
| BLE NUS `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`, annonce « AstraRover » | `client_ble.py` (bleak) | oui ; `flash`/`bootloader` refusés (`err no_ota_bt`) |
| Console USB CDC (COMx) | terminal série (.NET SerialPort, DtrEnable — pyserial cassé ici) | non (physique) |
| HTTP 8080 | navigateur, `?token=` sur chaque requête (403 sinon), CORS `*` (build ≥1415) | oui |

### 6.2 Protocole texte (TCP/TLS/BLE/USB)

| Envoi | Réponse |
|---|---|
| `auth <token>` | `ok auth` (5 échecs → `err lockout 60` + drop) |
| `help` / `ping` | liste / `pong` |
| `stop` | consigne 0 + canaux I2C à 0 immédiat |
| `speed [15..40]` | clamp cfg.speed_min..speed_max |
| `move vx vy w` | mecanum [-100..100] (`err obstacle` / `err lockout`) |
| `mot m1 m2 m3 m4` | canaux directs [-3600..3600] |
| `telemetry 1\|0` | flux `tl <t_us> c0..c3 ax ay az gx gy gz seq vbat temp` / 50 ms |
| `imu` / `dist` / `bat` | lectures capteurs |
| `scan` / `scan_start` / `scan_stop` | 19× `pt <angle> <cm\|None>` |
| `pinscan` / `i2csc` / `i2cr <adr> <reg> [len]` | diagnostic bus I2C |
| `bias` | calibration gyro au repos ~10 s |
| `diag` | `wd=… ota_code=… magic=… len=… crc=… slotB_crc=… match=…` |
| `status` | `status uptime_s=… wifi=… ssid=… ip=… rssi=… bat=… temp_c=… tilt=… lockout=… ota=… vbus=… pm=…` |
| `odo [reset]` / `go <m>` / `turn <deg>` / `stall` | odométrie encodeurs Yahboom |
| `time` | RTC/SNTP |
| `log start\|stop\|status\|dump\|erase` | black box flash (ring 0x1E0000, 15 secteurs) |
| `rec <nom>` / `rec stop` / `play <nom>` / `macro list\|del\|save\|load\|erase` | macros (RAM 4×256 cmd, flash 0x1EF000) |
| `settoken <t>` | token RAM + flash |
| `wifi list\|add <ssid> <pass>\|del <ssid>` | table WiFi flash |
| `set <cle> <v>` | `speed_min/speed_max/bat_warn_v/bat_crit_v/tilt_threshold_g/anti_patinage/powersave/powersave_auto/ota_allow_unsigned` |
| `get [cle]` / `conf save\|reset` | dump cfg / persistance secteur 0x1F0000 (CFG_VERSION=3) |
| `powersave off\|min\|perf` / `sleep <s>` | basse conso (opt-in, défaut off — freezes CYW43 connus) |
| `reboot` / `bootloader` | reboot (applique OTA) / BOOTSEL (flash USB) |
| `flash <len>` | OTA non signée → `err need_sign` si clé embarquée + `ota_allow_unsigned=0` |
| `flashs <len> <sig_hex 128>` | **OTA signée Ed25519** : pass 1 hash SHA-512 seul (0 écriture), verify **avant** erase slot B, `ko badsig` = slot B intact |

En fond : `warn bat_low <V>`, `warn bat_crit <V>` (stop + lockout, hystérésis 6,8/7,0 V),
`warn tilt`, `warn stall` ; tant que `lockout=1`, `move`/`mot` → `err lockout`.

### 6.3 HTTP 8080

`GET /` (page pilotage) · `/move?vx=&vy=&w=` · `/stop` · `/speed?p=` ·
`/status.json` (`{"ok","bat","imu","ip","ssid","mode","uptime_s","fw","rssi","lockout"}`) ·
`/help` · preflight `OPTIONS → 204` + `Access-Control-Allow-Origin: *`. `Connection: close`.

### 6.4 Layout flash 2 Mo

| Offset | Taille | Contenu |
|---|---|---|
| 0x000000 | 512 Ko | slot A = firmware actif |
| 0x080000 | 512 Ko | slot BK = backup anti-brick |
| 0x100000 | 508 Ko (SLOT_B_MAX 0x7F000) | slot B = OTA |
| 0x1E0000..0x1EEFFF | 60 Ko | black box (ring 15 secteurs) |
| 0x1EF000 | 4 Ko | macros persistées |
| 0x1F0000 | 4 Ko | config (cfgstore, CFG_VERSION=3) |
| 0x1F1000..0x1F2FFF | 8 Ko | TLV btstack (bonding BLE) |
| 0x1FE000 / 0x1FF000 | 4 Ko ×2 | meta OTA backup / courante |

### 6.5 Build (toolchain portable C:\tools, SDK C:/pico-sdk)

```powershell
$env:PICO_SDK_PATH='C:\pico-sdk'
cd reste\source-integration2\integration2\firmware_c   # source réelle (secrets)
build.ps1                                                # cmake -B build -G Ninja + ninja, PICO_BOARD=pico_w
py make_uf2.py --from-bin build\rover_fw.bin             # endMagic 0x0AB16F30 OBLIGATOIRE
py make_uf2.py --check build\rover_fw.uf2
```

Matrice de builds (integration2) : **A** défaut (BLE ON, TLS OFF) = build OTA de référence ;
**B** `-DROVER_BLE=OFF` ; **C** `-DROVER_TLS=ON -DROVER_BLE=OFF` (seul build TLS déployable par
OTA, < SLOT_B_MAX) ; **D** TLS+BLE = compile mais > SLOT_B_MAX → jamais par OTA.
Tailles mesurées : A 493 376 o, B 434 224 o, C 493 552 o, D 552 696 o (limite 520 192 o).

### 6.6 Flash (BOOTSEL + USB) et rollback

1. `bootloader` (TCP) ou BOOTSEL physique + replug → lecteur `RPI-RP2`.
2. Lancer `reste\outils\flash_watcher3.ps1 -uf2 <fichier.uf2>` (surveille le montage, copie,
   attend la disparition du fichier = flash consommée).
3. Rebrancher sans BOOTSEL, attendre le retour WiFi, check read-only : `auth`/`ping`/`status`/`bat`.
4. **Rollback** : `reste/firmwares/rover_fw_BUILD1397_rollback.uf2` (même procédure).
5. `diag/` = firmware de diagnostic du bring-up CYW43 (watchdog armé avant tout, stades en
   `scratch[0]`, heartbeat 1 s, isole `cyw43_arch_init()` vs `enable_ap_mode()`) — utile si brick.

### 6.7 Outils PC (dans github/tools/)

- `sign_ota.py rover_fw.bin --key-file ota_dev_key.txt` → sig hex (Ed25519 pur Python RFC 8032, stdlib)
- `ota_flash.py <ip> rover_fw.bin --sign-key-file …` → OTA signée 2 passes
- `gen_cert.py` → cert TLS auto-signé ; `make_uf2.py --from-bin/--check/--fix`
- ⚠️ `ota_dev_key.txt` = clé de **DEV** — remplacer par la paire de prod (`sign_ota.py --keygen`)
  avant toute exposition publique.

---

## 7. Rapport code — ligne par ligne (ex-RAPPORT_CODE.md, build 1415)

Chemin d'une commande « avancer » : `rover_app.py L1466 key_down → L1445 send_move → L1138 send →
TCP:4242 → net.c L540 "move" → motors.c L132 move_set → I2C0 0x26 → driver → moteurs`.

> **§7.1–7.4 = vue d'ensemble (fonctions clés). §7.5–7.9 = référence COMPLÈTE : chaque fonction/def
> de chaque fichier, triée par numéro de ligne, avec sa description (extraite du code source).**

### 7.1 Firmware `reste/source-integration2/integration2/firmware_c/src/`

**net.c** (dispatch texte, trié par ligne) : L486 `auth` (+lockout 5 échecs/60 s) · L515 `ping` ·
L519 `stop` · L524 `speed` (clamp 15..40) · **L540 `move vx vy w`** (gardes lockout/obstacle) ·
L570 `mot` · L600 `telemetry` (flux `tl` 15 champs) · L607 `pinscan` · L614 `bat` · L637 `bias` ·
L641 `imu` · L649 `dist` · L653-657 `scan*` · L659 `diag` · L662 `status` (avec rssi/lockout/vbus/pm) ·
L666 `odo` · L681 `go <m>` · L696 `turn <deg>` · L707 `stall` · L713 `time` · L720 `log` ·
L749 `rec` · L771 `play` · L780 `macro` · L807 `settoken` · L816 `wifi list/add/del` ·
L839 `set` · L899 `get` · L960 `conf save/reset` · L973 `powersave` · L994 `sleep` ·
L1018 `reboot` · L1021 `bootloader` (reset_usb_boot) · L1024 `flash` (`err need_sign`) ·
L1041 `flashs <len> <sig>` (OTA signée).

**motors.c** : L100 `moteurs_write` (clamp ±3600 + I2C0, mutex) · L120 `moteurs_stop` ·
**L132 `move_set(vx,vy,w)`** (matrice inverse mecanum) · L151 `lire_batterie_v` (ADC) ·
L171 `core1_spin` en RAM (park pendant flash) · L179 boucle core1 100 Hz · L250 dead-man 3 s.

**httpd_min.c** (patch CORS build 1415) : L72 `Access-Control-Allow-Origin: *` · L199 `/status.json`
(avec rssi+lockout) · L211 403 sans token · L219 `/move` · L325/L402 `OPTIONS → 204`.

<<<<<<< Updated upstream
**Autres** : `wifi.c` L17-24 tables SSID/pass (RoverPC/***REMOVED*** dans la copie privée) ·
=======
**Autres** : `wifi.c` L17-24 tables SSID/pass (RoverPC/rover1234 dans la copie privée) ·
>>>>>>> Stashed changes
`ota.c` L260 `ota_verify_sig` (Ed25519, fonctions OTA en RAM 0x2000xxxx) · `alerts.c` L43-44
seuils bat/tilt + lockout · `cfgstore.h` L31 `CFG_VERSION=3` · `sensors.c` (MPU-6050 + SRF05 +
servo + anti-collision, inchangé) · `ble.c` NUS + auth, OTA refusée · `power.c` (powersave/sleep/vbus).

### 7.2 App PC `app/rover_app.py`

L75-262 `class Rover` (TCP 4242, L110 handshake `auth`, L248 `send`) · L293 `MjpegReader` (pull) ·
**L354 `PushReader`** (écoute :9090, reçoit le flux poussé par le tel) · L451 `Mapper` (pose HUD/pivot) ·
L895 `App.send` · L923 `connect` · L999 `poll_status` · L1139 `compute_move` ·
**L1149 `send_move`** (correction de dérive L428/429 depuis `rover_calib.json`, puis `send("move …")`) ·
L1161/L1174 `key_down`/`key_up` (ZQSD maintenues) · L1197 `full_stop` (STOP géant / ESPACE) ·
L1229 `video_start` (pull) · L1267 `video_push` (réception :9090).

Fichiers UI : `rover_ui_theme.py` (palette sombre), `rover_ui_layout.py` (TopBar/Sidebar/Card),
`rover_widget(s).py` (RoundButton, jauges), `rover_conn.py` (profils local/relais/tailnet).

### 7.3 Webapp `github/webapp/index.html`

L233 `saveCfg` (IP+token en localStorage, `base=http://<ip>:8080`) · L267 `api()` → `fetch(...?token=)` ·
L276 `connect()` → `/status.json` · L312 polling 2 Hz · L322-372 joystick tactile (vx,vy) + boutons ⟲⟳ ·
**L383 envoi `/move` à 20 Hz (50 ms) tant que actif** · L396 dead-man client (stop si pas d'ACK 1,5 s) ·
L401 STOP géant → `/stop` · L415 slider vitesse → `/speed?p=`.

### 7.4 App Android `android/app/src/main/java/com/astrarover/app/`

**MainActivity.kt** : onglet 1 = visage (paysage), onglet 2 = contrôles **portrait** avec
2 joysticks (gauche = vx,vy déplacement ; droit = w pivot) + STOP géant + slider vitesse + PUSH vidéo ;
boucle 20 Hz → `link.move(vx,vy,w)`. **RoverLink.kt** : L27-36 `connect()` (Socket 4242 +
`auth` 1re ligne), L86 `move`, L87 `stop`, L88 `speed`. **MjpegServer.kt** : L24-47 `startPush()`
(**push** vers le PC, ~15 fps), L50-108 serveur pull `:8081` (plan B). **FaceView.kt** :
états (IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR), yeux qui suivent (`lookX/lookY`), clignement,
bouche selon état, boucle 16 ms.

---

### 7.5 App PC — `app/rover_app.py` : TOUTES les fonctions (triées par ligne)

<details>
<summary>📋 <b>rover_app.py — liste complète des 84 fonctions (code nettoyé)</b> — cliquer pour déplier</summary>


**▸ `class Rover` — connexion TCP, threads, keepalive (L75–L262)**
- L75 `class Rover` — Connexion TCP au rover avec thread lecteur, keepalive « ping » et reconnexion automatique.
- L89 `Rover.__init__(self, ip, log, port=PORT, token=None)` — Initialise la connexion, fait le handshake/auth puis lance les threads lecteur et pinger.
- L110 `Rover._handshake(self)` — Connecte la socket, lit la bannière « hello » et envoie « auth <token> ».
- L138 `Rover._readline_direct(self, s, timeout)` — Lit une ligne en direct sur la socket (réservé au handshake).
- L156 `Rover._mark_lost(self, raison)` — Marque le lien perdu, ferme la socket et dépose l'événement `__lost__`.
- L169 `Rover._reader(self)` — Thread de lecture : reçoit les octets, découpe les lignes et les pousse dans la file `q`.
- L193 `Rover._reconnect(self)` — Retente la connexion avec backoff (1 → 5 s) jusqu'au rétablissement du lien.
- L209 `Rover._pinger(self)` — Thread keepalive envoyant « ping » toutes les `PING_EVERY_S` secondes.
- L216 `Rover.line(self, t=3.0)` — Attend et retourne la prochaine ligne reçue (ou `None`).
- L231 `Rover.lines(self, t=3.0)` — Attend et retourne toutes les lignes reçues pendant `t` secondes.
- L248 `Rover.send(self, c, quiet=False)` — Envoie une commande texte au rover (loggée sauf si `quiet`).
- L262 `Rover.close(self)` — Arrêt propre : désactive la reconnexion, ferme et signale `__closed__`.

**▸ Vidéo (pull/push), calibration, `rot_rate_dps` (L279–L434)**
- L279 `_load_calib()` — Charge le fichier `rover_calib.json` (vmax, wmax, drift, rot_dps, etc.).
- L293 `class MjpegReader(threading.Thread)` — Thread lisant un flux MJPEG « pull » (HTTP) et gardant la dernière frame.
- L295 `MjpegReader.__init__(self, url, log)` — Initialise le lecteur MJPEG (url, log, frame courante, fps).
- L302 `MjpegReader.run(self)` — Boucle de lecture HTTP du flux multipart et extraction des frames JPEG.
- L347 `MjpegReader.stop(self)` — Demande l'arrêt du thread de lecture.
- L350 `MjpegReader.latest(self)` — Retourne la dernière frame JPEG reçue.
- L354 `class PushReader(threading.Thread)` — Thread recevant un flux MJPEG poussé par le téléphone sur un port local.
- L356 `PushReader.__init__(self, port, log)` — Initialise le récepteur push (port d'écoute, frame courante, fps).
- L363 `PushReader.run(self)` — Serveur TCP local attendant la connexion du téléphone et décodant les frames.
- L421 `PushReader.stop(self)` — Demande l'arrêt du récepteur push.
- L424 `PushReader.latest(self)` — Retourne la dernière frame reçue en mode push.
- L434 `rot_rate_dps(speed_pct)` — Taux de rotation réel (dps) à w=100 pour un `speed` donné, par interpolation de la table mesurée.

**▸ `class Mapper` — intégration pose (L451–L617)**
- L451 `class Mapper` — Intégration de pose (x, y, th) côté PC à partir des lignes « tl ».
- L452 `Mapper.__init__(self)` — Crée le mapper et appelle `reset()`.
- L455 `Mapper.reset(self)` — Réinitialise pose, trajectoire, biais gyro, batterie et compteurs de diagnostic.
- L480 `Mapper.feed_line(self, l, speed_pct=None)` — Parse une ligne « tl … » et délègue à `feed()`.
- L497 `Mapper._om_cmd(self, w, speed_pct)` — Convertit la consigne `w` en vitesse angulaire (rad/s) via la table de rotation.
- L503 `Mapper.feed(self, t_us, c, imu, speed_pct=None, seq=None, vbat=None, temp=None)` — Intègre une trame de télémétrie (dt, moteurs, IMU, ZUPT, glissement) et met à jour la pose.
- L617 `Mapper.pose_line(self)` — Retourne une ligne texte de la pose courante (x, y, th, slip, cap).

**▸ `class App` — shell, statut, log, connexion (L623–L1005)**
- L623 `class App` — Application Tkinter (tableau de bord) du rover.
- L624 `App.__init__(self, root)` — Construit la fenêtre, le shell, les 5 pages, les bindings clavier et lance `poll()`.
- L665 `App._card(self, parent, title='')` — Crée une card (layout custom ou `LabelFrame` ttk en fallback).
- L675 `App._set_status(self, widget, state)` — Colorie un label de statut (ok/warn/err/off) via le thème.
- L679 `App._set_led(self, state)` — Met à jour la LED de connexion (vert/rouge/gris).
- L692 `App.show_page(self, key)` — Affiche la page demandée de la sidebar.
- L699 `App._build_shell(self, root)` — Construit la coque (TopBar, Sidebar 5 vues, StatusBar) ou le notebook fallback.
- L825 `App._build_statusbar(self, root)` — Construit la barre haute/statut en mode fallback sans `rover_ui_layout`.
- L875 `App.log(self, m)` — Ajoute un message coloré au panneau de log de la console.
- L895 `App.send(self, c)` — Envoie une commande via `Rover` (ou log « non connecté »).
- L903 `App._on_profile_selected(self, * _)` — Callback de profil : préremplit l'adresse mémorisée du profil choisi.
- L915 `App._sauver_profil(self, host)` — Mémorise l'adresse utilisée dans le profil courant (`rover_conn.json`).
- L923 `App.connect(self)` — Lance la connexion en arrière-plan vers l'IP saisie.
- L937 `App._connect_worker(self, host, generation)` — Thread de connexion : crée l'objet `Rover` et dépose le résultat.
- L945 `App._traiter_connexion(self)` — Consomme le résultat de connexion (OK/erreur) dans le thread UI.
- L961 `App._connect_failed(self, host, e)` — Gère l'échec de connexion (log + état déconnecté).
- L968 `App._connect_ok(self, host, r)` — Valide la connexion : enregistre le profil, envoie `speed`/`telemetry` et lance `poll_status`.
- L986 `App.disconnect(self)` — Déconnecte : envoie `stop` + `telemetry 0`, ferme `Rover` et met à jour l'UI.
- L999 `App.poll_status(self)` — Boucle toutes les 2,5 s : demande `bat` et `status` au rover.

**▸ `class App` — conduite : ZQSD, dérive, pivot gyro, STOP (L1006–L1203)**
- L1006 `App.build_drive(self)` — Construit l'onglet Conduite (pavé ZQSD/AE, vitesse, pivots, jauges moteurs).
- L1027 `mk(row, col, label, key)` — Callback local de `build_drive` : crée un bouton du pavé fallback et le lie à `key_down`/`key_up`.
- L1068 `_set_pct(p=pct)` — Callback local de `build_drive` : fixe le slider de vitesse et envoie « speed p ».
- L1101 `App.pivot(self, deg)` — Lance une rotation one-shot de `deg` degrés en boucle fermée sur le gyro.
- L1118 `App._pivot_check(self)` — Vérifie toutes les 100 ms si le pivot a atteint sa cible, puis envoie `stop`.
- L1135 `App.on_speed(self, v)` — Callback du slider de vitesse : met à jour la variable et le label.
- L1139 `App.compute_move(self)` — Agrège les touches pressées en une consigne (vx, vy, w) clampée à ±100.
- L1149 `App.send_move(self, vx, vy, w)` — Envoie « move vx vy w » avec correction de dérive en ligne droite.
- L1161 `App.key_down(self, k)` — Appui touche : ajoute à `pressed` et envoie la consigne (ou STOP sur espace).
- L1174 `App.key_up(self, k)` — Relâchement touche : retire de `pressed` et renvoie la consigne ou `stop`.
- L1187 `App.on_key_press(self, e)` — Binding clavier global (ignore les champs de saisie).
- L1192 `App.on_key_release(self, e)` — Binding de relâchement global (ignore les champs de saisie).
- L1197 `App.full_stop(self)` — Arrêt d'urgence : vide `pressed`, envoie « stop » et affiche STOP.

**▸ `class App` — vidéo pull/push (L1205–L1275)**
- L1205 `App.build_video(self)` — Construit l'onglet Vidéo (URL MJPEG, start/stop, push, canvas).
- L1229 `App.video_start(self)` — Démarre le lecteur MJPEG pull sur l'URL saisie et lance le tick d'affichage.
- L1237 `App.video_stop(self)` — Arrête le lecteur vidéo et annule le tick d'affichage.
- L1246 `App._video_tick(self)` — Décode la dernière frame (PIL), la dessine, met à jour le fps puis replanifie (80 ms).
- L1267 `App.video_push(self)` — Démarre le mode push : récepteur MJPEG sur le port 9090.

**▸ `class App` — moteurs (L1276–L1380)**
- L1276 `App.build_motors(self)` — Construit l'onglet Moteurs (puissance/durée, sliders M1–M4, presets).
- L1290 `_on_pow(v)` — Callback local de `build_motors` : met à jour `pow_var` et son label.
- L1304 `_on_dur(v)` — Callback local de `build_motors` : met à jour `dur_var` et son label.
- L1360 `App.pulse(self)` — Envoie « mot m1..m4 » puis programme `stop_mot` après la durée réglée.
- L1368 `App.stop_mot(self)` — Envoie « stop » (arrêt moteurs).
- L1371 `App.preset_move(self, mv)` — Applique un preset directionnel (avancer/reculer/pivoter) mis à l'échelle de la puissance.

**▸ `class App` — capteurs + console (L1381–L1516)**
- L1381 `App.build_sensors(self)` — Construit l'onglet Capteurs (labels imu/bat/diag + sondes commandes).
- L1417 `App.build_console(self)` — Construit l'onglet Console (raccourcis, entrée avec historique/autocomplétion, panneau de log).
- L1454 `hist_up(ev)` — Callback local de `build_console` : remonte dans l'historique des commandes (flèche haut).
- L1460 `hist_down(ev)` — Callback local de `build_console` : descend dans l'historique (flèche bas).
- L1469 `tab_complete(ev)` — Callback local de `build_console` : autocomplète la commande avec Tab.
- L1495 `App.cli_send(self)` — Envoie la commande saisie (avec confirmation pour reboot/bootloader/flash) et la pousse dans l'historique.

**▸ `class App` — boucle principale, batterie, HUD, quit (L1517–L1670)**
- L1517 `App.poll(self)` — Boucle principale (100 ms) : dépile les événements `Rover`, met à jour labels/HUD puis se replanifie.
- L1611 `App._bat_check(self, vb)` — Sécurité batterie : warn < 6,4 V et envoi d'un STOP auto une fois par épisode bas.
- L1628 `App._update_hud(self)` — Met à jour la barre de statut et les cards (pose, cap, diag, batterie, cadran).
- L1658 `App.quit(self)` — Fermeture propre : `stop` + `telemetry 0`, ferme `Rover` et détruit la fenêtre.

</details>

### 7.6 App PC — `rover_ui_theme.py`, `rover_ui_layout.py`, `rover_widget.py` (+ alias `rover_widgets.py`), `rover_conn.py`, `client_pc.py` : toutes les fonctions

<details>
<summary>📋 <b>UI, connexion, CLI — ~110 fonctions</b> — cliquer pour déplier</summary>

#### app/rover_ui_theme.py
- L45 `_family_or_fallback(root, preferred, fallback_named_font)` — Retourne la famille de police préférée si elle est installée, sinon celle d'une police nommée de repli.
- L57 `_resolved_fonts(root)` — Résout les familles de polices effectives (UI, mono, big) disponibles sur le système.
- L66 `apply_theme(root)` — Applique le thème sombre complet (fond, polices et styles ttk de tous les widgets) à la fenêtre racine et retourne le style ttk.
- L183 `make_card(parent, title="")` — Crée une carte à bordure avec titre optionnel et retourne le couple (carte, frame de contenu interne).
- L199 `set_status(widget, state)` — Colore le texte d'un widget selon un état (ok/warn/err/off) et retourne la couleur appliquée.

#### app/rover_ui_layout.py
- L33 `_colors(colors=None)` — Fusionne les couleurs personnalisées avec `DEFAULT_COLORS` pour obtenir la palette effective.
- L40 `_shade(hexcol, f)` — Éclaircit (f > 0) ou assombrit (f < 0) une couleur hexadécimale et retourne la nouvelle valeur hex.
- L50 `_round_rect(canvas, x0, y0, x1, y1, r, **kw)` — Dessine sur le canvas un polygone lissé à coins arrondis de rayon `r`.
- L61 `class Card(tk.Canvas)` — Widget carte à coins arrondis dessinés sur canvas, avec séparateur de titre et frame de contenu interne.
- L67 `Card.__init__(parent, title="", colors=None, radius=10, pad=14, width=240, height=140, **kw)` — Construit la carte, crée la frame interne, branche le redimensionnement et dessine l'état initial.
- L81 `Card.set_title(t)` — Change le titre de la carte, replace le contenu et redessine.
- L86 `Card._title_h()` — Retourne la hauteur de la zone de titre (0 si la carte n'a pas de titre).
- L89 `Card._size()` — Retourne la taille courante du canvas en retombant sur les options width/height si le widget n'est pas encore affiché.
- L97 `Card._place_inner()` — Repositionne et redimensionne la frame de contenu interne dans la carte.
- L105 `Card._on_configure(event)` — Callback de redimensionnement : redessine le fond et replace la frame interne.
- L113 `Card._redraw(w=None, h=None)` — Redessine le rectangle arrondi de fond et la ligne de titre.
- L133 `class Sidebar(tk.Frame)` — Barre de navigation verticale à icônes avec indicateur d'item actif et callback de sélection.
- L138 `Sidebar.__init__(parent, items=(), on_select=None, colors=None, width=74, **kw)` — Construit la sidebar, ajoute chaque item et sélectionne le premier sans déclencher le callback.
- L158 `Sidebar.select(key, fire=True)` — Active visuellement l'item `key` (barre latérale, couleurs) et appelle `on_select` si `fire` est vrai.
- L179 `Sidebar.current()` — Retourne la clé de l'item actuellement sélectionné.
- L182 `Sidebar._add(icon, label, key)` — Ajoute un item cliquable (icône + légende) avec ses binds de clic et de survol.
- L200 `Sidebar._hover(key, on)` — Change le fond d'un item au survol, sauf s'il est déjà actif.
- L211 `class TopBar(tk.Frame)` — Barre supérieure avec point coloré, titre et zones gauche/droite pour widgets additionnels.
- L212 `TopBar.__init__(parent, title="Rover Astra", colors=None, height=54, **kw)` — Construit la topbar avec son séparateur bas, sa zone droite, son point accent et son label de titre.
- L236 `class StatusPill(tk.Label)` — Pastille « ● texte » colorée selon un état (ok/warn/err/off).
- L239 `StatusPill.__init__(parent, colors=None, **kw)` — Crée la pastille initialisée dans l'état « off ».
- L250 `StatusPill.set(state, text)` — Fixe l'état et le texte de la pastille avec la couleur associée (état inconnu ramené à « off »).
- L258 `StatusPill.state()` — Retourne l'état courant de la pastille.
- L262 `class StatusBar(tk.Frame)` — Barre de statut basse composée d'items texte et de pastilles séparés par « │ ».
- L263 `StatusBar.__init__(parent, colors=None, height=30, **kw)` — Construit la barre, son séparateur haut et sa rangée interne.
- L277 `StatusBar.add_item(text="")` — Ajoute un label texte (avec séparateur automatique) et le retourne.
- L285 `StatusBar.add_pill()` — Ajoute une `StatusPill` (avec séparateur automatique) et la retourne.
- L292 `StatusBar._sep()` — Insère un séparateur « │ » avant un nouvel élément si la barre n'est pas vide.
- L300 `class _SegButton(tk.Button)` — Bouton interne d'un `SegmentedControl`, avec apparence sélectionnée/survol gérée en interne.
- L303 `_SegButton.__init__(parent, text, track, colors, command=None)` — Construit le bouton plat et branche les callbacks de survol et de clic.
- L317 `_SegButton.set_selected(sel)` — Applique l'apparence sélectionnée (fond accent) ou normale au bouton.
- L329 `_SegButton._set_hover(h)` — Éclaircit le bouton au survol s'il n'est pas sélectionné.
- L335 `_SegButton._click()` — Invoque le callback de commande associé au bouton.
- L340 `class SegmentedControl(tk.Frame)` — Groupe de boutons à sélection exclusive façon contrôle segmenté.
- L341 `SegmentedControl.__init__(parent, options=(), on_change=None, colors=None, **kw)` — Construit un `_SegButton` par option et sélectionne le premier sans déclencher le callback.
- L361 `SegmentedControl.select(key, fire=True)` — Sélectionne le bouton `key`, met à jour les apparences et appelle `on_change` si `fire`.
- L370 `SegmentedControl.current()` — Retourne la clé du bouton actuellement sélectionné.

#### app/rover_widget.py (identique à rover_widgets.py, alias d'import — `ScanPlot` supprimé au nettoyage)

- L40 `_colors(colors=None)` — Fusionne les couleurs personnalisées avec le dictionnaire `DEFAULT_COLORS`.
- L47 `_shade(hexcol, f)` — Éclaircit (f ≥ 0) ou assombrit (f < 0) une couleur hexadécimale d'un facteur f.
- L57 `HeadingDial(tk.Canvas)` — Compas haute lisibilité avec graduations fines et lecture centrale.
- L60 `HeadingDial.__init__(self, parent, size=190, colors=None, **kw)` — Initialise le canvas du compas et positionne le cap initial à 0°.
- L68 `HeadingDial.set_heading(self, deg)` — Définit le cap en degrés (modulo 360) et redessine le cadran.
- L72 `HeadingDial.get_heading(self)` — Retourne le cap courant en degrés.
- L75 `HeadingDial._redraw(self)` — Redessine le cadran complet : graduations, points cardinaux, aiguilles et badge numérique.
- L119 `BatteryGauge(tk.Canvas)` — Jauge de batterie adaptative (mode compact horizontal si height ≤ 42).
- L122 `BatteryGauge.__init__(self, parent, width=148, height=34, colors=None, **kw)` — Initialise la jauge avec ses bornes par défaut (6.0–8.4 V) et la dessine à vide.
- L137 `BatteryGauge.set_voltage(self, v, vmin=6.0, vmax=8.4)` — Met à jour la tension affichée avec ses bornes et redessine la jauge.
- L143 `BatteryGauge.set_low(self, low)` — Active ou désactive l'état batterie faible avec son clignotement associé.
- L160 `BatteryGauge._blink_tick(self)` — Alterne la phase de clignotement toutes les 450 ms tant que la batterie est faible.
- L167 `BatteryGauge._color_for(self, v)` — Retourne la couleur (ok/warn/err) selon le seuil de tension.
- L174 `BatteryGauge._redraw(self)` — Redessine la barre de batterie en mode compact ou étendu selon la hauteur.
- L220 `LogPane(tk.Frame)` — Panneau de journal avec tags colorés et limite de lignes configurable.
- L223 `LogPane.__init__(self, parent, colors=None, max_lines=2000, **kw)` — Construit la zone de texte, la barre de défilement et configure les tags colorés.
- L249 `LogPane.log(self, kind, msg)` — Ajoute une ligne horodatée au journal avec le tag de couleur, en tronquant au-delà de `max_lines`.
- L260 `LogPane.clear(self)` — Efface tout le contenu du journal.
- L264 `StatCard(ttk.Frame)` — Carte d'affichage d'une statistique avec titre et valeur stylisés.
- L265 `StatCard.__init__(self, parent, title, unit="", colors=None, value_size=16, **kw)` — Crée la carte avec des styles ttk dédiés pour le titre et la valeur.
- L286 `StatCard.set(self, value, state=None)` — Met à jour la valeur affichée, son unité et sa couleur selon l'état (ok/warn/err).
- L296 `DirectionPad(tk.Frame)` — Pavé 3×3 hold-to-drive avec sous-titres directionnels et retour visuel actif.
- L305 `DirectionPad.__init__(self, parent, colors=None, on_press=None, on_release=None, **kw)` — Construit la grille de boutons, branche les callbacks press/release et mémorise les touches maintenues.
- L333 `DirectionPad._press(self, key)` — Enregistre la touche comme maintenue, active le bouton visuellement et appelle `on_press`.
- L341 `DirectionPad._release(self, key)` — Retire la touche des maintenues, restaure le bouton et appelle `on_release`.
- L349 `DirectionPad.set_active(self, key, active)` — Applique ou retire l'état visuel actif (accent ou err) d'un bouton du pavé.
- L364 `RoundButton(tk.Button)` — Bouton personnalisable avec kinds colorés, états actif/désactivé et callbacks press/release.
- L367 `RoundButton.__init__(self, parent, text="", command=None, kind="panel", colors=None, radius=14, padx=14, pady=6, font=None, on_press=None, on_release=None, enabled=True, **kw)` — Initialise le bouton selon son kind, branche le survol et les callbacks optionnels.
- L397 `RoundButton.set_text(self, text)` — Change le texte affiché sur le bouton.
- L400 `RoundButton.set_enabled(self, enabled)` — Active ou désactive le bouton.
- L403 `RoundButton.set_active(self, active)` — Force l'état visuel actif (assombri) indépendamment du survol.
- L409 `RoundButton.set_kind(self, kind)` — Change le kind du bouton (accent/danger/ghost/panel) et met à jour ses couleurs.
- L422 `RoundButton._hover(self, on)` — Éclaircit le bouton au survol si celui-ci n'est ni actif ni désactivé.
- L428 `RoundButton._press(self, e)` — Callback de clic : appelle `on_press` si défini, sinon la commande associée.
- L434 `RoundButton._release(self, e)` — Callback de relâchement : appelle `on_release` si défini.
- L438 `RoundButton._fire(self)` — Exécute la commande du bouton lors du clic quand aucun `on_press` n'est fourni.
- L443 `RssiGauge(tk.Canvas)` — Indicateur de niveau WiFi (RSSI) en barres avec valeur en dBm.
- L444 `RssiGauge.__init__(self, parent, colors=None, width=96, height=22, **kw)` — Initialise le canvas RSSI et dessine l'état initial.
- L452 `RssiGauge.set_dbm(self, v)` — Met à jour la valeur RSSI en dBm (0 si invalide) et redessine la jauge.
- L459 `RssiGauge._level(self)` — Convertit la valeur en dBm en niveau de 0 à 4 barres.
- L471 `RssiGauge._color(self)` — Retourne la couleur des barres selon le niveau (muted/err/warn/ok).
- L482 `RssiGauge._draw(self)` — Dessine les 4 barres de signal et le texte en dBm.
- L499 `MotorBars(tk.Canvas)` — Barres symétriques des niveaux des 4 moteurs, bornées à ±3600.
- L502 `MotorBars.__init__(self, parent, colors=None, width=300, height=104, **kw)` — Initialise le canvas des moteurs à zéro et le dessine.
- L510 `MotorBars.set_levels(self, v)` — Met à jour les 4 niveaux moteurs (bornés à ±`LIMIT`) et redessine.
- L514 `MotorBars._draw(self)` — Dessine les 4 barres horizontales centrées avec leurs valeurs signées.

#### app/rover_conn.py
- L49 `_fusion(base, autre)` — Fusionne `autre` dans une copie à deux niveaux de `base`.
- L60 `charger(chemin=None)` — Charge rover_conn.json, retourne toujours une config complète avec les 3 profils garantis.
- L81 `enregistrer(cfg, chemin=None)` — Écrit la config en JSON indenté (best effort).
- L92 `_ip(chaine)` — Convertit une chaîne en adresse IP, ou None si invalide.
<<<<<<< Updated upstream
- L99 `est_tailnet(host)` — Vrai si l'hôte est dans la plage CGNAT Tailscale <IP-TAILSCALE>/10.
=======
- L99 `est_tailnet(host)` — Vrai si l'hôte est dans la plage CGNAT Tailscale 100.64.0.0/10.
>>>>>>> Stashed changes
- L105 `est_local(host)` — Vrai si localhost, `.local`, ou IP privée/loopback/lien-local.
- L118 `deviner(host)` — Devine le profil (« tailnet » / « local » / « relais ») d'une adresse.
- L127 `resoudre(cfg, nom=None)` — Retourne le couple (host, port) du profil demandé ou actif.
- L134 `memoriser(cfg, host, port=PORT_DEFAUT, nom=None)` — Enregistre hôte+port dans le profil deviné, le rend actif.

#### app/client_pc.py
- L61 `sparkline(values, width=60)` — Série de valeurs → sparkline ASCII 10 niveaux, tronquée aux `width` dernières.
- L76 `recv_line(sock, buf)` — Lit une ligne terminée par `\n` en accumulant dans le buffer partagé (lève ConnectionError si fermé).
- L87 `parse_tl(line)` — Parse une ligne « tl » à 15 champs en dict, None si invalide.
- L107 `main()` — Entrée CLI : connexion (TLS optionnel 4243), auth token, mode interactif/`--cmd`/`--script`, threads pinger/reader, options `--plot`/`--csv`.
- L171 `send(data)` (dans main) — Envoi d'octets sous verrou (sûr en TLS concurrent).
- L199 `metric_of(tl)` (dans main) — Extrait la métrique choisie (imu=|a|, bat, odo=distance intégrée).
- L215 `render_plot()` (dans main) — Affiche la sparkline de la métrique toutes les ≥ 0,5 s.
- L229 `log_csv(kind, raw, tl=None)` (dans main) — Écrit une ligne CSV (horodatage + brut + 15 champs tl) sous verrou.
- L244 `pinger()` (thread, dans main) — Envoie « ping » toutes les 10 s (keepalive anti-CGNAT).
- L252 `reader()` (thread, dans main) — Boucle de lecture des lignes : affichage, plot/CSV, détection de perte.

</details>

### 7.7 Firmware — `net.c`, `motors.c`, `sensors.c`, `ota.c`, `ed25519.c` : toutes les fonctions

<details>
<summary>📋 <b>net.c, motors.c, sensors.c, ota.c, ed25519.c — ~90 fonctions</b> — cliquer pour déplier</summary>

#### firmware_c/src/net.c (dispatch texte, core0)
- L118 `static int rate_idx(int src)` — convertit une source (TCP/BLE/TLS) en index du ring de rate-limit.
- L153 `static void cfg_schedule_save(const char *resp)` — programme une sauvegarde flash différée de la config, avec la réponse à renvoyer après écriture.
- L159 `void send_line(const char *s)` — envoie une ligne vers la source courante (fifo TCP, BLE, TLS, ou printf console USB).
- L181 `void send_line_all(const char *s)` — diffuse une ligne à tous les canaux distants connectés et authentifiés (fan-out télémétrie).
- L198 `static bool tx_room(void)` — indique s'il reste de la place dans la fifo TX circulaire de 8 lignes.
- L200 `void tx_flush(void)` — vide la fifo TX vers le client TCP via tcp_write/tcp_output (hors callback lwIP).
- L218 `static void rate_reset(int src)` — réinitialise la fenêtre de rate-limit d'une source (nouveau client).
- L226 `static bool rate_allow(int src)` — autorise/refuse une commande selon la fenêtre glissante de RATE_MAX_PER_S commandes/s.
- L238 `int net_any_client(void)` — 1 si au moins un client distant (TCP/BLE/TLS) est connecté.
- L251 `int net_move_busy(void)` — 1 si un mouvement (go/turn) ou une réception OTA est en cours (bloque le power-save auto).
- L259 `static void i2c_scan_line(void)` — scanne les deux bus I2C sous mutex et envoie la liste des adresses trouvées, en lignes bornées (hors callback).
- L283 `void client_oublie(void)` — remet à zéro tout l'état client (auth, fifo, flags) et arrête moteurs, OTA, scan, black box/macros.
- L317 `void client_perdu(void)` — ferme proprement le pcb du client courant (callbacks à NULL avant tcp_close) puis nettoie via client_oublie.
- L330 `void net_ble_reset(void)` — réinitialise l'état du canal BLE (auth, rate-limit) et abandonne les go/turn en cours.
- L338 `int net_ble_consume_drop(void)` — consomme le flag de déconnexion différée BLE (auth échouée).
- L346 `void net_handle_line_remote(char *line, int src)` — wrapper générique : applique le rate-limit puis passe la ligne au parser commun.
- L358 `int net_req_ota_pending(void)` — 1 si une réception OTA (« flash »/« flashs ») attend le binaire du même segment.
- L362 `void net_tls_reset(void)` — réinitialise l'état du canal TLS et abandonne les go/turn en cours.
- L370 `int net_tls_consume_drop(void)` — consomme le flag de déconnexion différée TLS.
- L375 `void net_tls_accepted(void)` — initialise l'état à l'acceptation d'un client TLS et envoie « hello ».
- L384 `static bool token_eq(const char *s)` — compare le token reçu au token courant de la config.
- L392 `static void cmd_help(void)` — envoie ligne par ligne la liste de toutes les commandes du protocole.
- L446 `static void handle_line(char *line)` — parse et exécute une ligne de commande (auth + lockout, move, mot, scan, OTA flash/flashs, config, log, macros…).
- L1083 `void cmd_handle_line(char *line, int src)` — point d'entrée commun multi-sources : fixe la source des réponses, signale l'activité (power-save), lance le parser.
- L1090 `static void handle_line_tcp(char *line)` — wrapper TCP : rate-limit puis parser commun avec SRC_TCP.
- L1096 `void net_exec_line(char *line)` — exécute une ligne comme si elle venait de la source courante (rejeu de macro), boucle principale uniquement.
- L1104 `void console_usb_poll(void)` — lit la console USB CDC (non bloquant), soumet chaque ligne au parser en SRC_USB (sans auth).
- L1133 `void bootsel_poll(void)` — surveille BOOTSEL : appui > 2 s = arrêt d'urgence moteurs + LED erreur (tant que maintenu).
- L1162 `static err_t tcp_recv_cb(...)` — callback lwIP recv TCP : alimente le buffer de lignes texte ou le flux binaire OTA/hash (jamais de tcp_write ici).
- L1265 `static void tcp_err_cb(...)` — callback lwIP err (RST/timeout) : nettoie l'état du client sans toucher au pcb déjà désalloué.
- L1272 `static err_t tcp_accept_cb(...)` — callback lwIP accept : enregistre le nouveau client (remplace l'ancien), reset auth/rate-limit, envoie « hello ».
- L1298 `void serveur_tcp_init(void)` — crée/lie/écoute le serveur TCP port 4242.
- L1316 `void serveur_tcp(void)` — boucle principale infinie core0 : poll CYW43, console USB, BOOTSEL, hard-recover WiFi, traitements différés (OTA, dist, status, sleep, go/turn, saves), télémétrie 50 ms, dead-man, drop client inactif.
- L1642-1652 `host_test_*` — hooks de test host (`-DHOST_TEST`) : passer une ligne, reset l'état, lire/vider la fifo TX.

#### firmware_c/src/motors.c (boucle moteurs core1 100 Hz)
- L55 `void set_cons(int32_t c0..c3)` — écrit la consigne 4 canaux côté core0 avec seqlock (lecture cohérente core1).
- L71-73 `host_test_cons_seq/force_cons_seq/raw_cons` — hooks de test host pour le seqlock et les consignes brutes.
- L76 `void get_cons(int32_t c[4])` — lit la consigne de façon cohérente (seqlock, jusqu'à 1000 ré-essais).
- L90 `void motors_hw_init(void)` — initialise le mutex et le bus I2C0 à 100 kHz sur GP4/GP5 (Yahboom @ 0x26).
- L100 `int moteurs_write(const int16_t m[4])` — écrit les 4 consignes PWM (registre 0x07, 4×int16 big-endian, clamp ±3600, 1 retry) ; 0 si OK.
- L120 `void moteurs_stop(void)` — consigne à 0 + écriture immédiate de 0 sur le bus.
- L132 `void move_set(int vx, int vy, int w)` — conversion mecanum vx/vy/w (clamp [-100..100]) → 4 canaux ×36 × speed_pct, avec normalisation.
- L151 `float lire_batterie_v(void)` — tension batterie via le STM32 (REG_BAT, valeur/10 = V) ; -1 si bus KO.
- L157-158 `motors_i2c_lock/unlock` — mutex du bus I2C0 partagé avec core1.
- L161 `int motors_i2c_read(adr, reg, b, len)` — lit un registre sur I2C0 sous mutex (i2cr, encodeurs) ; -1 si KO.
- L171 `core1_spin(void)` — routine en RAM (`__no_inline_not_in_flash_func`) qui parque core1 (WFE) pendant les écritures flash.
- L179 `void core1_moteurs(void)` — boucle 100 Hz de core1 : rampe anti-démarrage, anti-patinage, parc flash, watchdog nourri seulement si core0 vivant.
- L250 `void motors_deadman_check(void)` — dead-man core0 : coupe les moteurs après 3 s sans commande de mouvement.

#### firmware_c/src/sensors.c (MPU-6050 + SRF05 + servo + anti-collision)
- L8 `float lire_distance_cm(void)` — mesure SRF05 (impulsion 10 µs TRIG, largeur ECHO) ; -1 si timeout.
- L31 `void servo_angle(float a)` — positionne le servo SG90 (clamp 0..180°) en PWM 50 Hz (500..2500 µs).
- L40 `int imu_init(void)` — init MPU-6050 sur I2C1 (WHO_AM_I, PLL, gyro ±250 dps, accel ±8 g, ODR 20 Hz, DLPF 5 Hz + readback) ; -1 si échec.
- L72 `int lire_imu(int16_t v[7])` — lit les 7 valeurs brutes (ax ay az temp gx gy gz) en burst 14 octets ; -1 si bus KO.
- L89 `int imu_bias_is_calibrated(void)` — 1 si une calibration de biais valide existe.
- L90 `void imu_get_bias(int16_t b[7], float s[7])` — copie biais + sigma de calibration.
- L94 `float imu_temp_c(int16_t traw)` — température brute MPU-6050 → °C.
- L99 `int lire_imu_corrige(int16_t v[7])` — lecture IMU moins le biais gyro calibré ; -1 si KO.
- L108 `int imu_bias_calibrate(char *out, size_t outn)` — calibration au repos ~10 s (200 éch. à 20 Hz, rejet pics 4σ), remplit « bias ... » ; -1 si le rover a bougé.
- L152 `void sensors_hw_init(void)` — init I2C1 400 kHz, PWM servo 50 Hz à 90°, broches TRIG/ECHO, wake IMU.
- L181 `void scan_start_oneshot(void)` — balayage ponctuel 0..180° + « scan_begin ».
- L182 `void scan_start_continu(void)` — balayage continu va-et-vient 0↔180° + « scan_begin ».
- L183 `void scan_stop_all(void)` — arrête le balayage, recentre le servo à 90°, envoie « scan_end ».
- L184 `void scan_stop_all_silent(void)` — idem sans envoyer de ligne.
- L190 `void sensors_pinscan(void)` — recherche la paire TRIG/ECHO parmi les GPIO candidates (~1 s, hors callback lwIP), envoie « pinscan: ... ».
- L249 `void anti_collision_set_cm(float d)` — injection manuelle/test de la distance obstacle.
- L250 `float obstacle_cm(void)` — dernière distance mesurée à l'avant (-1 si aucune).
- L252 `void anti_collision_poll(void)` — mesure périodique avant (servo 90°), ignorée pendant un scan.
- L266 `int collision_gate_move(int *vx, *vy, *w)` — filtre une commande move selon l'obstacle (bloque/annule/ralentit) ; 0 si bloqué.
- L282 `void scan_step(void)` — un pas de balayage toutes les 150 ms : servo, mesure, « pt <angle> <cm|None> », puis « scan_end ».

#### firmware_c/src/ota.c (OTA slot B, fonctions critiques en RAM)
- L23 `crc32_update` / L31 `crc32_calc` — CRC32 (0xEDB88320) en RAM, jamais inliné en flash.
- L41 `flash_copy_run(dst, src, n_sect)` — copie n_sect secteurs flash via buffer RAM (IRQ off).
- L54 `ota_apply_run(a_len, b_len)` — applique l'OTA au boot : efface meta, A→BK, B→A, reboot (ne retourne jamais).
- L94 `ota_restore_bk_run(bk_len)` — restaure le backup BK vers A puis reboot.
- L104 `static bool vec_ok(void)` — valide la table de vecteurs du firmware (SP en RAM, reset vector cohérent).
- L112 `void ota_boot_check(void)` — au boot : applique l'OTA en attente si CRC slot B OK, sinon restaure BK si A corrompu, sinon signale BOOTSEL.
- L164 `static void ota_unpark(void)` — réveille core1 après les opérations flash.
- L178 `void ota_abort(void)` — annule toute réception OTA en cours (erase slot B, mode binaire, pass 1 hash).
- L200 `static int hexval1(char c)` — caractère hex → 0..15, -1 si invalide.
- L207 `int ota_sig_enabled(void)` — 1 si une clé publique Ed25519 valide est embarquée (parsée une fois, en cache).
- L223 `int ota_rx_begin_sig(len, sig[64])` — arme la pass 1 signée : hash SHA-512 seul, aucune écriture flash.
- L237 `int ota_feed_hash(d, n)` — hashe n octets en pass 1 ; 1 quand l'image est complète.
- L256 `uint32_t ota_sig_pending_len(void)` — longueur attendue de la pass 1 en cours.
- L260 `int ota_verify_sig(void)` — vérifie la signature Ed25519 de SHA-512(image) (boucle principale uniquement, ~10-30 ms).
- L271 `int ota_erasing_now(void)` — 1 si l'erase progressif du slot B est en cours.
- L273 `int ota_rx_begin(len)` — arme la réception OTA classique (erase secteur par secteur du slot B).
- L285 `void ota_rx_pump(void)` — efface un secteur du slot B par appel (poll réseau + watchdog entre chaque), puis arme le mode binaire et envoie « ready ».
- L312 `int ota_feed(d, n)` — ingère le flux binaire, programme la flash secteur par secteur, valide les vecteurs, écrit la meta, envoie « ok <crc> ».
- L377 `void ota_diag_line(buf, n)` — construit la ligne de diagnostic OTA (watchdog, ota_code, magic, len, CRC slot B, match).

#### firmware_c/src/ed25519.c (Ed25519 RFC 8032 en C pur, ~6 Ko)
- L21 `static uint64_t ror64(x, n)` — rotation droite 64 bits (helper SHA-512).
- L23 `static void sha512_block(c, p)` — compresse un bloc de 128 o dans l'état SHA-512 (80 tours).
- L49 `sha512_init` / L54 `sha512_update` / L66 `sha512_final` / L83 `sha512` — contexte SHA-512 streaming + one-shot.
- L99-225 `fe_*` — arithmétique du corps F_p (p = 2^255-19) : add/sub/mul/sq/inv/pow, encodage/décodage 32 o.
- L241 `ge_add` / L259 `ge_identity` / L267 `ge_decompress` / L307 `ge_tobytes` / L320 `ge_scalarmult` — arithmétique de courbe (coordonnées étendues, décompression, double-and-add).
- L333 `static void mod_l(out, digest)` — réduit un condensé 512 bits mod L (ordre du groupe).
- L377 `int ed25519_verify(pub, msg, msglen, sig)` — vérification RFC 8032 : S < L, [S]B == R + [k]A avec k = SHA-512(R‖A‖msg) mod L.

</details>

### 7.8 Firmware — `main.c`, `wifi.c`, `cfgstore.c`, `alerts.c`, `odo.c`, `blackbox.c`, `macro.c`, `power.c`, `httpd_min.c`, `tls.c`, `ble.c`, `mdns_svc.c`, `clock.c`, `led.c` : toutes les fonctions

<details>
<summary>📋 <b>14 autres modules C — ~80 fonctions</b> — cliquer pour déplier</summary>

#### firmware_c/src/main.c
- L51 `int main(void)` — point d'entrée : stdio/watchdog, ota_boot_check, cfg_boot, RTC/blackbox/macros, WiFi (STA puis AP fallback « RoverAP »), capteurs, mDNS, HTTP, BLE/TLS, power, lancement core1 (boucle moteurs) puis boucle serveur TCP 4242.

#### firmware_c/src/wifi.c
- L28 `wifi_cfg_defaults` / L34 `wifi_cfg_set` / L44 `wifi_cfg_clear` — table RAM des SSID/mots de passe (défauts, écriture, vidage d'une entrée).
- L52 `static wifi_cfg_find(ssid)` — indice de l'entrée correspondant au SSID, -1 sinon.
- L59 `wifi_cfg_add(ssid, pass)` — ajoute un SSID (maj du mdp si existant), -1 si table pleine.
- L69 `wifi_cfg_del(ssid)` — supprime l'entrée du SSID.
- L76 `wifi_cfg_ssid(i)` / L80 `wifi_cfg_pass(i)` — accesseurs (NULL si hors limites).
- L100 `static wifi_scan_cb(env, res)` — callback CYW43 de scan : retient le meilleur BSSID (RSSI max) parmi les SSID connus, fallback préfixe « sfr_3af8 ».
- L135 `static wifi_scan_run(b, max_ms)` — lance un scan actif, pompe poll/watchdog jusqu'à la fin ou timeout.
- L165 `int wifi_sta_try(void)` — tentative STA (PM off, scan, join verrouillé sur le meilleur BSSID) ; 1 si OK.
- L209 `void wifi_ap_start(void)` — démarre l'AP fallback « RoverAP » et pompe jusqu'au lien AP/DHCP.
- L221 `wifi_print_ip` / L227 `wifi_ssid_courant` / L231 `wifi_ip_str` — IP console, SSID courant, IP formatée.
- L237 `void wifi_keepalive(void)` — surveillance du lien : reconnexion auto STA, reboot après 60 s de perte, rebascule AP→STA toutes les 30 s sans client.
- L297 `bool wifi_init(void)` — init driver CYW43 (pays France) + PM off.
- L304 `wifi_touch_last_check` / L307 `wifi_rssi_dbm` — repousse le prochain contrôle ; RSSI STA en dBm.
- L316 `bool wifi_hard_recover(void)` — hard reset CYW43 sans reboot (deinit, pulse WL_REG_ON, réinit) + recrée TCP/mDNS/HTTP ; reboot complet après 3 échecs.

#### firmware_c/src/cfgstore.c (config flash 0x1F0000, CFG_VERSION=3)
- L22 `static crc32_calc` / L32 `static cfg_crc_of` — CRC32 de buffer / de la partie utile de la config.
- L37 `void cfg_defaults(void)` — valeurs par défaut de config.h (token, vitesses, seuils, powersave, OTA non signé refusé).
- L53 `static cfg_sane(f)` — cohérence d'une image flash (plages, NUL, NaN exclus).
- L72 `bool cfg_flash_valid(void)` — magic + version + CRC + sanity du secteur 0x1F0000.
- L82 `cfg_sync_wifi_from_wifi` — copie la table WiFi RAM vers l'image à sauvegarder.
- L94 `void cfg_boot(void)` — charge la config au boot (flash si valide, sinon défauts) et applique token + SSID avant wifi_init.
- L124 `int cfg_save(void)` — écriture atomique (core1 parké en RAM, erase + program + relecture) ; 0 si OK.

#### firmware_c/src/alerts.c (batterie + tilt + lockout + LED)
- L54 `alerts_init` / L64 `alerts_lockout` / L65 `alerts_tilt_active` / L66 `alerts_bat_v` / L67 `alerts_temp_c` — état et accesseurs.
- L70 `static poll_imu(now)` — tilt persistant > 1 s (seuil cfg) → « warn tilt » + lockout, relâchement à plat.
- L102 `static poll_bat(now)` — « warn bat_low »/« warn bat_crit » sous les seuils, hystérésis de relâchement.
- L137 `void alerts_poll(void)` — poll principal core0 : lance poll_imu/poll_bat, calcule le lockout, ré-affirme moteurs_stop(), positionne led_alert.
- L154 `void alerts_status_line(buf, n)` — ligne « status ... » complète (uptime, wifi, ssid, ip, rssi, bat, temp, tilt, lockout, ota, vbus, pm).

#### firmware_c/src/odo.c (odométrie encodeurs reg 0x20+)
- L42 `odo_init` / L50 `odo_read(raw)` / L63 `odo_update` / L84 `odo_get(c)` / L96 `odo_reset` — init, lecture brute, cumul des deltas, copie seqlock, raz.
- L107 `odo_moy_imp` / L114 `odo_dist_m` — moyenne des 4 compteurs en impulsions / en mètres.
- L121 `void odo_do_go(m)` — « go <m> » en boucle fermée encodeurs (timeout 30 s, abandon obstacle), puis « go_end ».
- L174 `void odo_do_turn(deg)` — « turn <deg> » en boucle fermée (différence roues G/D, gyro Z en secours), puis « turn_end ».
- L229 `void odo_stall_check(void)` — blocage détecté (consigne non nulle > 2 s, encodeurs immobiles) : stop + « warn stall ».

#### firmware_c/src/blackbox.c (ring flash 0x1E0000, 15 secteurs)
- L73 `bb_flash_lock` / L93 `bb_flash_unlock` — parque/réveille core1 en RAM autour des opérations flash.
- L101 `static bb_erase_sect` / L109 `static bb_prog_page` / L118 `static bb_new_sector` — erase 4 Ko, program 256 o, en-tête de secteur (magic+seq+crc16), IRQ off.
- L131 `static bb_hdr_valid` / L136 `static bb_rec_valid` — validation en-tête secteur / record 64 o.
- L141 `void bb_init(void)` — au boot, relit le ring pour reprendre à la bonne position.
- L191 `bb_start` / L199 `bb_stop` / L205 `bb_is_active` / L206 `bb_is_dumping` — contrôle de l'enregistrement.
- L208 `bb_status_line` / L218 `void bb_tick(void)` — ligne « log status » ; écriture d'un record 64 o toutes les BB_PERIOD_US (gel pendant l'OTA).
- L283 `int bb_erase_all(void)` — efface tout le ring (jamais pendant l'OTA).
- L305 `bb_dump_start` / L330 `bb_dump_stop` / L334 `bb_dump_tick` — dump : liste des secteurs triés par seq, envoi de 8 records « log ... » par tour puis « log_end ».

#### firmware_c/src/macro.c (RAM 4×256 cmd + flash 0x1EF000)
- L34 `static macro_find` / L40 `static macro_free_slot` — recherche par nom / premier slot libre.
- L46 `macro_init` / L55 `macro_rec_start` / L72 `macro_rec_stop` / L78 `macro_rec_stop_silent` / L80 `macro_rec_hook` — init flash, début/fin d'enregistrement (avec/sans notification), ajout d'une commande timestampée.
- L92 `macro_play_start` / L103 `macro_play_stop_silent` / L106 `macro_play_tick` — rejeu d'une macro via l'interpréteur commun, « play_end » à la fin.
- L126 `macro_list_send` / L137 `macro_del` — liste « macro <nom> n=<n> » + « macro_end » ; suppression RAM.
- L148 `macro_flash_save` / L209 `macro_flash_load` / L253 `macro_flash_erase` — persistance flash secteur 0x1EF000 (core1 parké) / rechargement XIP / effacement.

#### firmware_c/src/power.c (powersave opt-in + sleep logiciel)
- L52 `ps_mode_str(m)` — mode → chaîne (« min »/« perf »/« off »).
- L62 `ps_auto_engage(...)` / L74 `ps_select_mode(...)` — fonctions pures testables host : décision du PM auto (batterie, sans client, inactif ≥ 30 s, moteurs au repos) et choix du mode effectif.
- L86 `static power_read_vbus_impl` / L94 `power_vbus` — lecture VBUS via GPIO du CYW43 (GP24 pris par le WiFi sur Pico W).
- L98 `static ps_pm_value` / L107 `power_set_mode` / L114 `power_invalidate` / L116 `power_pm_mode` / L117 `power_auto_active` / L119 `power_pm_str` — application du PM CYW43 (ioctl SDIO, boucle principale uniquement) et accesseurs.
- L129 `power_touch` / L130 `power_last_activity` — signalement d'activité pour le délai d'inactivité.
- L132 `power_init` / L143 `power_poll` — init (VBUS + PM cfg) ; poll 1 Hz : relit VBUS, recalcule/réapplique le PM (répare un hard recover).
- L169 `power_sleeping` / L170 `power_sleep_remaining` / L185 `int power_do_sleep(s)` — sleep logiciel bloquant : moteurs stop, core1 parké RAM, PM max, CPU 48 MHz, LED off, réveil timer/commande/client/BOOTSEL/VBUS, restauration complète.

#### firmware_c/src/httpd_min.c (HTTP 8080 + CORS build 1415)
- L52 `static tx_push` / L61 `tx_push_str` — empilement octets/chaîne dans le ring TX HTTP (troncature sécurisée).
- L64 `static http_respond(...)` — construit une réponse HTTP complète (en-têtes CORS + body + Connection: close).
<<<<<<< Updated upstream
=======
- L82 `http_respond_json` / L88 `static query_has_token(q)` / L102 `static qparam` / L119 `static qint` / L128 `static clamp_l` — réponse JSON, vérification `token=`, extraction paramètres query, clamp.
- L133 `page_index` / L159 `page_help` / L185 `page_status` — pages HTML pilotage, aide texte, JSON /status.json (bat, imu, ip, ssid, mode, uptime_s, fw, rssi, lockout).
- L215 `static http_handle(path, query)` — aiguillage des endpoints (`/`, `/move`, `/stop`, `/speed`, `/status.json`, `/help`) après vérification du token (403 sinon).
- L264 `static http_cli_reset_state` / L272 `http_close_cli` — reset état client / fermeture propre (callbacks détachés avant close).
- L284 `static http_recv_cb` — callback lwIP recv : accumule la requête, parse méthode/URI/query, flag traité hors callback ; 204 pour OPTIONS (preflight CORS).
- L342 `static http_err_cb` / L351 `static http_accept_cb` — erreur (RST/timeout) ; accept (un seul client HTTP à la fois).
- L372 `httpd_min_init` / L386 `httpd_min_reset` / L395 `httpd_min_pump` — création listen 8080 / fermeture (hard recover) / boucle principale : recrée le listen si perdu, traite la requête (204/400/405/431), flush ring TX, ferme après envoi.

#### firmware_c/src/tls.c (TLS 4243, compilé si ROVER_TLS=ON)
- L53 `tls_is_connected` / L55 `tls_send_line` — état connexion / empilement fifo TX TLS.
- L65 `static tls_client_oublie` / L77 `static tls_client_perdu` — reset état sans toucher au pcb / fermeture propre du pcb courant.
- L90 `static tls_recv_cb` — callback altcp recv : alimente OTA binaire/hash si actif, découpe les lignes texte pour le parser commun.
- L195 `static tls_err_cb` / L202 `static tls_accept_cb` — erreur (RST/handshake KO) ; accept client TLS unique + auth + « hello ».
- L225 `tls_srv_init` / L255 `static tls_tx_flush` / L274 `tls_poll` — création serveur altcp_tls port 4243 (cert auto-signé DER embarqué) / vidage fifo TX / boucle principale (retry listen, flush OTA stagé, drop auth KO ou inactif > CLIENT_IDLE_S).

#### firmware_c/src/ble.c (BLE NUS « AstraRover », compilé si ROVER_BLE=ON)
- L56 `ble_send_line` / L65 `ble_is_connected` — empilement fifo TX BLE (notifications) / état connexion.
- L71 `static ble_tx_pump` — envoi des lignes en attente en notifications NUS, fragmentées selon le MTU (ATT_EVENT_CAN_SEND_NOW).
- L94 `static ble_spp_handler` — handler btstack NUS : octets RX (lignes → parser commun) + événements CCCD.
- L135 `static ble_packet_handler` — événements HCI/ATT : ré-advertising, connexion LE (reset auth + « hello »), déconnexion (stop moteurs/scan si plus aucun client), CAN_SEND_NOW.
- L194 `ble_init` / L222 `ble_poll` — init pile (L2CAP, SMP, GATT NUS) + advertising + BT on ; poll non bloquant (CAN_SEND_NOW, déconnexion après « err auth »).

#### firmware_c/src/mdns_svc.c, clock.c, led.c
- mdns_svc.c L23 `static mdns_add_all` / L42 `mdns_svc_start` / L48 `mdns_svc_restart` — annonce `astra-rover.local` + `_rover._tcp:4242` (UDP 5353), re-annonce après hard recover.
- clock.c L26 `clock_sntp_cb` — callback SNTP : mémorise l'heure, pose un flag (jamais de rtc_set_datetime en callback). L33/L42 `days_from_civil`/`civil_from_days` — conversion date civile ↔ jours epoch (Hinnant). L55 `clock_init` / L72 `clock_sntp_start` / L90 `clock_poll` / L122 `clock_is_synced` / L124 `clock_ts_ms` / L136 `clock_format` — RTC 1 Hz, SNTP poll (pool.ntp.org, fallback DNS 1.1.1.1), application différée, ts ms, format ISO 8601.
- led.c L10 `led_hw(on)` — pilote la GPIO LED du CYW43 (jamais depuis un callback lwIP ni l'autre core). L14 `led_update` — patterns (5 Hz erreur, 1 Hz warn, boot/wifi/AP/OTA/client) + flash prioritaire paquet < 100 ms.

</details>

### 7.9 Android (`android/app/src/main/java/com/astrarover/app/`) + webapp (`github/webapp/index.html`) : toutes les fonctions

<details>
<summary>📋 <b>Android (4 fichiers Kotlin) + webapp (JS) — ~45 fonctions</b> — cliquer pour déplier</summary>

#### MainActivity.kt
- L23 `class MainActivity` — Activité principale : visage animé (FaceView), télécommande 2 joysticks, serveur caméra MJPEG.
- L39 `onCreate(savedInstanceState)` — init vue, restaure IP/token/cible push (SharedPreferences), branche boutons/joysticks, boucle `move` 20 Hz, permissions caméra, démarre MJPEG.
- L57/L58 callbacks onglets — affichent visage (`showFace()`) ou contrôles (`showControls()`).
- L60-61 callback `RoverLink.onState` — met à jour le statut et l'humeur du visage (HAPPY si connecté, ERROR sinon).
- L68 callback `btnConnect` — enregistre IP/token, connecte ou déconnecte selon l'état.
- L73 callback `btnStop` — remet joysticks et consignes à zéro, envoie `stop`.
- L77-83 `SeekBar.OnSeekBarChangeListener` (`onProgressChanged`/`onStartTrackingTouch`/`onStopTrackingTouch`) — slider vitesse : affiche le % et envoie `speed` (clamp 15–40).
- L85 callback `btnPush` — enregistre la cible push, démarre le push MJPEG vers elle, toast de confirmation.
- L95/L101 callbacks `attachStick.onChange` — joystick gauche : vx/vy + regard du visage ; joystick droit : pivot w.
- L107 `Thread { ... }` — boucle infinie : envoie `move(vx,vy,w)` à 20 Hz tant qu'un joystick est actif, visage MOVING.
- L131 `showFace()` — onglet visage seul, paysage.
- L140 `showControls()` — onglet télécommande, portrait.
- L150 `attachStick(stick, knob, onChange)` — joystick tactile générique : dx/dy normalisés [-100,100], déplace le knob, notifie, `stop` au relâchement.
- L151 `stick.setOnTouchListener` — événements DOWN/MOVE/UP/CANCEL (calcul déplacements, recentrage, délégation).
- L173 `localIp()` — première IPv4 non-loopback de l'appareil (URL caméra pull affichée).
- L188 `onDestroy()` — déconnecte le lien TCP et arrête le serveur MJPEG.

#### FaceView.kt
- L15 constructeur — initialise les peintures de la vue personnalisée.
- L19 `enum State` — IDLE, HAPPY, MOVING, OBSTACLE, LOWBAT, ERROR.
- L22 setter `state` — déclenche `invalidate()`.
- L25 setters `lookX/lookY` — direction du regard [-1,1], déclenche le redessin.
- L38 `onDraw(c)` — dessine fond/panneau arrondi, yeux avec clignement + pupilles suivant le regard, bouche selon l'état.
- L109 `onAttachedToWindow()` — démarre la boucle d'animation (Handler 16 ms).
- L114 `Runnable.run()` — invalide la vue toutes les 16 ms (~60 fps).

#### RoverLink.kt
- L13 constructeur(onState) — client TCP avec callback de changement d'état.
- L27 `connect()` — Socket 4242, `auth <token>`, attend `ok auth`, envoie `speed 25`, lance readLoop/pollLoop.
- L51 `disconnect()` — envoie `stop`, annule les coroutines, ferme la socket, notifie.
- L59 `readLoop()` — lit les lignes reçues : relaie les `warn` au callback, signale la perte en fin de flux.
- L73 `pollLoop()` — envoie `status` toutes les 2 s tant que connecté.
- L80 `sendRaw(cmd)` — écrit une commande terminée par `\n`, synchronisé.
- L86 `move(vx,vy,w)` / L87 `stop()` / L88 `speed(p)` — commandes vers le rover si connecté.

#### MjpegServer.kt
- L14 constructeur(port=8081) — serveur MJPEG paramétré par le port.
- L24 `startPush()` — thread poussant le flux MJPEG vers `pushTarget` (PC:9090).
- L29 callback thread push — écrit chaque frame JPEG en multipart vers le PC à ~15 fps.
- L50 `start(onFrame)` — ouvre la caméra arrière, preview NV21 ~640x480, conversion JPEG, tampon, serveur HTTP d'acceptation.
- L63 `Camera.setPreviewCallback` — NV21 → JPEG (YuvImage qualité 70), `onFrame` + tampon circulaire (3 frames).
- L74/L78 threads accept/service — boucle d'acceptation ServerSocket, un thread de service par client.
- L86 `serve(client)` — sert un client en multipart/x-mixed-replace ~15 fps, ferme proprement.
- L111 `stop()` — arrête le push, ferme le serveur, libère la caméra, vide le tampon.

#### github/webapp/index.html (JS)
- L224 `const $ = id => ...` — raccourci getElementById.
- L233 `saveCfg()` — enregistre IP+token en localStorage, construit `base=http://<IP>:8080`, loggue, lance la connexion.
- L244 `log(msg, cls)` — ligne horodatée au journal visuel (120 lignes max, classes ok/err).
- L256 `setConn(ok)` — pastille de connexion verte/rouge, affiche/masque cartes et STOP.
- L267 `async api(path, params)` — GET HTTP avec `?token=`, retourne le JSON (ou `{http_<status>}`).
- L276 `async connect()` — teste `/status.json` pour valider l'auth, applique le statut, loggue.
- L294 `applyStatus(s)` — jauges (batterie seuils couleur, RSSI, mode, fw), bandeau LOCKOUT + stop auto si lockout.
- L312 `setInterval(2000)` — polling `/status.json` toutes les 2 s, marque hors ligne si échec.
- L322 `stickSet(dx, dy)` — joystick px → vx/vy [-100,100], déplace le knob, état actif.
- L336 `stickReset()` — joystick au centre, vx/vy=0, recalcule rotation.
- L342 `updateRot()` — consigne w (boutons rotatifs ×60, stick relâché uniquement).
- L348/L355 pointerdown/pointermove — capture du pointeur, `stickSet` à chaque déplacement.
- L360 `stickEnd(e)` — fin de toucher : libère le pointeur, centre le stick.
- L369 `bindHold(id, dir)` — bouton rotation en mode maintien.
- L371/L372 `on`/`off` — callbacks appui/relâchement des boutons rotatifs (`rotHeld`).
- L383 `setInterval(50)` — envoi `/move` à 20 Hz tant que mouvement actif, `/stop` au relâchement.
- L396 `setInterval(300)` dead-man — `stop` si mouvement actif sans envoi réussi depuis > 1,5 s.
- L401 `async sendStop()` — appelle `/stop`, remet la consigne courante à zéro.
- L407 callback `btnStop` — reset joystick/rotation, envoie STOP, loggue.
- L415 callback `speedEl change` — affiche le % et envoie `/speed?p=`, loggue.

</details>

## 8. Connexion depuis Internet (ex-infra/CONNEXION_INTERNET.md)

Le rover est une Pico W : **pas de client de tunnel embarqué** (pas de 4G, CGNAT) → le
**téléphone embarqué est la passerelle**. Deux variantes, mêmes ports/protocole :

| Variante | Chemin | Latence | Fichiers |
|---|---|---|---|
| **A — Tailscale** (recommandée, en place) | PC ─WireGuard─ tel ─hotspot─ rover | 10–40 ms direct (60–150 si DERP) | `infra/tailscale/` |
| **B — VPS + frp** (plan B déterministe) | PC ─VPS:4242─ frps ══ frpc (tel) ─hotspot─ rover | 35–70 ms | `infra/frp/` |

**Mise en service Tailscale (déjà faite)** : PC `100.88.201.6` annonce `10.194.178.0/24`
(route approuvée) ; téléphone `100.75.57.23` accepte les routes ; hotspot « RoverPC »
(10.194.178.x) hébergé par le téléphone ; rover = `10.194.178.52`. Test : `tailscale ping 10.194.178.52`.
⚠️ Ne PAS activer « Bloquer les connexions hors VPN » sur le téléphone (ça couperait le hotspot).

**Profils app PC** (`rover_conn.py` + `rover_conn.json`) : `local` (IP rover en direct),
`tailnet` (100.x du téléphone), `relais` (IP VPS frp). Token via variable d'env `ROVER_TOKEN`.
Test de bout en bout : `py infra\pc\relay_check.py --host <ip>` (auth + RTT + gigue + `status` + verdict).

**Sécurité si exposition** : token obligatoire + `settoken`, tunnel frp chiffré
(`transport.tls.enable=true`), OTA signée, ACL Tailscale limitées, Security List Oracle
(7000/tcp + 4242/tcp) pour la variante B. **Ne jamais rejouer une consigne moteur après
reconnexion** (le code ne le fait pas — volontaire).

**Dépannage** : `no matching peer` Tailscale → vérifier `tailscale status` (relay « par » = DERP,
route bien présente des deux côtés) ; déconnexion toutes les 60 s → keepalive ping 10 s côté app ;
lien OK mais moteurs immobiles → `status` → `lockout=1` (charger la 2S).

---

## 9. Application PC (`app/`) — rover_app.py

Lancer : `py app\rover_app.py` (Python 3.12, tkinter, thème sombre). Pages : **🎮 Conduite /
⚙ Moteurs / 📡 Capteurs / 📷 Vidéo / ⌨ Console**.
*(La page Carte, le scan ultrason, le détecteur de collision et la page Démos ont été supprimés
lors du nettoyage — la carte sera recréée intégralement plus tard.)*

- **Conduite** : clavier **ZQSD** (avant/arrière/latéral) + **Q/E** rotation, envoi `move` à 20 Hz
  tant que touche enfoncée, `stop` au relâché ; STOP géant fixe + **ESPACE** ; slider vitesse 15–40 %.
- **Correction de dérive** : `app/rover_calib.json` → `drift_dps=8.5` (avant : 20 cm à gauche
  sur 60 cm, ≈18,4°), `drift_dps_back=-8.5` (arrière, signe inverse). Lu au démarrage
  (rover_app.py L153/154), appliqué dans `send_move` (L1445) : `w += radians(DRIFT)/om*100`
  en ligne droite. **Pour changer la correction : éditer `app/rover_calib.json` et relancer l'app.**
- **Vidéo** : onglet 📷 — bouton « ▶ Start » = pull MJPEG, bouton « ⇪ Push (réception :9090) » =
  mode push retenu (§12).
- Reconnexion auto 1→5 s, ping keepalive 10 s, **aucune consigne rejouée après reconnexion**,
  journal + historique de commandes.

Client CLI : `app/client_pc.py` (`--host --token --cmd`, `--script`, `--plot`, `--csv`, `--tls`).

---

## 10. Webapp GitHub Pages

Repo **public** `Hugo-Pineau/Astra-Rover` → https://hugo-pineau.github.io/Astra-Rover/ (HTTP 200).
Un seul fichier `github/webapp/index.html`. Téléphone sur le même WiFi que le rover, IP + token
en localStorage. Joystick → `/move` 20 Hz, STOP géant, slider vitesse, télémétrie `/status.json`
2 Hz (batterie rouge < 6,4 V, RSSI, bandeau LOCKOUT + auto-stop).
**Prérequis firmware ≥ 1415** (CORS `*` + `OPTIONS→204` + rssi/lockout dans `/status.json`) —
sinon la page HTTPS bloque le contenu mixte cross-origin. La page servie par le rover lui-même
(`http://10.194.178.52:8080/`) marche aussi sans CORS.
⚠️ Le token transite en `?token=` dans l'URL : ne pas partager l'URL complète.

---

## 11. Application Android « tête du robot » (`android/`)

Appli 100 % personnalisable : le téléphone affiche un **visage de robot animé** qui réagit à
l'état du rover, fait télécommande (2 joysticks), et sert sa caméra.

- **Onglet 1 — visage** (paysage) : `FaceView.kt`, yeux qui suivent le joystick, clignement,
  bouches par état (happy/obstacle/lowbat/error/sleep…).
- **Onglet 2 — contrôles** (portrait) : **joystick gauche = déplacement (vx, vy)**, **joystick
  droit = pivot (w)**, STOP géant, slider vitesse 15–40 %, bouton CONNECTER (IP `10.194.178.52`
  + token), bouton PUSH vidéo vers le PC.
- Build : ouvrir `android/` dans Android Studio (SDK `C:\Users\hugop\AppData\Local\Android\Sdk`,
  AGP 8.5.2, Kotlin 1.9.24, compileSdk 34) ou `android\build_apk.bat` (Gradle 9.6.0 caché +
  JBR Android Studio, `gradle.properties` avec `android.useAndroidX=true`, `local.properties`
  avec `sdk.dir=C:/Users/...` en slashes). APK : `android/app/build/outputs/apk/debug/app-debug.apk`,
  installé via `adb install` (téléphone en USB debugging).
- Fichiers : `MainActivity.kt` (2 onglets + boucle 20 Hz), `RoverLink.kt` (TCP 4242 auth+move),
  `MjpegServer.kt` (caméra → MJPEG), `FaceView.kt` (visage), `res/layout/activity_main.xml`.

---

## 12. Vidéo téléphone → PC (intégrée)

Problème : l'entrée PC→téléphone est **filtrée** (pare-feu Android / ACL Tailscale / isolement AP),
donc le **pull** (`http://100.75.57.23:8081/video` depuis le PC) est bloqué. **Solution retenue :
le PUSH** — le téléphone pousse son flux MJPEG vers le PC.

- **Téléphone** : app AstraRover → bouton **PUSH** → `MjpegServer.startPush()` vers
  `100.88.201.6:9090` (IP Tailscale du PC), ~15 fps, caméra arrière.
- **PC** : app → onglet **📷 Vidéo** → « **⇪ Push (réception :9090)** » → `PushReader` (rover_app.py L377)
  écoute :9090 et affiche le flux (Pillow requis, installé).
- Fallback debug : `adb reverse tcp:9090 tcp:9090` + pull `http://127.0.0.1:8081/video`.
- Le flux MJPEG pull reste dispo sur le téléphone : `http://<IP-tel>:8081/video` (même réseau direct).

---

## 13. Tests, revues et historique (résultats clés)

- **Tests host C** (gcc mingw contre les vrais modules + flash 2 Mo simulée) : 18 suites,
  **1 437 checks, 0 échec** (intégration2). **Simulateur Python** : 123 tests 0 échec
  (54 in-process + 54 standalone 4 canaux + 8 client_pc + 7 TLS).
- **Ancienne suite MicroPython** : 88/88 (massif 17 + sim 9 + connexion 51 + wifi 11) — bugs
  corrigés : RST non détecté (client zombie bloquait le serveur), buffer RX non borné (OOM),
  thread recv tué par paquet corrompu, WiFi sans timeout + fallback AP.
- **Check massif firmware** (8 sessions IA) : 10 critiques C1–C10 identifiés (pinscan dans
  callback lwIP, ota_rx_pump après abort, flash+binaire même paquet, i2csc non borné C8,
  télémétrie vers client non auth C7, etc.) — **corrigés** dans les builds récents ; faux positifs
  écartés documentés. 1 majeur restant connu (N1 : `cyw43_arch_poll()` sans garde `cyw43_up`,
  3 sites — à corriger avant exposition publique).
- **Revue UX** (5 sessions) : décisions retenues = GUI tkinter hybride, thème sombre
  `#1E1E2E/#4ADE80/#F87171`, STOP géant + ESPACE, ZQSD+Q/E à 20 Hz, slider 15–40, vidéo MJPEG,
  radar polar, dashboard télémétrie → implémenté dans `app/rover_app.py`.
- **Dossier Bluetooth SPP** (5 sessions, **non appliqué**) : 4 bloqueurs identifiés (offset flash
  BTstack = meta OTA 0x1FE000, hard_recover tue BT, `bootloader` joignable par BT, stop inconditionnel
  à la perte TCP) — à corriger avant tout patch SPP. Le BLE NUS du firmware reste le canal BT actif.
- Les rapports bruts (check-*, ux-*, bt-*, RAPPORT_*.md) ont été supprimés au nettoyage ;
  ce §13 en est le résumé.

---

## 14. Repos GitHub & procédure de push

| Repo | Visibilité | Contenu |
|---|---|---|
| `Hugo-Pineau/Astra-Rover` | **public** | webapp seule → GitHub Pages live |
| `Hugo-Pineau/astra-rover-firmware` | **privé** | source firmware dépolluée (secrets `***REMOVED***`, `.pem`/`ota_dev_key.txt`/`.bak` exclus, `build*/` exclus via .gitignore) |

**Avant tout push** : copier `GUIDE.md` dans `github/` (miroir de doc), vérifier qu'aucun
secret n'est présent (`config.h` → `***REMOVED***`), ne jamais ajouter `reste/`, `*.uf2`,
`*.pem`, `build*/`. Le connecteur GitHub de l'app ne peut PAS créer de repo (403) — création
manuelle sur github.com, push via PAT ou `push_files` (upsert ; les suppressions distantes ne
sont pas automatiques).

---

## 15. Checklist flash / rollback

1. Charger la batterie 2S (≥ 6,4 V) si conduite prévue ; USB branché = carte alimentée (flash OK même batterie faible).
2. `auth <token>` → `bootloader` (ou BOOTSEL physique + replug).
3. `reste\outils\flash_watcher3.ps1 -uf2 reste\firmwares\rover_fw_BUILD1415.uf2` (surveille RPI-RP2).
4. Rebrancher sans BOOTSEL → attendre WiFi → check read-only : `auth`, `ping`, `status` (ssid/ip/rssi/bat/lockout), `diag ota_code=0`.
5. Rollback si besoin : `rover_fw_BUILD1397_rollback.uf2` (même procédure, BOOTSEL+USB).
6. Jamais d'OTA WiFi sous 6,4 V ; OTA WiFi signée uniquement (`ota_flash.py --sign-key-file …`).

---

---

## 16. Diagramme UML du rover (app + firmware)

### 16.1 Architecture globale (déploiement + réseau)

```mermaid
flowchart LR
    subgraph PC["PC victus-hugo (100.88.201.6 Tailscale / 192.168.1.69 WiFi)"]
        APP["app/rover_app.py\ntkinter : App + Rover + Mapper\n+ PushReader :9090"]
        WEB["Navigateur\nwebapp GitHub Pages"]
        CLI["app/client_pc.py\nCLI --cmd/--tls"]
    end
    subgraph TS["Tailscale (WireGuard)"]
        DERP["route 10.194.178.0/24\nannoncée par le PC"]
    end
    subgraph TEL["Téléphone Android a37-de-hugo (100.75.57.23)"]
        AND["App AstraRover\nMainActivity / FaceView\nRoverLink / MjpegServer"]
        HOT["Hotspot WiFi « RoverPC »\n10.194.178.0/24"]
    end
    subgraph ROVER["Rover — Pico W 10.194.178.52 (build 1415)"]
        FW["firmware C\nTCP 4242 · HTTP 8080 · BLE NUS\nmDNS astra-rover.local"]
        HW["Yahboom 0x26 (I2C0 GP4/5)\nMPU-6050 0x68 (I2C1 GP6/7)\nSRF05 GP16/17 + servo GP22"]
    end
    APP -->|TCP 4242 auth token| DERP
    CLI -->|TCP 4242 / TLS 4243| DERP
    WEB -->|HTTP 8080 ?token=| DERP
    DERP -->|100.75.57.23| AND
    AND -->|TCP 4242| HOT
    HOT -->|10.194.178.52:4242| FW
    FW --> HW
    AND -->|PUSH MJPEG :9090| APP
    FW -.->|mDNS| ROVER
```

### 16.2 Diagramme de classes — firmware C (`firmware_c/src/`, build 1415)

```mermaid
classDiagram
    class main["main.c"] {
        +main() : init + multicore_launch_core1 + boucle core0
    }
    class net["net.c — dispatch texte (core0)"] {
        +serveur_tcp() port 4242
        +cmd_handle_line(line, src) L486..L1041
        +net_handle_line_remote(line, src)
        +send_line(s) / send_line_all(tl)
        +client_perdu() / client_oublie()
        +console_usb_poll() +bootsel_poll() e-stop 2 s
        +auth token + lockout 5x/60s + rate-limit 20/s
    }
    class motors["motors.c — boucle moteurs core1 100 Hz"] {
        +move_set(vx,vy,w) L132
        +moteurs_write(m[4]) clamp ±3600, I2C0 0x26 reg 0x07
        +moteurs_stop()
        +set_cons/get_cons (seqlock)
        +core1_moteurs() +core1_spin() park RAM
        +motors_deadman_check() 3 s
        +lire_batterie_v() ADC
    }
    class sensors["sensors.c"] {
        +lire_imu(v[7]) MPU-6050 0x68
        +imu_bias_calibrate()
        +lire_distance_cm() SRF05
        +scan_step() servo GP22
        +anti_collision_poll() +collision_gate_move()
    }
    class ota["ota.c — OTA slot B (fonctions en RAM)"] {
        +ota_rx_begin(len) / ota_feed()
        +ota_rx_begin_sig(len,sig) pass1 hash SHA-512
        +ota_verify_sig() Ed25519 L260
        +ota_abort() +ota_erasing_now()
    }
    class ed25519["ed25519.c"] { +sha512() +ed25519_verify() }
    class wifi["wifi.c"] {
        +wifi_init() cyw43 + PM off
        +wifi_sta_try() scan+join
        +wifi_ap_start() RoverAP fallback
        +wifi_hard_recover()
        +wifi_rssi_dbm()
    }
    class cfgstore["cfgstore.c — secteur 0x1F0000, CFG_VERSION=3"] {
        +cfg_boot() +cfg_save()
        +cfg : token, wifi[], seuils bat/tilt, powersave, ota_allow_unsigned
    }
    class alerts["alerts.c"] {
        +alerts_poll() bat 5 s + tilt 200 ms
        +alerts_lockout() +alerts_bat_v()
    }
    class odo["odo.c — encodeurs Yahboom reg 0x20+"] {
        +odo_update() +odo_dist_m()
        +odo_do_go(m) +odo_do_turn(deg)
        +odo_stall_check()
    }
    class blackbox["blackbox.c — ring 0x1E0000"] { +bb_tick() +bb_start/stop +bb_dump_tick() }
    class macro["macro.c — RAM 4x256 + flash 0x1EF000"] { +macro_rec_hook() +macro_play_tick() }
    class power["power.c"] { +power_poll() +power_do_sleep(s) +power_vbus() }
    class httpd["httpd_min.c — HTTP 8080 + CORS"] { +httpd_min_init() +httpd_min_pump() /status.json /move }
    class tls["tls.c — TLS 4243 optionnel"] { +tls_srv_init() +tls_poll() }
    class ble["ble.c — NUS AstraRover"] { +ble_init() +ble_poll() +ble_send_line() }
    class mdns["mdns_svc.c"] { +mdns_svc_start() astra-rover.local }
    class clock["clock.c — RTC + SNTP"] { +clock_poll() +clock_ts_ms() }
    class led["led.c"] { +led_update() }
    main --> net
    main --> motors
    main --> wifi
    net --> motors : move/mot/stop L540/L570
    net --> sensors : imu/dist/scan/bias/pinscan
    net --> ota : flash/flashs L1024/L1041
    net --> cfgstore : set/get/conf/settoken/wifi add
    net --> odo : go/turn/odo/stall
    net --> blackbox : log
    net --> macro : rec/play
    net --> power : powersave/sleep
    net --> alerts : gate lockout sur move
    net --> httpd : HTTP 8080
    net --> tls : TLS 4243
    net --> ble : BLE NUS
    ota --> ed25519 : verify sig
    alerts --> motors : stop si bat_crit/tilt
    wifi --> cfgstore : table SSID
    net --> mdns
    net --> clock
    net --> led
```

### 16.3 Diagramme de classes — application PC (`app/`, tkinter)

```mermaid
classDiagram
    class App["rover_app.py — App (UI, boucle after())"] {
        +send(c) L1138
        +connect()/_connect_worker() L1166
        +send_move(vx,vy,w) (dérive calib rover_calib.json)
        +key_down/key_up (ZQSD+Q/E)
        +full_stop() (STOP/ESPACE)
        +video_push() (PushReader :9090)
        +poll_status()
    }
    class Rover["rover_app.py — Rover (thread réseau)"] {
        +_handshake() auth L111
        +send(c) L249 (lock _send_lock)
        +_reader() thread L170
        +_pinger() keepalive 10 s L210
        +_reconnect() auto 1..5 s L194
        +line()/lines()
    }
    class Mapper["rover_app.py — Mapper (pose odométrie/gyro)"] {
        +feed_line(tl) L503 +feed() L526
        +pose_line() L640
    }
    class MjpegReader["rover_app.py — MjpegReader (pull MJPEG :8081)"] {
        +run() +latest()
    }
    class PushReader["rover_app.py — PushReader (écoute :9090)"] {
        +run() +latest()
    }
    class UI["rover_ui_theme/layout/widgets.py"] {
        TopBar, Sidebar, Card, RoundButton, jauges bat/RSSI, ScanPlot supprimé
    }
    class Conn["rover_conn.py + rover_conn.json"] {
        profils local/relais/tailnet persistés
    }
    App --> Rover : TCP 4242
    App --> Mapper : flux tl 50 ms (pose HUD + pivot gyro)
    App --> MjpegReader : vidéo pull
    App --> PushReader : vidéo push
    App --> UI
    App --> Conn : profils
```

### 16.4 Diagramme de classes — application Android (`android/`, Kotlin)

```mermaid
classDiagram
    class MainActivity["MainActivity.kt — 2 onglets"] {
        +showFace() paysage
        +showControls() portrait
        +attachStick() joystick -> nx,ny [-100,100]
        +boucle 20 Hz -> link.move(vx,vy,w)
        stickL = vx,vy ; stickR = w (pivot)
    }
    class RoverLink["RoverLink.kt — TCP 4242"] {
        +connect() : Socket + auth token 1re ligne
        +move(vx,vy,w) L86 +stop() +speed()
        +readLoop() : lignes warn
    }
    class MjpegServer["MjpegServer.kt — caméra"] {
        +startPush(host,port) : PUSH vers PC:9090 ~15 fps L24
        +start() : serveur pull MJPEG :8081 L77
    }
    class FaceView["FaceView.kt — visage animé"] {
        +State : IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR
        +lookX/lookY (regard) +blink
        +onDraw() : yeux + bouche, boucle 16 ms
    }
    MainActivity --> RoverLink
    MainActivity --> MjpegServer
    MainActivity --> FaceView
```

### 16.5 Diagramme de séquence — « avancer » (ZQSD → moteurs)

```mermaid
sequenceDiagram
    autonumber
    participant UI as UI tkinter<br/>key_down L1466
    participant A as App.send_move L1445
    participant R as Rover.send L249<br/>TCP 4242
    participant N as net.c<br/>cmd_handle_line L540
    participant AL as alerts/sensors<br/>(lockout, obstacle)
    participant M as motors.c<br/>move_set L132
    participant D as Driver Yahboom<br/>I2C0 0x26 reg 0x07
    UI->>A: touche Z enfoncée (vx=100)
    A->>A: correction dérive (rover_calib.json drift_dps)
    A->>R: send("move 100 0 <w>")
    R->>N: (1re ligne: "auth <token>" -> ok auth)
    R->>N: "move 100 0 <w>"
    N->>AL: lockout=1 ? obstacle < 25 cm ?
    alt garde OK
        N->>M: move_set(100, 0, w)
        M->>M: c = s·M·[vx,vy,w] ; clamp ±3600
        M->>D: trame 8 octets int16 big-endian
        D-->>M: ACK + encodeurs (reg 0x20+)
        N-->>R: flux "tl ..." 50 ms (télémétrie)
        R-->>A: parse tl -> Mapper.feed -> carte
    else garde KO
        N-->>R: "err lockout" / "err obstacle"
        R-->>UI: stop auto
    end
    UI->>A: touche relâchée -> full_stop -> "stop"
```

### 16.6 Diagramme de séquence — OTA signée (`flashs`)

```mermaid
sequenceDiagram
    autonumber
    participant PC as ota_flash.py --sign-key-file
    participant N as net.c L1041 "flashs"
    participant O as ota.c
    participant E as ed25519.c
    participant F as flash slot B 0x100000
    PC->>N: "auth <token>" puis "flashs <len> <sig_hex 128>"
    N->>O: ota_rx_begin_sig(len, sig)
    PC->>N: <len> octets binaires (pass 1)
    N->>O: ota_feed_hash() -> SHA-512 uniquement, 0 écriture
    O->>E: ota_verify_sig() (boucle principale, jamais en callback)
    alt signature OK
        E-->>O: 1
        O-->>N: "ok_sig" -> park core1 en RAM (core1_spin)
        N-->>PC: "ready" (pass 2)
        PC->>N: <len> octets renvoyés
        N->>O: ota_feed() -> erase secteur par secteur + program
        O->>F: écriture slot B + meta 0x1FF000 (crc)
        O-->>N: "ok <crc>"
        PC->>N: "reboot" -> applique au boot (ota_boot_check)
    else signature KO
        E-->>O: 0
        O-->>PC: "ko badsig" (aucune écriture, slot B intact)
    end
```

## 17. Nettoyage Phase 1 (2026-12-07 16:34)

Objectif : ne garder dans `Astra-Rover/` que ce qui sert la **Phase 1** de `ROADMAP.md`
(fondations & fiabilité : connexion fiable, sécurité token/batterie, bug N1).

- **Backup complète avant toute action** : `C:\ALL\Cours\AERO 2\Rover\Documents Mistral\Astra-Rover_backup_phase1_20261207_1634\`
  (robocopy /E, exclusions : `__pycache__`, `build*`, `.gradle`, `*.pyc` ; **186 fichiers source = 186 fichiers backup**, `reste/` inclus, `cp/` est un dossier frère hors `Astra-Rover/` donc inchangé).
- **Déplacés vers `Astra-Rover/_hors_phase1/`** (rien n'a été supprimé) :
  - `_hors_phase1/android/` (app Android « tête de robot » — Phase 2, objectif #8)
  - `_hors_phase1/github/webapp/` (GitHub Pages — Phase 2, tâche 2.3)
  - `_hors_phase1/infra/frp/` (relais VPS plan B — Phase 1 utilise Tailscale)
- **Conservés dans `Astra-Rover/`** : `GUIDE.md`, `ROADMAP.md`, `app/` (rover_app.py + UI + client_pc.py + rover_conn.py + json — vidéo `MjpegReader`/`PushReader` gardée car dans l'app de base), `github/firmware_c/` (cœur firmware C), `github/tools/`, `github/client_pc.py`, `github/client_ble.py`, `github/ota_flash.py`, `infra/tailscale/`, `infra/pc/`, `reste/` (secrets, intact), `_hors_phase1/`.
- **Vérifications** : `py_compile` OK sur `app/rover_app.py`, `app/client_pc.py`, `app/rover_conn.py`.
  Build C du firmware (copie temporaire de `github/firmware_c`, toolchain `C:\tools` + `C:\pico-sdk`) : **OK** — 284/284, `text 493600 data 0 bss 138404`, `rover_fw.uf2` 1929 blocs VALIDE.
- **Restaurer** : copier le contenu de la backup (ou de `_hors_phase1/`) back à sa place d'origine, ex. :
  `Copy-Item '…\Astra-Rover_backup_phase1_20261207_1634\*' '…\Astra-Rover\' -Recurse -Force`
  ou pour un seul dossier : `Move-Item '…\Astra-Rover\_hors_phase1\android' '…\Astra-Rover\android'`

---

*Fin du guide. Toute la doc du projet est dans ce fichier — les anciens README/rapports ont été supprimés.*
>>>>>>> Stashed changes
