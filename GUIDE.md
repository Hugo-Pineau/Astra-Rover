<<<<<<< Updated upstream
# ðŸ¤– GUIDE ULTRA-DÃ‰TAILLÃ‰ â€” Projet Astra-Rover

> **Le seul fichier de documentation du projet.** Tout ce qui Ã©tait avant dans les
> README.md / CALIBRAGE.md / RAPPORT_CODE.md / rapports d'agents est fusionnÃ© ici.
> Date de consolidation : session de nettoyage complet. Firmware de rÃ©fÃ©rence : **build 1415**.
=======
# ÃƒÂ°Ã…Â¸Ã‚Â¤Ã¢â‚¬â€œ GUIDE ULTRA-DÃƒÆ’Ã¢â‚¬Â°TAILLÃƒÆ’Ã¢â‚¬Â° ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Projet Astra-Rover

> **Le seul fichier de documentation du projet.** Tout ce qui ÃƒÆ’Ã‚Â©tait avant dans les
> README.md / CALIBRAGE.md / RAPPORT_CODE.md / rapports d'agents est fusionnÃƒÆ’Ã‚Â© ici.
> Date de consolidation : session de nettoyage complet. Firmware de rÃƒÆ’Ã‚Â©fÃƒÆ’Ã‚Â©rence : **build 1415**.
>>>>>>> Stashed changes

---

## 0. Sommaire

1. [Vue d'ensemble](#1-vue-densemble)
2. [Arborescence](#2-arborescence)
<<<<<<< Updated upstream
3. [RÃ¨gles de sÃ©curitÃ©](#3-rÃ¨gles-de-sÃ©curitÃ©-Ã -ne-jamais-transgresser)
4. [Ã‰tat actuel du rover](#4-Ã©tat-actuel-du-rover-build-1415-flashÃ©)
5. [MatÃ©riel, brochage et piÃ¨ges](#5-matÃ©riel-brochage-et-piÃ¨ges-ex-calibragemd)
6. [Firmware C â€” architecture](#6-firmware-c-build-1415--architecture)
7. [Rapport code ligne par ligne](#7-rapport-code--ligne-par-ligne-ex-rapport_codemdb-build-1415) â€” Â§7.5 Ã  Â§7.9 : **liste complÃ¨te de chaque fonction, repliable (cliquer pour dÃ©plier)**
8. [Connexion depuis Internet](#8-connexion-depuis-internet-ex-infraconnexion_internetmd)
9. [Application PC](#9-application-pc-app--rover_app-py)
10. [Webapp GitHub Pages](#10-webapp-github-pages)
11. [Application Android](#11-application-android-tÃªte-du-robot-android)
12. [VidÃ©o tÃ©lÃ©phone â†’ PC](#12-vidÃ©o-tÃ©lÃ©phone--pc-intÃ©grÃ©e)
13. [Tests, revues et historique](#13-tests-revues-et-historique-rÃ©sultats-clÃ©s)
14. [Repos GitHub & push](#14-repos-github--procÃ©dure-de-push)
15. [Checklist flash / rollback](#15-checklist-flash--rollback)
16. [Diagramme UML](#16-diagramme-uml-du-rover-app--firmware)

> **Comment lire ce guide** : Â§1â€“6 = contexte et utilisation rapide. Â§7 = rÃ©fÃ©rence exhaustive du code
> (chaque fonction dÃ©crite, triÃ©e par ligne â€” listes repliÃ©es pour ne pas noyer la lecture).
> Â§8â€“12 = les 4 applications. Â§13â€“15 = historique, repos, procÃ©dures. Â§16 = diagrammes UML.
=======
3. [RÃƒÆ’Ã‚Â¨gles de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©](#3-rÃƒÆ’Ã‚Â¨gles-de-sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©-ÃƒÆ’Ã‚Â -ne-jamais-transgresser)
4. [ÃƒÆ’Ã¢â‚¬Â°tat actuel du rover](#4-ÃƒÆ’Ã‚Â©tat-actuel-du-rover-build-1415-flashÃƒÆ’Ã‚Â©)
5. [MatÃƒÆ’Ã‚Â©riel, brochage et piÃƒÆ’Ã‚Â¨ges](#5-matÃƒÆ’Ã‚Â©riel-brochage-et-piÃƒÆ’Ã‚Â¨ges-ex-calibragemd)
6. [Firmware C ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â architecture](#6-firmware-c-build-1415--architecture)
7. [Rapport code ligne par ligne](#7-rapport-code--ligne-par-ligne-ex-rapport_codemdb-build-1415) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ãƒâ€šÃ‚Â§7.5 ÃƒÆ’Ã‚Â  Ãƒâ€šÃ‚Â§7.9 : **liste complÃƒÆ’Ã‚Â¨te de chaque fonction, repliable (cliquer pour dÃƒÆ’Ã‚Â©plier)**
8. [Connexion depuis Internet](#8-connexion-depuis-internet-ex-infraconnexion_internetmd)
9. [Application PC](#9-application-pc-app--rover_app-py)
10. [Webapp GitHub Pages](#10-webapp-github-pages)
11. [Application Android](#11-application-android-tÃƒÆ’Ã‚Âªte-du-robot-android)
12. [VidÃƒÆ’Ã‚Â©o tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC](#12-vidÃƒÆ’Ã‚Â©o-tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone--pc-intÃƒÆ’Ã‚Â©grÃƒÆ’Ã‚Â©e)
13. [Tests, revues et historique](#13-tests-revues-et-historique-rÃƒÆ’Ã‚Â©sultats-clÃƒÆ’Ã‚Â©s)
14. [Repos GitHub & push](#14-repos-github--procÃƒÆ’Ã‚Â©dure-de-push)
15. [Checklist flash / rollback](#15-checklist-flash--rollback)
16. [Diagramme UML](#16-diagramme-uml-du-rover-app--firmware)

> **Comment lire ce guide** : Ãƒâ€šÃ‚Â§1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“6 = contexte et utilisation rapide. Ãƒâ€šÃ‚Â§7 = rÃƒÆ’Ã‚Â©fÃƒÆ’Ã‚Â©rence exhaustive du code
> (chaque fonction dÃƒÆ’Ã‚Â©crite, triÃƒÆ’Ã‚Â©e par ligne ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â listes repliÃƒÆ’Ã‚Â©es pour ne pas noyer la lecture).
> Ãƒâ€šÃ‚Â§8ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“12 = les 4 applications. Ãƒâ€šÃ‚Â§13ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“15 = historique, repos, procÃƒÆ’Ã‚Â©dures. Ãƒâ€šÃ‚Â§16 = diagrammes UML.
>>>>>>> Stashed changes

---

## 1. Vue d'ensemble

Rover Astra = **Raspberry Pi Pico W** + driver moteurs **Yahboom Quad-MD** (STM32F103, I2C 0x26)
<<<<<<< Updated upstream
+ IMU **MPU-6050** + ultrason **SRF05** sur servo **SG90**. Roues mecanum 4Ã—.

Pilotagemulti-canal : **TCP 4242** (texte, auth token), **HTTP 8080** (webapp, `?token=`),
**TLS 4243** (option build), **BLE NUS Â« AstraRover Â»**, **console USB CDC**.
ChaÃ®ne de connexion actuelle : **PC (victus-hugo) â†’ Tailscale â†’ TÃ©lÃ©phone Android (a37-de-hugo, hotspot Â« RoverPC Â») â†’ Rover (10.194.178.52)**.

Applications de contrÃ´le : **app PC tkinter** (`app/rover_app.py`), **webapp GitHub Pages**
(https://hugo-pineau.github.io/Astra-Rover/), **app Android Â« tÃªte de robot Â»** (`android/`).
=======
+ IMU **MPU-6050** + ultrason **SRF05** sur servo **SG90**. Roues mecanum 4ÃƒÆ’Ã¢â‚¬â€.

Pilotagemulti-canal : **TCP 4242** (texte, auth token), **HTTP 8080** (webapp, `?token=`),
**TLS 4243** (option build), **BLE NUS Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â»**, **console USB CDC**.
ChaÃƒÆ’Ã‚Â®ne de connexion actuelle : **PC (<PC>) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Tailscale ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone Android (<TEL>, hotspot Ãƒâ€šÃ‚Â« RoverPC Ãƒâ€šÃ‚Â») ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Rover (10.194.178.52)**.

Applications de contrÃƒÆ’Ã‚Â´le : **app PC tkinter** (`app/rover_app.py`), **webapp GitHub Pages**
(https://hugo-pineau.github.io/Astra-Rover/), **app Android Ãƒâ€šÃ‚Â« tÃƒÆ’Ã‚Âªte de robot Ãƒâ€šÃ‚Â»** (`android/`).
>>>>>>> Stashed changes

---

## 2. Arborescence

```
Astra-Rover/
<<<<<<< Updated upstream
â”œâ”€â”€ GUIDE.md                 â† CE FICHIER (unique doc du projet)
â”œâ”€â”€ github/                  â† arbre Ã  pousser sur GitHub (dÃ©polluÃ©, secrets ***REMOVED***)
â”‚   â”œâ”€â”€ firmware_c/          â† source firmware C (build 1415) : src/, diag/, CMakeLists, build.ps1, make_uf2.py
â”‚   â”œâ”€â”€ tools/               â† sign_ota.py, ed25519_pure.py, gen_cert.pyâ€¦
â”‚   â”œâ”€â”€ webapp/              â† index.html â†’ GitHub Pages (repo public Hugo-Pineau/Astra-Rover)
â”‚   â”œâ”€â”€ client_pc.py, client_ble.py, ota_flash.py, docs/, .gitignore
â”œâ”€â”€ app/                     â† application desktop Python (tkinter)
â”‚   â”œâ”€â”€ rover_app.py         â† lancer : py app\rover_app.py   (pages: conduite/moteurs/capteurs/vidÃ©o/console)
â”‚   â”œâ”€â”€ rover_ui_theme.py, rover_ui_layout.py, rover_widget.py (+ rover_widgets.py alias)
â”‚   â”œâ”€â”€ rover_conn.py / rover_conn.json   â† profils de connexion local/relais/tailnet
â”‚   â”œâ”€â”€ rover_calib.json     â† calibration dÃ©rive (voir Â§9.3)
â”‚   â””â”€â”€ client_pc.py
â”œâ”€â”€ android/                 â† appli Android Â« tÃªte de robot Â» (Kotlin, build_apk.bat)
â”œâ”€â”€ infra/                   â† lien PCâ†’Internetâ†’tÃ©lÃ©phoneâ†’rover (tailscale/, frp/, pc/relay_check.py)
â””â”€â”€ reste/                   â† LOCAL UNIQUEMENT â€” ne JAMAIS pousser (secrets rÃ©els, clÃ©s, UF2)
    â”œâ”€â”€ source-integration2/ â† source complÃ¨te NON dÃ©polluÃ©e = build 1415 flashÃ©
    â”œâ”€â”€ firmwares/           â† UF2/bin : BUILD1415 (flashÃ©) + BUILD1397_rollback (secours BOOTSEL)
    â””â”€â”€ outils/              â† flash_watcher3.ps1 (flash USB supervisÃ©), scripts
```

> Depuis le nettoyage Phase 1 (Â§17, 2026-12-07) : `android/`, `github/webapp/` et `infra/frp/`
> sont dÃ©placÃ©s dans `_hors_phase1/` (voir Â§17 pour restaurer).

**RÃ¨gle d'or des dossiers** : `github/` seul va sur GitHub. `reste/` contient les vrais
secrets (WiFi, token, clÃ© Ed25519) â€” jamais de push, jamais de partage.

---

## 3. RÃ¨gles de sÃ©curitÃ© (Ã  ne jamais transgresser)

1. **Flash = BOOTSEL + cÃ¢ble USB uniquement.** Ne JAMAIS faire d'OTA WiFi si batterie < 6,4 V
   (la flash Ã©crit pendant que core1 tourne â†’ brick si l'alim lÃ¢che). `bootloader` (TCP)
   = BOOTSEL Ã  distance, puis flasher en USB via `reste/outils/flash_watcher3.ps1`.
2. **OTA WiFi = signÃ©e uniquement** : `flashs <len> <sig_hex>` (Ed25519), `flash` brut â†’
   `err need_sign` tant que `ota_allow_unsigned=0`.
3. **Token obligatoire** sur TCP/TLS/BLE/HTTP. Changer le dÃ©faut `ASTRA-CHANGE-ME-7f3d9a2c` :
   `auth <actuel>` â†’ `settoken <nouveau>` â†’ `conf save`. Lockout anti-bruteforce : 5 Ã©checs â†’ 60 s.
4. **Batterie 2S LiPo** : 6,0 V = vide, < 6,4 V = danger de dÃ©charge profonde. Une batterie Ã 
   4,0 V a dÃ©jÃ  Ã©tÃ© constatÃ©e â†’ **charger avant toute conduite**. `bat_crit_v` est actuellement
   Ã  **0 (lockout dÃ©sactivÃ©)** â€” Ã  remettre Ã  6.4 (`set bat_crit_v 6.4` + `conf save`) pour protÃ©ger la batterie.
5. Commandes Ã  risque (`reboot`, `bootloader`, `flashs`) : double confirmation cÃ´tÃ© appli.
6. Le rover s'arrÃªte seul : dead-man 3 s (plus de consigne = stop), client inactif 60 s â†’
   dÃ©connexion + stop, perte de client â†’ stop, BOOTSEL maintenu > 2 s â†’ e-stop.
7. Ne jamais pousser : `reste/`, les `*.pem` / `ota_dev_key.txt`, les `*.uf2`, la source non dÃ©polluÃ©e.
8. Un seul client TCP Ã  la fois sur le rover.

---

## 4. Ã‰tat actuel du rover (build 1415, flashÃ©)

| Ã‰lÃ©ment | Valeur |
|---|---|
| Firmware | build 1415 (CORS webapp + `rssi`/`lockout` dans `/status.json`) â€” `diag ota_code=0` = boot normal |
| WiFi | **RoverPC** (hotspot du PC/tÃ©lÃ©phone), mdp `rover1234` â€” seule entrÃ©e de la liste WiFi |
| IP rover | **10.194.178.52** (hotspot RoverPC 10.194.178.x) â€” aussi `astra-rover.local` (mDNS) |
| IP tÃ©lÃ©phone (Tailscale) | **100.75.57.23** (`a37-de-hugo`) â€” hotspot RoverPC dessus |
| IP PC (Tailscale) | **100.88.201.6** (`victus-hugo`) â€” annonce la route 10.194.178.0/24 |
| Ports | TCP **4242**, HTTP **8080**, TLS 4243 (build C only), BLE NUS, MJPEG tel **8081** |
| Token | `ASTRA-CHANGE-ME-7f3d9a2c` (dÃ©faut â€” Ã  changer) |
| Conf flash actuelle | `bat_crit_v=0.00`, `tilt_threshold_g=5.00` (lockouts dÃ©sactivÃ©s), `ota_allow_unsigned=0`, `powersave off`, wifi = RoverPC seul, CFG_VERSION=3 |
| `status` typique | `uptime_s=â€¦ wifi=sta ssid=RoverPC ip=10.194.178.52 rssi=-45 bat=â€¦ temp_c=â€¦ tilt=0 lockout=0 ota=none vbus=1 pm=off` |

**ChaÃ®ne rÃ©seau** : PC â†’(Tailscale WireGuard)â†’ TÃ©lÃ©phone â†’(hotspot RoverPC)â†’ Rover.
`tailscale ping 10.194.178.52` doit rÃ©pondre depuis PC et tÃ©lÃ©phone. Le sens PCâ†’tÃ©lÃ©phone
en entrÃ©e est filtrÃ© (pare-feu Android) : d'oÃ¹ la **vidÃ©o en PUSH** tÃ©lÃ©phoneâ†’PC (Â§12).

---

## 5. MatÃ©riel, brochage et piÃ¨ges (ex-CALIBRAGE.md)

| Ã‰lÃ©ment | RÃ©fÃ©rence | Bus / broches | Adresse |
|---|---|---|---|
| Carte | Raspberry Pi Pico W | â€” | â€” |
| Driver moteurs + encodeurs | Yahboom Quad-MD (STM32F103RCT6) | **I2C0 : SDA=GP4, SCL=GP5** | **0x26** |
| IMU | MPU-6050 (gyro seul, pas de magnÃ©to) | I2C1 : SDA=GP6, SCL=GP7 | 0x68 |
| Ultrason SRF05 | Trig GP16, Echo GP17 | â€” | â€” |
| Servo SG90 | PWM 50 Hz | GP22 | â€” |

âš ï¸ Ne PAS utiliser GP0/GP1 ni l'adresse 0x08 (hypothÃ¨ses initiales fausses). Ne pas utiliser
GP3/GP15 comme bouton (tirÃ©es Ã  0 en permanence). Bouton = **BOOTSEL** (`rp2.bootsel_button()`,
logique inversÃ©e : relÃ¢chÃ© = 0).

**Protocole I2C driver Yahboom (0x26)** : pull-ups internes + **10 kHz** obligatoires
(Ã  400 kHz sans pull-ups externes â†’ `EIO`). Registre vitesse **`0x06`** : 8 octets =
4 moteurs Ã— int16 **big-endian**, plage âˆ’1000â€¦+1000. Registre encodeurs `0x20+`
(45Ã—13 imp/tour, roue 68 mm). Toujours alimenter la carte driver sÃ©parÃ©ment (borne DC IN).

**Canaux â†’ roues** : octet 0-1 = M1 = arriÃ¨re gauche, 2-3 = M2 = avant gauche,
4-5 = M3 = arriÃ¨re droit, 6-7 = M4 = avant droit.
**Signes constatÃ©s** : `avancer` = vitesses **nÃ©gatives** ; `translater_droite = (v,-v,-v,v)` ;
`tourner_droite = (v,v,-v,-v)`. VITESSE_MAX pratique = 900. SymptÃ´me Â« carrÃ© = escalier Â»
= signe de drift inversÃ©.

**PiÃ¨ges rÃ©solus** : EIO I2C â†’ pull-ups + 10 kHz ; scan vide â†’ batterie < 6,4 V (buck HW-316E
ne sort plus 5 V) ; moteurs muets â†’ mauvais registre (0x06, 8 octets) ou alim driver absente ;
freeze WiFi CYW43 â†’ power-save du chip (fix : PM off, d'oÃ¹ `powersave off` par dÃ©faut) ;
brownout â†’ condensateur 1000 ÂµF VSYS-GND.

---

## 6. Firmware C (build 1415) â€” architecture

- **core1** : boucle moteurs 100 Hz (I2C0 0x26), rampe, dead-man 3 s, anti-patinage (encodeurs),
  **parkÃ© EN RAM pendant TOUTE Ã©criture flash** (OTA/config/blackbox/macros).
- **core0** : WiFi STA WPA2 (scan + join, reconnexion auto, fallback AP `RoverAP`),
  serveur TCP 4242 + TLS 4243 (option) + BLE NUS + console USB CDC, HTTP 8080, mDNS
  `astra-rover.local` + `_rover._tcp`, watchdog 8 s.
- **SÃ©curitÃ©** : auth token obligatoire TCP/TLS/BLE (lockout 5 Ã©checs/60 s partagÃ©,
  rate-limit 20 cmd/s/canal), stop Ã  la perte du client, clamp moteurs Â±3600,
  anti-collision ultrason (`err obstacle` sur `move`/`mot`/`go` si < 25 cm).

### 6.1 Canaux de commande (mÃªme protocole texte, lignes `\n`)

| Canal | Comment | Auth |
|---|---|---|
| TCP 4242 | `client_pc.py --host â€¦ --token â€¦` | oui (`auth <token>` 1re ligne) |
| TLS 4243 (`-DROVER_TLS=ON`) | `client_pc.py --tls [--cacert â€¦]` | oui (cert auto-signÃ© embarquÃ©) |
| BLE NUS `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`, annonce Â« AstraRover Â» | `client_ble.py` (bleak) | oui ; `flash`/`bootloader` refusÃ©s (`err no_ota_bt`) |
| Console USB CDC (COMx) | terminal sÃ©rie (.NET SerialPort, DtrEnable â€” pyserial cassÃ© ici) | non (physique) |
| HTTP 8080 | navigateur, `?token=` sur chaque requÃªte (403 sinon), CORS `*` (build â‰¥1415) | oui |

### 6.2 Protocole texte (TCP/TLS/BLE/USB)

| Envoi | RÃ©ponse |
|---|---|
| `auth <token>` | `ok auth` (5 Ã©checs â†’ `err lockout 60` + drop) |
| `help` / `ping` | liste / `pong` |
| `stop` | consigne 0 + canaux I2C Ã  0 immÃ©diat |
=======
ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ GUIDE.md                 ÃƒÂ¢Ã¢â‚¬Â Ã‚Â CE FICHIER (unique doc du projet)
ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ github/                  ÃƒÂ¢Ã¢â‚¬Â Ã‚Â arbre ÃƒÆ’Ã‚Â  pousser sur GitHub (dÃƒÆ’Ã‚Â©polluÃƒÆ’Ã‚Â©, secrets ***REMOVED***)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ firmware_c/          ÃƒÂ¢Ã¢â‚¬Â Ã‚Â source firmware C (build 1415) : src/, diag/, CMakeLists, build.ps1, make_uf2.py
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ tools/               ÃƒÂ¢Ã¢â‚¬Â Ã‚Â sign_ota.py, ed25519_pure.py, gen_cert.pyÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ webapp/              ÃƒÂ¢Ã¢â‚¬Â Ã‚Â index.html ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ GitHub Pages (repo public Hugo-Pineau/Astra-Rover)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ client_pc.py, client_ble.py, ota_flash.py, docs/, .gitignore
ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ app/                     ÃƒÂ¢Ã¢â‚¬Â Ã‚Â application desktop Python (tkinter)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover_app.py         ÃƒÂ¢Ã¢â‚¬Â Ã‚Â lancer : py app\rover_app.py   (pages: conduite/moteurs/capteurs/vidÃƒÆ’Ã‚Â©o/console)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover_ui_theme.py, rover_ui_layout.py, rover_widget.py (+ rover_widgets.py alias)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover_conn.py / rover_conn.json   ÃƒÂ¢Ã¢â‚¬Â Ã‚Â profils de connexion local/relais/tailnet
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover_calib.json     ÃƒÂ¢Ã¢â‚¬Â Ã‚Â calibration dÃƒÆ’Ã‚Â©rive (voir Ãƒâ€šÃ‚Â§9.3)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡   ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ client_pc.py
ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ android/                 ÃƒÂ¢Ã¢â‚¬Â Ã‚Â appli Android Ãƒâ€šÃ‚Â« tÃƒÆ’Ã‚Âªte de robot Ãƒâ€šÃ‚Â» (Kotlin, build_apk.bat)
ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ infra/                   ÃƒÂ¢Ã¢â‚¬Â Ã‚Â lien PCÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢InternetÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phoneÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢rover (tailscale/, frp/, pc/relay_check.py)
ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ reste/                   ÃƒÂ¢Ã¢â‚¬Â Ã‚Â LOCAL UNIQUEMENT ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ne JAMAIS pousser (secrets rÃƒÆ’Ã‚Â©els, clÃƒÆ’Ã‚Â©s, UF2)
    ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ source-integration2/ ÃƒÂ¢Ã¢â‚¬Â Ã‚Â source complÃƒÆ’Ã‚Â¨te NON dÃƒÆ’Ã‚Â©polluÃƒÆ’Ã‚Â©e = build 1415 flashÃƒÆ’Ã‚Â©
    ÃƒÂ¢Ã¢â‚¬ÂÃ…â€œÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ firmwares/           ÃƒÂ¢Ã¢â‚¬Â Ã‚Â UF2/bin : BUILD1415 (flashÃƒÆ’Ã‚Â©) + BUILD1397_rollback (secours BOOTSEL)
    ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ outils/              ÃƒÂ¢Ã¢â‚¬Â Ã‚Â flash_watcher3.ps1 (flash USB supervisÃƒÆ’Ã‚Â©), scripts
```

> Depuis le nettoyage Phase 1 (Ãƒâ€šÃ‚Â§17, 2026-12-07) : `android/`, `github/webapp/` et `infra/frp/`
> sont dÃƒÆ’Ã‚Â©placÃƒÆ’Ã‚Â©s dans `_hors_phase1/` (voir Ãƒâ€šÃ‚Â§17 pour restaurer).

**RÃƒÆ’Ã‚Â¨gle d'or des dossiers** : `github/` seul va sur GitHub. `reste/` contient les vrais
secrets (WiFi, token, clÃƒÆ’Ã‚Â© Ed25519) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â jamais de push, jamais de partage.

---

## 3. RÃƒÆ’Ã‚Â¨gles de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© (ÃƒÆ’Ã‚Â  ne jamais transgresser)

1. **Flash = BOOTSEL + cÃƒÆ’Ã‚Â¢ble USB uniquement.** Ne JAMAIS faire d'OTA WiFi si batterie < 6,4 V
   (la flash ÃƒÆ’Ã‚Â©crit pendant que core1 tourne ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ brick si l'alim lÃƒÆ’Ã‚Â¢che). `bootloader` (TCP)
   = BOOTSEL ÃƒÆ’Ã‚Â  distance, puis flasher en USB via `reste/outils/flash_watcher3.ps1`.
2. **OTA WiFi = signÃƒÆ’Ã‚Â©e uniquement** : `flashs <len> <sig_hex>` (Ed25519), `flash` brut ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢
   `err need_sign` tant que `ota_allow_unsigned=0`.
3. **Token obligatoire** sur TCP/TLS/BLE/HTTP. Changer le dÃƒÆ’Ã‚Â©faut `ASTRA-SET-PROD-TOKEN-HERE` :
   `auth <actuel>` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `settoken <nouveau>` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `conf save`. Lockout anti-bruteforce : 5 ÃƒÆ’Ã‚Â©checs ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 60 s.
4. **Batterie 2S LiPo** : 6,0 V = vide, < 6,4 V = danger de dÃƒÆ’Ã‚Â©charge profonde. Une batterie ÃƒÆ’Ã‚Â 
   4,0 V a dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  ÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© constatÃƒÆ’Ã‚Â©e ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **charger avant toute conduite**. `bat_crit_v` est actuellement
   ÃƒÆ’Ã‚Â  **0 (lockout dÃƒÆ’Ã‚Â©sactivÃƒÆ’Ã‚Â©)** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â  remettre ÃƒÆ’Ã‚Â  6.4 (`set bat_crit_v 6.4` + `conf save`) pour protÃƒÆ’Ã‚Â©ger la batterie.
5. Commandes ÃƒÆ’Ã‚Â  risque (`reboot`, `bootloader`, `flashs`) : double confirmation cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© appli.
6. Le rover s'arrÃƒÆ’Ã‚Âªte seul : dead-man 3 s (plus de consigne = stop), client inactif 60 s ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢
   dÃƒÆ’Ã‚Â©connexion + stop, perte de client ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ stop, BOOTSEL maintenu > 2 s ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ e-stop.
7. Ne jamais pousser : `reste/`, les `*.pem` / `ota_dev_key.txt`, les `*.uf2`, la source non dÃƒÆ’Ã‚Â©polluÃƒÆ’Ã‚Â©e.
8. Un seul client TCP ÃƒÆ’Ã‚Â  la fois sur le rover.

---

## 4. ÃƒÆ’Ã¢â‚¬Â°tat actuel du rover (build 1415, flashÃƒÆ’Ã‚Â©)

| ÃƒÆ’Ã¢â‚¬Â°lÃƒÆ’Ã‚Â©ment | Valeur |
|---|---|
| Firmware | build 1415 (CORS webapp + `rssi`/`lockout` dans `/status.json`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `diag ota_code=0` = boot normal |
| WiFi | **RoverPC** (hotspot du PC/tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone), mdp `***REMOVED***` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â seule entrÃƒÆ’Ã‚Â©e de la liste WiFi |
| IP rover | **10.194.178.52** (hotspot RoverPC 10.194.178.x) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â aussi `astra-rover.local` (mDNS) |
| IP tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone (Tailscale) | **<IP-TEL-TAILSCALE>** (`<TEL>`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â hotspot RoverPC dessus |
| IP PC (Tailscale) | **<IP-PC-TAILSCALE>** (`<PC>`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â annonce la route 10.194.178.0/24 |
| Ports | TCP **4242**, HTTP **8080**, TLS 4243 (build C only), BLE NUS, MJPEG tel **8081** |
| Token | `ASTRA-SET-PROD-TOKEN-HERE` (dÃƒÆ’Ã‚Â©faut ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â  changer) |
| Conf flash actuelle | `bat_crit_v=0.00`, `tilt_threshold_g=5.00` (lockouts dÃƒÆ’Ã‚Â©sactivÃƒÆ’Ã‚Â©s), `ota_allow_unsigned=0`, `powersave off`, wifi = RoverPC seul, CFG_VERSION=3 |
| `status` typique | `uptime_s=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ wifi=sta ssid=RoverPC ip=10.194.178.52 rssi=-45 bat=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ temp_c=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ tilt=0 lockout=0 ota=none vbus=1 pm=off` |

**ChaÃƒÆ’Ã‚Â®ne rÃƒÆ’Ã‚Â©seau** : PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢(Tailscale WireGuard)ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢(hotspot RoverPC)ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Rover.
`tailscale ping 10.194.178.52` doit rÃƒÆ’Ã‚Â©pondre depuis PC et tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone. Le sens PCÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone
en entrÃƒÆ’Ã‚Â©e est filtrÃƒÆ’Ã‚Â© (pare-feu Android) : d'oÃƒÆ’Ã‚Â¹ la **vidÃƒÆ’Ã‚Â©o en PUSH** tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phoneÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢PC (Ãƒâ€šÃ‚Â§12).

---

## 5. MatÃƒÆ’Ã‚Â©riel, brochage et piÃƒÆ’Ã‚Â¨ges (ex-CALIBRAGE.md)

| ÃƒÆ’Ã¢â‚¬Â°lÃƒÆ’Ã‚Â©ment | RÃƒÆ’Ã‚Â©fÃƒÆ’Ã‚Â©rence | Bus / broches | Adresse |
|---|---|---|---|
| Carte | Raspberry Pi Pico W | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â |
| Driver moteurs + encodeurs | Yahboom Quad-MD (STM32F103RCT6) | **I2C0 : SDA=GP4, SCL=GP5** | **0x26** |
| IMU | MPU-6050 (gyro seul, pas de magnÃƒÆ’Ã‚Â©to) | I2C1 : SDA=GP6, SCL=GP7 | 0x68 |
| Ultrason SRF05 | Trig GP16, Echo GP17 | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â |
| Servo SG90 | PWM 50 Hz | GP22 | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â |

ÃƒÂ¢Ã…Â¡Ã‚Â ÃƒÂ¯Ã‚Â¸Ã‚Â Ne PAS utiliser GP0/GP1 ni l'adresse 0x08 (hypothÃƒÆ’Ã‚Â¨ses initiales fausses). Ne pas utiliser
GP3/GP15 comme bouton (tirÃƒÆ’Ã‚Â©es ÃƒÆ’Ã‚Â  0 en permanence). Bouton = **BOOTSEL** (`rp2.bootsel_button()`,
logique inversÃƒÆ’Ã‚Â©e : relÃƒÆ’Ã‚Â¢chÃƒÆ’Ã‚Â© = 0).

**Protocole I2C driver Yahboom (0x26)** : pull-ups internes + **10 kHz** obligatoires
(ÃƒÆ’Ã‚Â  400 kHz sans pull-ups externes ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `EIO`). Registre vitesse **`0x06`** : 8 octets =
4 moteurs ÃƒÆ’Ã¢â‚¬â€ int16 **big-endian**, plage ÃƒÂ¢Ã‹â€ Ã¢â‚¬â„¢1000ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦+1000. Registre encodeurs `0x20+`
(45ÃƒÆ’Ã¢â‚¬â€13 imp/tour, roue 68 mm). Toujours alimenter la carte driver sÃƒÆ’Ã‚Â©parÃƒÆ’Ã‚Â©ment (borne DC IN).

**Canaux ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ roues** : octet 0-1 = M1 = arriÃƒÆ’Ã‚Â¨re gauche, 2-3 = M2 = avant gauche,
4-5 = M3 = arriÃƒÆ’Ã‚Â¨re droit, 6-7 = M4 = avant droit.
**Signes constatÃƒÆ’Ã‚Â©s** : `avancer` = vitesses **nÃƒÆ’Ã‚Â©gatives** ; `translater_droite = (v,-v,-v,v)` ;
`tourner_droite = (v,v,-v,-v)`. VITESSE_MAX pratique = 900. SymptÃƒÆ’Ã‚Â´me Ãƒâ€šÃ‚Â« carrÃƒÆ’Ã‚Â© = escalier Ãƒâ€šÃ‚Â»
= signe de drift inversÃƒÆ’Ã‚Â©.

**PiÃƒÆ’Ã‚Â¨ges rÃƒÆ’Ã‚Â©solus** : EIO I2C ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ pull-ups + 10 kHz ; scan vide ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ batterie < 6,4 V (buck HW-316E
ne sort plus 5 V) ; moteurs muets ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ mauvais registre (0x06, 8 octets) ou alim driver absente ;
freeze WiFi CYW43 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ power-save du chip (fix : PM off, d'oÃƒÆ’Ã‚Â¹ `powersave off` par dÃƒÆ’Ã‚Â©faut) ;
brownout ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ condensateur 1000 Ãƒâ€šÃ‚ÂµF VSYS-GND.

---

## 6. Firmware C (build 1415) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â architecture

- **core1** : boucle moteurs 100 Hz (I2C0 0x26), rampe, dead-man 3 s, anti-patinage (encodeurs),
  **parkÃƒÆ’Ã‚Â© EN RAM pendant TOUTE ÃƒÆ’Ã‚Â©criture flash** (OTA/config/blackbox/macros).
- **core0** : WiFi STA WPA2 (scan + join, reconnexion auto, fallback AP `RoverAP`),
  serveur TCP 4242 + TLS 4243 (option) + BLE NUS + console USB CDC, HTTP 8080, mDNS
  `astra-rover.local` + `_rover._tcp`, watchdog 8 s.
- **SÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©** : auth token obligatoire TCP/TLS/BLE (lockout 5 ÃƒÆ’Ã‚Â©checs/60 s partagÃƒÆ’Ã‚Â©,
  rate-limit 20 cmd/s/canal), stop ÃƒÆ’Ã‚Â  la perte du client, clamp moteurs Ãƒâ€šÃ‚Â±3600,
  anti-collision ultrason (`err obstacle` sur `move`/`mot`/`go` si < 25 cm).

### 6.1 Canaux de commande (mÃƒÆ’Ã‚Âªme protocole texte, lignes `\n`)

| Canal | Comment | Auth |
|---|---|---|
| TCP 4242 | `client_pc.py --host ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ --token ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦` | oui (`auth <token>` 1re ligne) |
| TLS 4243 (`-DROVER_TLS=ON`) | `client_pc.py --tls [--cacert ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦]` | oui (cert auto-signÃƒÆ’Ã‚Â© embarquÃƒÆ’Ã‚Â©) |
| BLE NUS `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`, annonce Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â» | `client_ble.py` (bleak) | oui ; `flash`/`bootloader` refusÃƒÆ’Ã‚Â©s (`err no_ota_bt`) |
| Console USB CDC (COMx) | terminal sÃƒÆ’Ã‚Â©rie (.NET SerialPort, DtrEnable ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â pyserial cassÃƒÆ’Ã‚Â© ici) | non (physique) |
| HTTP 8080 | navigateur, `?token=` sur chaque requÃƒÆ’Ã‚Âªte (403 sinon), CORS `*` (build ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥1415) | oui |

### 6.2 Protocole texte (TCP/TLS/BLE/USB)

| Envoi | RÃƒÆ’Ã‚Â©ponse |
|---|---|
| `auth <token>` | `ok auth` (5 ÃƒÆ’Ã‚Â©checs ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `err lockout 60` + drop) |
| `help` / `ping` | liste / `pong` |
| `stop` | consigne 0 + canaux I2C ÃƒÆ’Ã‚Â  0 immÃƒÆ’Ã‚Â©diat |
>>>>>>> Stashed changes
| `speed [15..40]` | clamp cfg.speed_min..speed_max |
| `move vx vy w` | mecanum [-100..100] (`err obstacle` / `err lockout`) |
| `mot m1 m2 m3 m4` | canaux directs [-3600..3600] |
| `telemetry 1\|0` | flux `tl <t_us> c0..c3 ax ay az gx gy gz seq vbat temp` / 50 ms |
| `imu` / `dist` / `bat` | lectures capteurs |
<<<<<<< Updated upstream
| `scan` / `scan_start` / `scan_stop` | 19Ã— `pt <angle> <cm\|None>` |
| `pinscan` / `i2csc` / `i2cr <adr> <reg> [len]` | diagnostic bus I2C |
| `bias` | calibration gyro au repos ~10 s |
| `diag` | `wd=â€¦ ota_code=â€¦ magic=â€¦ len=â€¦ crc=â€¦ slotB_crc=â€¦ match=â€¦` |
| `status` | `status uptime_s=â€¦ wifi=â€¦ ssid=â€¦ ip=â€¦ rssi=â€¦ bat=â€¦ temp_c=â€¦ tilt=â€¦ lockout=â€¦ ota=â€¦ vbus=â€¦ pm=â€¦` |
| `odo [reset]` / `go <m>` / `turn <deg>` / `stall` | odomÃ©trie encodeurs Yahboom |
| `time` | RTC/SNTP |
| `log start\|stop\|status\|dump\|erase` | black box flash (ring 0x1E0000, 15 secteurs) |
| `rec <nom>` / `rec stop` / `play <nom>` / `macro list\|del\|save\|load\|erase` | macros (RAM 4Ã—256 cmd, flash 0x1EF000) |
=======
| `scan` / `scan_start` / `scan_stop` | 19ÃƒÆ’Ã¢â‚¬â€ `pt <angle> <cm\|None>` |
| `pinscan` / `i2csc` / `i2cr <adr> <reg> [len]` | diagnostic bus I2C |
| `bias` | calibration gyro au repos ~10 s |
| `diag` | `wd=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ ota_code=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ magic=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ len=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ crc=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ slotB_crc=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ match=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦` |
| `status` | `status uptime_s=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ wifi=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ ssid=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ ip=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ rssi=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ bat=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ temp_c=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ tilt=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ lockout=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ ota=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ vbus=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ pm=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦` |
| `odo [reset]` / `go <m>` / `turn <deg>` / `stall` | odomÃƒÆ’Ã‚Â©trie encodeurs Yahboom |
| `time` | RTC/SNTP |
| `log start\|stop\|status\|dump\|erase` | black box flash (ring 0x1E0000, 15 secteurs) |
| `rec <nom>` / `rec stop` / `play <nom>` / `macro list\|del\|save\|load\|erase` | macros (RAM 4ÃƒÆ’Ã¢â‚¬â€256 cmd, flash 0x1EF000) |
>>>>>>> Stashed changes
| `settoken <t>` | token RAM + flash |
| `wifi list\|add <ssid> <pass>\|del <ssid>` | table WiFi flash |
| `set <cle> <v>` | `speed_min/speed_max/bat_warn_v/bat_crit_v/tilt_threshold_g/anti_patinage/powersave/powersave_auto/ota_allow_unsigned` |
| `get [cle]` / `conf save\|reset` | dump cfg / persistance secteur 0x1F0000 (CFG_VERSION=3) |
<<<<<<< Updated upstream
| `powersave off\|min\|perf` / `sleep <s>` | basse conso (opt-in, dÃ©faut off â€” freezes CYW43 connus) |
| `reboot` / `bootloader` | reboot (applique OTA) / BOOTSEL (flash USB) |
| `flash <len>` | OTA non signÃ©e â†’ `err need_sign` si clÃ© embarquÃ©e + `ota_allow_unsigned=0` |
| `flashs <len> <sig_hex 128>` | **OTA signÃ©e Ed25519** : pass 1 hash SHA-512 seul (0 Ã©criture), verify **avant** erase slot B, `ko badsig` = slot B intact |

En fond : `warn bat_low <V>`, `warn bat_crit <V>` (stop + lockout, hystÃ©rÃ©sis 6,8/7,0 V),
`warn tilt`, `warn stall` ; tant que `lockout=1`, `move`/`mot` â†’ `err lockout`.

### 6.3 HTTP 8080

`GET /` (page pilotage) Â· `/move?vx=&vy=&w=` Â· `/stop` Â· `/speed?p=` Â·
`/status.json` (`{"ok","bat","imu","ip","ssid","mode","uptime_s","fw","rssi","lockout"}`) Â·
`/help` Â· preflight `OPTIONS â†’ 204` + `Access-Control-Allow-Origin: *`. `Connection: close`.
=======
| `powersave off\|min\|perf` / `sleep <s>` | basse conso (opt-in, dÃƒÆ’Ã‚Â©faut off ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â freezes CYW43 connus) |
| `reboot` / `bootloader` | reboot (applique OTA) / BOOTSEL (flash USB) |
| `flash <len>` | OTA non signÃƒÆ’Ã‚Â©e ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `err need_sign` si clÃƒÆ’Ã‚Â© embarquÃƒÆ’Ã‚Â©e + `ota_allow_unsigned=0` |
| `flashs <len> <sig_hex 128>` | **OTA signÃƒÆ’Ã‚Â©e Ed25519** : pass 1 hash SHA-512 seul (0 ÃƒÆ’Ã‚Â©criture), verify **avant** erase slot B, `ko badsig` = slot B intact |

En fond : `warn bat_low <V>`, `warn bat_crit <V>` (stop + lockout, hystÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©sis 6,8/7,0 V),
`warn tilt`, `warn stall` ; tant que `lockout=1`, `move`/`mot` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `err lockout`.

### 6.3 HTTP 8080

`GET /` (page pilotage) Ãƒâ€šÃ‚Â· `/move?vx=&vy=&w=` Ãƒâ€šÃ‚Â· `/stop` Ãƒâ€šÃ‚Â· `/speed?p=` Ãƒâ€šÃ‚Â·
`/status.json` (`{"ok","bat","imu","ip","ssid","mode","uptime_s","fw","rssi","lockout"}`) Ãƒâ€šÃ‚Â·
`/help` Ãƒâ€šÃ‚Â· preflight `OPTIONS ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 204` + `Access-Control-Allow-Origin: *`. `Connection: close`.
>>>>>>> Stashed changes

### 6.4 Layout flash 2 Mo

| Offset | Taille | Contenu |
|---|---|---|
| 0x000000 | 512 Ko | slot A = firmware actif |
| 0x080000 | 512 Ko | slot BK = backup anti-brick |
| 0x100000 | 508 Ko (SLOT_B_MAX 0x7F000) | slot B = OTA |
| 0x1E0000..0x1EEFFF | 60 Ko | black box (ring 15 secteurs) |
<<<<<<< Updated upstream
| 0x1EF000 | 4 Ko | macros persistÃ©es |
| 0x1F0000 | 4 Ko | config (cfgstore, CFG_VERSION=3) |
| 0x1F1000..0x1F2FFF | 8 Ko | TLV btstack (bonding BLE) |
| 0x1FE000 / 0x1FF000 | 4 Ko Ã—2 | meta OTA backup / courante |
=======
| 0x1EF000 | 4 Ko | macros persistÃƒÆ’Ã‚Â©es |
| 0x1F0000 | 4 Ko | config (cfgstore, CFG_VERSION=3) |
| 0x1F1000..0x1F2FFF | 8 Ko | TLV btstack (bonding BLE) |
| 0x1FE000 / 0x1FF000 | 4 Ko ÃƒÆ’Ã¢â‚¬â€2 | meta OTA backup / courante |
>>>>>>> Stashed changes

### 6.5 Build (toolchain portable C:\tools, SDK C:/pico-sdk)

```powershell
$env:PICO_SDK_PATH='C:\pico-sdk'
<<<<<<< Updated upstream
cd reste\source-integration2\integration2\firmware_c   # source rÃ©elle (secrets)
=======
cd reste\source-integration2\integration2\firmware_c   # source rÃƒÆ’Ã‚Â©elle (secrets)
>>>>>>> Stashed changes
build.ps1                                                # cmake -B build -G Ninja + ninja, PICO_BOARD=pico_w
py make_uf2.py --from-bin build\rover_fw.bin             # endMagic 0x0AB16F30 OBLIGATOIRE
py make_uf2.py --check build\rover_fw.uf2
```

<<<<<<< Updated upstream
Matrice de builds (integration2) : **A** dÃ©faut (BLE ON, TLS OFF) = build OTA de rÃ©fÃ©rence ;
**B** `-DROVER_BLE=OFF` ; **C** `-DROVER_TLS=ON -DROVER_BLE=OFF` (seul build TLS dÃ©ployable par
OTA, < SLOT_B_MAX) ; **D** TLS+BLE = compile mais > SLOT_B_MAX â†’ jamais par OTA.
Tailles mesurÃ©es : A 493 376 o, B 434 224 o, C 493 552 o, D 552 696 o (limite 520 192 o).

### 6.6 Flash (BOOTSEL + USB) et rollback

1. `bootloader` (TCP) ou BOOTSEL physique + replug â†’ lecteur `RPI-RP2`.
2. Lancer `reste\outils\flash_watcher3.ps1 -uf2 <fichier.uf2>` (surveille le montage, copie,
   attend la disparition du fichier = flash consommÃ©e).
3. Rebrancher sans BOOTSEL, attendre le retour WiFi, check read-only : `auth`/`ping`/`status`/`bat`.
4. **Rollback** : `reste/firmwares/rover_fw_BUILD1397_rollback.uf2` (mÃªme procÃ©dure).
5. `diag/` = firmware de diagnostic du bring-up CYW43 (watchdog armÃ© avant tout, stades en
   `scratch[0]`, heartbeat 1 s, isole `cyw43_arch_init()` vs `enable_ap_mode()`) â€” utile si brick.

### 6.7 Outils PC (dans github/tools/)

- `sign_ota.py rover_fw.bin --key-file ota_dev_key.txt` â†’ sig hex (Ed25519 pur Python RFC 8032, stdlib)
- `ota_flash.py <ip> rover_fw.bin --sign-key-file â€¦` â†’ OTA signÃ©e 2 passes
- `gen_cert.py` â†’ cert TLS auto-signÃ© ; `make_uf2.py --from-bin/--check/--fix`
- âš ï¸ `ota_dev_key.txt` = clÃ© de **DEV** â€” remplacer par la paire de prod (`sign_ota.py --keygen`)
=======
Matrice de builds (integration2) : **A** dÃƒÆ’Ã‚Â©faut (BLE ON, TLS OFF) = build OTA de rÃƒÆ’Ã‚Â©fÃƒÆ’Ã‚Â©rence ;
**B** `-DROVER_BLE=OFF` ; **C** `-DROVER_TLS=ON -DROVER_BLE=OFF` (seul build TLS dÃƒÆ’Ã‚Â©ployable par
OTA, < SLOT_B_MAX) ; **D** TLS+BLE = compile mais > SLOT_B_MAX ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ jamais par OTA.
Tailles mesurÃƒÆ’Ã‚Â©es : A 493 376 o, B 434 224 o, C 493 552 o, D 552 696 o (limite 520 192 o).

### 6.6 Flash (BOOTSEL + USB) et rollback

1. `bootloader` (TCP) ou BOOTSEL physique + replug ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ lecteur `RPI-RP2`.
2. Lancer `reste\outils\flash_watcher3.ps1 -uf2 <fichier.uf2>` (surveille le montage, copie,
   attend la disparition du fichier = flash consommÃƒÆ’Ã‚Â©e).
3. Rebrancher sans BOOTSEL, attendre le retour WiFi, check read-only : `auth`/`ping`/`status`/`bat`.
4. **Rollback** : `reste/firmwares/rover_fw_BUILD1397_rollback.uf2` (mÃƒÆ’Ã‚Âªme procÃƒÆ’Ã‚Â©dure).
5. `diag/` = firmware de diagnostic du bring-up CYW43 (watchdog armÃƒÆ’Ã‚Â© avant tout, stades en
   `scratch[0]`, heartbeat 1 s, isole `cyw43_arch_init()` vs `enable_ap_mode()`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â utile si brick.

### 6.7 Outils PC (dans github/tools/)

- `sign_ota.py rover_fw.bin --key-file ota_dev_key.txt` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ sig hex (Ed25519 pur Python RFC 8032, stdlib)
- `ota_flash.py <ip> rover_fw.bin --sign-key-file ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ OTA signÃƒÆ’Ã‚Â©e 2 passes
- `gen_cert.py` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ cert TLS auto-signÃƒÆ’Ã‚Â© ; `make_uf2.py --from-bin/--check/--fix`
- ÃƒÂ¢Ã…Â¡Ã‚Â ÃƒÂ¯Ã‚Â¸Ã‚Â `ota_dev_key.txt` = clÃƒÆ’Ã‚Â© de **DEV** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â remplacer par la paire de prod (`sign_ota.py --keygen`)
>>>>>>> Stashed changes
  avant toute exposition publique.

---

<<<<<<< Updated upstream
## 7. Rapport code â€” ligne par ligne (ex-RAPPORT_CODE.md, build 1415)

Chemin d'une commande Â« avancer Â» : `rover_app.py L1466 key_down â†’ L1445 send_move â†’ L1138 send â†’
TCP:4242 â†’ net.c L540 "move" â†’ motors.c L132 move_set â†’ I2C0 0x26 â†’ driver â†’ moteurs`.

> **Â§7.1â€“7.4 = vue d'ensemble (fonctions clÃ©s). Â§7.5â€“7.9 = rÃ©fÃ©rence COMPLÃˆTE : chaque fonction/def
> de chaque fichier, triÃ©e par numÃ©ro de ligne, avec sa description (extraite du code source).**

### 7.1 Firmware `reste/source-integration2/integration2/firmware_c/src/`

**net.c** (dispatch texte, triÃ© par ligne) : L486 `auth` (+lockout 5 Ã©checs/60 s) Â· L515 `ping` Â·
L519 `stop` Â· L524 `speed` (clamp 15..40) Â· **L540 `move vx vy w`** (gardes lockout/obstacle) Â·
L570 `mot` Â· L600 `telemetry` (flux `tl` 15 champs) Â· L607 `pinscan` Â· L614 `bat` Â· L637 `bias` Â·
L641 `imu` Â· L649 `dist` Â· L653-657 `scan*` Â· L659 `diag` Â· L662 `status` (avec rssi/lockout/vbus/pm) Â·
L666 `odo` Â· L681 `go <m>` Â· L696 `turn <deg>` Â· L707 `stall` Â· L713 `time` Â· L720 `log` Â·
L749 `rec` Â· L771 `play` Â· L780 `macro` Â· L807 `settoken` Â· L816 `wifi list/add/del` Â·
L839 `set` Â· L899 `get` Â· L960 `conf save/reset` Â· L973 `powersave` Â· L994 `sleep` Â·
L1018 `reboot` Â· L1021 `bootloader` (reset_usb_boot) Â· L1024 `flash` (`err need_sign`) Â·
L1041 `flashs <len> <sig>` (OTA signÃ©e).

**motors.c** : L100 `moteurs_write` (clamp Â±3600 + I2C0, mutex) Â· L120 `moteurs_stop` Â·
**L132 `move_set(vx,vy,w)`** (matrice inverse mecanum) Â· L151 `lire_batterie_v` (ADC) Â·
L171 `core1_spin` en RAM (park pendant flash) Â· L179 boucle core1 100 Hz Â· L250 dead-man 3 s.

**httpd_min.c** (patch CORS build 1415) : L72 `Access-Control-Allow-Origin: *` Â· L199 `/status.json`
(avec rssi+lockout) Â· L211 403 sans token Â· L219 `/move` Â· L325/L402 `OPTIONS â†’ 204`.

**Autres** : `wifi.c` L17-24 tables SSID/pass (RoverPC/rover1234 dans la copie privÃ©e) Â·
`ota.c` L260 `ota_verify_sig` (Ed25519, fonctions OTA en RAM 0x2000xxxx) Â· `alerts.c` L43-44
seuils bat/tilt + lockout Â· `cfgstore.h` L31 `CFG_VERSION=3` Â· `sensors.c` (MPU-6050 + SRF05 +
servo + anti-collision, inchangÃ©) Â· `ble.c` NUS + auth, OTA refusÃ©e Â· `power.c` (powersave/sleep/vbus).

### 7.2 App PC `app/rover_app.py`

L75-262 `class Rover` (TCP 4242, L110 handshake `auth`, L248 `send`) Â· L293 `MjpegReader` (pull) Â·
**L354 `PushReader`** (Ã©coute :9090, reÃ§oit le flux poussÃ© par le tel) Â· L451 `Mapper` (pose HUD/pivot) Â·
L895 `App.send` Â· L923 `connect` Â· L999 `poll_status` Â· L1139 `compute_move` Â·
**L1149 `send_move`** (correction de dÃ©rive L428/429 depuis `rover_calib.json`, puis `send("move â€¦")`) Â·
L1161/L1174 `key_down`/`key_up` (ZQSD maintenues) Â· L1197 `full_stop` (STOP gÃ©ant / ESPACE) Â·
L1229 `video_start` (pull) Â· L1267 `video_push` (rÃ©ception :9090).
=======
## 7. Rapport code ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ligne par ligne (ex-RAPPORT_CODE.md, build 1415)

Chemin d'une commande Ãƒâ€šÃ‚Â« avancer Ãƒâ€šÃ‚Â» : `rover_app.py L1466 key_down ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ L1445 send_move ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ L1138 send ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢
TCP:4242 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ net.c L540 "move" ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ motors.c L132 move_set ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ I2C0 0x26 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ driver ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ moteurs`.

> **Ãƒâ€šÃ‚Â§7.1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“7.4 = vue d'ensemble (fonctions clÃƒÆ’Ã‚Â©s). Ãƒâ€šÃ‚Â§7.5ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“7.9 = rÃƒÆ’Ã‚Â©fÃƒÆ’Ã‚Â©rence COMPLÃƒÆ’Ã‹â€ TE : chaque fonction/def
> de chaque fichier, triÃƒÆ’Ã‚Â©e par numÃƒÆ’Ã‚Â©ro de ligne, avec sa description (extraite du code source).**

### 7.1 Firmware `reste/source-integration2/integration2/firmware_c/src/`

**net.c** (dispatch texte, triÃƒÆ’Ã‚Â© par ligne) : L486 `auth` (+lockout 5 ÃƒÆ’Ã‚Â©checs/60 s) Ãƒâ€šÃ‚Â· L515 `ping` Ãƒâ€šÃ‚Â·
L519 `stop` Ãƒâ€šÃ‚Â· L524 `speed` (clamp 15..40) Ãƒâ€šÃ‚Â· **L540 `move vx vy w`** (gardes lockout/obstacle) Ãƒâ€šÃ‚Â·
L570 `mot` Ãƒâ€šÃ‚Â· L600 `telemetry` (flux `tl` 15 champs) Ãƒâ€šÃ‚Â· L607 `pinscan` Ãƒâ€šÃ‚Â· L614 `bat` Ãƒâ€šÃ‚Â· L637 `bias` Ãƒâ€šÃ‚Â·
L641 `imu` Ãƒâ€šÃ‚Â· L649 `dist` Ãƒâ€šÃ‚Â· L653-657 `scan*` Ãƒâ€šÃ‚Â· L659 `diag` Ãƒâ€šÃ‚Â· L662 `status` (avec rssi/lockout/vbus/pm) Ãƒâ€šÃ‚Â·
L666 `odo` Ãƒâ€šÃ‚Â· L681 `go <m>` Ãƒâ€šÃ‚Â· L696 `turn <deg>` Ãƒâ€šÃ‚Â· L707 `stall` Ãƒâ€šÃ‚Â· L713 `time` Ãƒâ€šÃ‚Â· L720 `log` Ãƒâ€šÃ‚Â·
L749 `rec` Ãƒâ€šÃ‚Â· L771 `play` Ãƒâ€šÃ‚Â· L780 `macro` Ãƒâ€šÃ‚Â· L807 `settoken` Ãƒâ€šÃ‚Â· L816 `wifi list/add/del` Ãƒâ€šÃ‚Â·
L839 `set` Ãƒâ€šÃ‚Â· L899 `get` Ãƒâ€šÃ‚Â· L960 `conf save/reset` Ãƒâ€šÃ‚Â· L973 `powersave` Ãƒâ€šÃ‚Â· L994 `sleep` Ãƒâ€šÃ‚Â·
L1018 `reboot` Ãƒâ€šÃ‚Â· L1021 `bootloader` (reset_usb_boot) Ãƒâ€šÃ‚Â· L1024 `flash` (`err need_sign`) Ãƒâ€šÃ‚Â·
L1041 `flashs <len> <sig>` (OTA signÃƒÆ’Ã‚Â©e).

**motors.c** : L100 `moteurs_write` (clamp Ãƒâ€šÃ‚Â±3600 + I2C0, mutex) Ãƒâ€šÃ‚Â· L120 `moteurs_stop` Ãƒâ€šÃ‚Â·
**L132 `move_set(vx,vy,w)`** (matrice inverse mecanum) Ãƒâ€šÃ‚Â· L151 `lire_batterie_v` (ADC) Ãƒâ€šÃ‚Â·
L171 `core1_spin` en RAM (park pendant flash) Ãƒâ€šÃ‚Â· L179 boucle core1 100 Hz Ãƒâ€šÃ‚Â· L250 dead-man 3 s.

**httpd_min.c** (patch CORS build 1415) : L72 `Access-Control-Allow-Origin: *` Ãƒâ€šÃ‚Â· L199 `/status.json`
(avec rssi+lockout) Ãƒâ€šÃ‚Â· L211 403 sans token Ãƒâ€šÃ‚Â· L219 `/move` Ãƒâ€šÃ‚Â· L325/L402 `OPTIONS ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 204`.

**Autres** : `wifi.c` L17-24 tables SSID/pass (RoverPC/***REMOVED*** dans la copie privÃƒÆ’Ã‚Â©e) Ãƒâ€šÃ‚Â·
`ota.c` L260 `ota_verify_sig` (Ed25519, fonctions OTA en RAM 0x2000xxxx) Ãƒâ€šÃ‚Â· `alerts.c` L43-44
seuils bat/tilt + lockout Ãƒâ€šÃ‚Â· `cfgstore.h` L31 `CFG_VERSION=3` Ãƒâ€šÃ‚Â· `sensors.c` (MPU-6050 + SRF05 +
servo + anti-collision, inchangÃƒÆ’Ã‚Â©) Ãƒâ€šÃ‚Â· `ble.c` NUS + auth, OTA refusÃƒÆ’Ã‚Â©e Ãƒâ€šÃ‚Â· `power.c` (powersave/sleep/vbus).

### 7.2 App PC `app/rover_app.py`

L75-262 `class Rover` (TCP 4242, L110 handshake `auth`, L248 `send`) Ãƒâ€šÃ‚Â· L293 `MjpegReader` (pull) Ãƒâ€šÃ‚Â·
**L354 `PushReader`** (ÃƒÆ’Ã‚Â©coute :9090, reÃƒÆ’Ã‚Â§oit le flux poussÃƒÆ’Ã‚Â© par le tel) Ãƒâ€šÃ‚Â· L451 `Mapper` (pose HUD/pivot) Ãƒâ€šÃ‚Â·
L895 `App.send` Ãƒâ€šÃ‚Â· L923 `connect` Ãƒâ€šÃ‚Â· L999 `poll_status` Ãƒâ€šÃ‚Â· L1139 `compute_move` Ãƒâ€šÃ‚Â·
**L1149 `send_move`** (correction de dÃƒÆ’Ã‚Â©rive L428/429 depuis `rover_calib.json`, puis `send("move ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦")`) Ãƒâ€šÃ‚Â·
L1161/L1174 `key_down`/`key_up` (ZQSD maintenues) Ãƒâ€šÃ‚Â· L1197 `full_stop` (STOP gÃƒÆ’Ã‚Â©ant / ESPACE) Ãƒâ€šÃ‚Â·
L1229 `video_start` (pull) Ãƒâ€šÃ‚Â· L1267 `video_push` (rÃƒÆ’Ã‚Â©ception :9090).
>>>>>>> Stashed changes

Fichiers UI : `rover_ui_theme.py` (palette sombre), `rover_ui_layout.py` (TopBar/Sidebar/Card),
`rover_widget(s).py` (RoundButton, jauges), `rover_conn.py` (profils local/relais/tailnet).

### 7.3 Webapp `github/webapp/index.html`

<<<<<<< Updated upstream
L233 `saveCfg` (IP+token en localStorage, `base=http://<ip>:8080`) Â· L267 `api()` â†’ `fetch(...?token=)` Â·
L276 `connect()` â†’ `/status.json` Â· L312 polling 2 Hz Â· L322-372 joystick tactile (vx,vy) + boutons âŸ²âŸ³ Â·
**L383 envoi `/move` Ã  20 Hz (50 ms) tant que actif** Â· L396 dead-man client (stop si pas d'ACK 1,5 s) Â·
L401 STOP gÃ©ant â†’ `/stop` Â· L415 slider vitesse â†’ `/speed?p=`.

### 7.4 App Android `android/app/src/main/java/com/astrarover/app/`

**MainActivity.kt** : onglet 1 = visage (paysage), onglet 2 = contrÃ´les **portrait** avec
2 joysticks (gauche = vx,vy dÃ©placement ; droit = w pivot) + STOP gÃ©ant + slider vitesse + PUSH vidÃ©o ;
boucle 20 Hz â†’ `link.move(vx,vy,w)`. **RoverLink.kt** : L27-36 `connect()` (Socket 4242 +
`auth` 1re ligne), L86 `move`, L87 `stop`, L88 `speed`. **MjpegServer.kt** : L24-47 `startPush()`
(**push** vers le PC, ~15 fps), L50-108 serveur pull `:8081` (plan B). **FaceView.kt** :
Ã©tats (IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR), yeux qui suivent (`lookX/lookY`), clignement,
bouche selon Ã©tat, boucle 16 ms.

---

### 7.5 App PC â€” `app/rover_app.py` : TOUTES les fonctions (triÃ©es par ligne)

<details>
<summary>ðŸ“‹ <b>rover_app.py â€” liste complÃ¨te des 84 fonctions (code nettoyÃ©)</b> â€” cliquer pour dÃ©plier</summary>


**â–¸ `class Rover` â€” connexion TCP, threads, keepalive (L75â€“L262)**
- L75 `class Rover` â€” Connexion TCP au rover avec thread lecteur, keepalive Â« ping Â» et reconnexion automatique.
- L89 `Rover.__init__(self, ip, log, port=PORT, token=None)` â€” Initialise la connexion, fait le handshake/auth puis lance les threads lecteur et pinger.
- L110 `Rover._handshake(self)` â€” Connecte la socket, lit la banniÃ¨re Â« hello Â» et envoie Â« auth <token> Â».
- L138 `Rover._readline_direct(self, s, timeout)` â€” Lit une ligne en direct sur la socket (rÃ©servÃ© au handshake).
- L156 `Rover._mark_lost(self, raison)` â€” Marque le lien perdu, ferme la socket et dÃ©pose l'Ã©vÃ©nement `__lost__`.
- L169 `Rover._reader(self)` â€” Thread de lecture : reÃ§oit les octets, dÃ©coupe les lignes et les pousse dans la file `q`.
- L193 `Rover._reconnect(self)` â€” Retente la connexion avec backoff (1 â†’ 5 s) jusqu'au rÃ©tablissement du lien.
- L209 `Rover._pinger(self)` â€” Thread keepalive envoyant Â« ping Â» toutes les `PING_EVERY_S` secondes.
- L216 `Rover.line(self, t=3.0)` â€” Attend et retourne la prochaine ligne reÃ§ue (ou `None`).
- L231 `Rover.lines(self, t=3.0)` â€” Attend et retourne toutes les lignes reÃ§ues pendant `t` secondes.
- L248 `Rover.send(self, c, quiet=False)` â€” Envoie une commande texte au rover (loggÃ©e sauf si `quiet`).
- L262 `Rover.close(self)` â€” ArrÃªt propre : dÃ©sactive la reconnexion, ferme et signale `__closed__`.

**â–¸ VidÃ©o (pull/push), calibration, `rot_rate_dps` (L279â€“L434)**
- L279 `_load_calib()` â€” Charge le fichier `rover_calib.json` (vmax, wmax, drift, rot_dps, etc.).
- L293 `class MjpegReader(threading.Thread)` â€” Thread lisant un flux MJPEG Â« pull Â» (HTTP) et gardant la derniÃ¨re frame.
- L295 `MjpegReader.__init__(self, url, log)` â€” Initialise le lecteur MJPEG (url, log, frame courante, fps).
- L302 `MjpegReader.run(self)` â€” Boucle de lecture HTTP du flux multipart et extraction des frames JPEG.
- L347 `MjpegReader.stop(self)` â€” Demande l'arrÃªt du thread de lecture.
- L350 `MjpegReader.latest(self)` â€” Retourne la derniÃ¨re frame JPEG reÃ§ue.
- L354 `class PushReader(threading.Thread)` â€” Thread recevant un flux MJPEG poussÃ© par le tÃ©lÃ©phone sur un port local.
- L356 `PushReader.__init__(self, port, log)` â€” Initialise le rÃ©cepteur push (port d'Ã©coute, frame courante, fps).
- L363 `PushReader.run(self)` â€” Serveur TCP local attendant la connexion du tÃ©lÃ©phone et dÃ©codant les frames.
- L421 `PushReader.stop(self)` â€” Demande l'arrÃªt du rÃ©cepteur push.
- L424 `PushReader.latest(self)` â€” Retourne la derniÃ¨re frame reÃ§ue en mode push.
- L434 `rot_rate_dps(speed_pct)` â€” Taux de rotation rÃ©el (dps) Ã  w=100 pour un `speed` donnÃ©, par interpolation de la table mesurÃ©e.

**â–¸ `class Mapper` â€” intÃ©gration pose (L451â€“L617)**
- L451 `class Mapper` â€” IntÃ©gration de pose (x, y, th) cÃ´tÃ© PC Ã  partir des lignes Â« tl Â».
- L452 `Mapper.__init__(self)` â€” CrÃ©e le mapper et appelle `reset()`.
- L455 `Mapper.reset(self)` â€” RÃ©initialise pose, trajectoire, biais gyro, batterie et compteurs de diagnostic.
- L480 `Mapper.feed_line(self, l, speed_pct=None)` â€” Parse une ligne Â« tl â€¦ Â» et dÃ©lÃ¨gue Ã  `feed()`.
- L497 `Mapper._om_cmd(self, w, speed_pct)` â€” Convertit la consigne `w` en vitesse angulaire (rad/s) via la table de rotation.
- L503 `Mapper.feed(self, t_us, c, imu, speed_pct=None, seq=None, vbat=None, temp=None)` â€” IntÃ¨gre une trame de tÃ©lÃ©mÃ©trie (dt, moteurs, IMU, ZUPT, glissement) et met Ã  jour la pose.
- L617 `Mapper.pose_line(self)` â€” Retourne une ligne texte de la pose courante (x, y, th, slip, cap).

**â–¸ `class App` â€” shell, statut, log, connexion (L623â€“L1005)**
- L623 `class App` â€” Application Tkinter (tableau de bord) du rover.
- L624 `App.__init__(self, root)` â€” Construit la fenÃªtre, le shell, les 5 pages, les bindings clavier et lance `poll()`.
- L665 `App._card(self, parent, title='')` â€” CrÃ©e une card (layout custom ou `LabelFrame` ttk en fallback).
- L675 `App._set_status(self, widget, state)` â€” Colorie un label de statut (ok/warn/err/off) via le thÃ¨me.
- L679 `App._set_led(self, state)` â€” Met Ã  jour la LED de connexion (vert/rouge/gris).
- L692 `App.show_page(self, key)` â€” Affiche la page demandÃ©e de la sidebar.
- L699 `App._build_shell(self, root)` â€” Construit la coque (TopBar, Sidebar 5 vues, StatusBar) ou le notebook fallback.
- L825 `App._build_statusbar(self, root)` â€” Construit la barre haute/statut en mode fallback sans `rover_ui_layout`.
- L875 `App.log(self, m)` â€” Ajoute un message colorÃ© au panneau de log de la console.
- L895 `App.send(self, c)` â€” Envoie une commande via `Rover` (ou log Â« non connectÃ© Â»).
- L903 `App._on_profile_selected(self, * _)` â€” Callback de profil : prÃ©remplit l'adresse mÃ©morisÃ©e du profil choisi.
- L915 `App._sauver_profil(self, host)` â€” MÃ©morise l'adresse utilisÃ©e dans le profil courant (`rover_conn.json`).
- L923 `App.connect(self)` â€” Lance la connexion en arriÃ¨re-plan vers l'IP saisie.
- L937 `App._connect_worker(self, host, generation)` â€” Thread de connexion : crÃ©e l'objet `Rover` et dÃ©pose le rÃ©sultat.
- L945 `App._traiter_connexion(self)` â€” Consomme le rÃ©sultat de connexion (OK/erreur) dans le thread UI.
- L961 `App._connect_failed(self, host, e)` â€” GÃ¨re l'Ã©chec de connexion (log + Ã©tat dÃ©connectÃ©).
- L968 `App._connect_ok(self, host, r)` â€” Valide la connexion : enregistre le profil, envoie `speed`/`telemetry` et lance `poll_status`.
- L986 `App.disconnect(self)` â€” DÃ©connecte : envoie `stop` + `telemetry 0`, ferme `Rover` et met Ã  jour l'UI.
- L999 `App.poll_status(self)` â€” Boucle toutes les 2,5 s : demande `bat` et `status` au rover.

**â–¸ `class App` â€” conduite : ZQSD, dÃ©rive, pivot gyro, STOP (L1006â€“L1203)**
- L1006 `App.build_drive(self)` â€” Construit l'onglet Conduite (pavÃ© ZQSD/AE, vitesse, pivots, jauges moteurs).
- L1027 `mk(row, col, label, key)` â€” Callback local de `build_drive` : crÃ©e un bouton du pavÃ© fallback et le lie Ã  `key_down`/`key_up`.
- L1068 `_set_pct(p=pct)` â€” Callback local de `build_drive` : fixe le slider de vitesse et envoie Â« speed p Â».
- L1101 `App.pivot(self, deg)` â€” Lance une rotation one-shot de `deg` degrÃ©s en boucle fermÃ©e sur le gyro.
- L1118 `App._pivot_check(self)` â€” VÃ©rifie toutes les 100 ms si le pivot a atteint sa cible, puis envoie `stop`.
- L1135 `App.on_speed(self, v)` â€” Callback du slider de vitesse : met Ã  jour la variable et le label.
- L1139 `App.compute_move(self)` â€” AgrÃ¨ge les touches pressÃ©es en une consigne (vx, vy, w) clampÃ©e Ã  Â±100.
- L1149 `App.send_move(self, vx, vy, w)` â€” Envoie Â« move vx vy w Â» avec correction de dÃ©rive en ligne droite.
- L1161 `App.key_down(self, k)` â€” Appui touche : ajoute Ã  `pressed` et envoie la consigne (ou STOP sur espace).
- L1174 `App.key_up(self, k)` â€” RelÃ¢chement touche : retire de `pressed` et renvoie la consigne ou `stop`.
- L1187 `App.on_key_press(self, e)` â€” Binding clavier global (ignore les champs de saisie).
- L1192 `App.on_key_release(self, e)` â€” Binding de relÃ¢chement global (ignore les champs de saisie).
- L1197 `App.full_stop(self)` â€” ArrÃªt d'urgence : vide `pressed`, envoie Â« stop Â» et affiche STOP.

**â–¸ `class App` â€” vidÃ©o pull/push (L1205â€“L1275)**
- L1205 `App.build_video(self)` â€” Construit l'onglet VidÃ©o (URL MJPEG, start/stop, push, canvas).
- L1229 `App.video_start(self)` â€” DÃ©marre le lecteur MJPEG pull sur l'URL saisie et lance le tick d'affichage.
- L1237 `App.video_stop(self)` â€” ArrÃªte le lecteur vidÃ©o et annule le tick d'affichage.
- L1246 `App._video_tick(self)` â€” DÃ©code la derniÃ¨re frame (PIL), la dessine, met Ã  jour le fps puis replanifie (80 ms).
- L1267 `App.video_push(self)` â€” DÃ©marre le mode push : rÃ©cepteur MJPEG sur le port 9090.

**â–¸ `class App` â€” moteurs (L1276â€“L1380)**
- L1276 `App.build_motors(self)` â€” Construit l'onglet Moteurs (puissance/durÃ©e, sliders M1â€“M4, presets).
- L1290 `_on_pow(v)` â€” Callback local de `build_motors` : met Ã  jour `pow_var` et son label.
- L1304 `_on_dur(v)` â€” Callback local de `build_motors` : met Ã  jour `dur_var` et son label.
- L1360 `App.pulse(self)` â€” Envoie Â« mot m1..m4 Â» puis programme `stop_mot` aprÃ¨s la durÃ©e rÃ©glÃ©e.
- L1368 `App.stop_mot(self)` â€” Envoie Â« stop Â» (arrÃªt moteurs).
- L1371 `App.preset_move(self, mv)` â€” Applique un preset directionnel (avancer/reculer/pivoter) mis Ã  l'Ã©chelle de la puissance.

**â–¸ `class App` â€” capteurs + console (L1381â€“L1516)**
- L1381 `App.build_sensors(self)` â€” Construit l'onglet Capteurs (labels imu/bat/diag + sondes commandes).
- L1417 `App.build_console(self)` â€” Construit l'onglet Console (raccourcis, entrÃ©e avec historique/autocomplÃ©tion, panneau de log).
- L1454 `hist_up(ev)` â€” Callback local de `build_console` : remonte dans l'historique des commandes (flÃ¨che haut).
- L1460 `hist_down(ev)` â€” Callback local de `build_console` : descend dans l'historique (flÃ¨che bas).
- L1469 `tab_complete(ev)` â€” Callback local de `build_console` : autocomplÃ¨te la commande avec Tab.
- L1495 `App.cli_send(self)` â€” Envoie la commande saisie (avec confirmation pour reboot/bootloader/flash) et la pousse dans l'historique.

**â–¸ `class App` â€” boucle principale, batterie, HUD, quit (L1517â€“L1670)**
- L1517 `App.poll(self)` â€” Boucle principale (100 ms) : dÃ©pile les Ã©vÃ©nements `Rover`, met Ã  jour labels/HUD puis se replanifie.
- L1611 `App._bat_check(self, vb)` â€” SÃ©curitÃ© batterie : warn < 6,4 V et envoi d'un STOP auto une fois par Ã©pisode bas.
- L1628 `App._update_hud(self)` â€” Met Ã  jour la barre de statut et les cards (pose, cap, diag, batterie, cadran).
- L1658 `App.quit(self)` â€” Fermeture propre : `stop` + `telemetry 0`, ferme `Rover` et dÃ©truit la fenÃªtre.

</details>

### 7.6 App PC â€” `rover_ui_theme.py`, `rover_ui_layout.py`, `rover_widget.py` (+ alias `rover_widgets.py`), `rover_conn.py`, `client_pc.py` : toutes les fonctions

<details>
<summary>ðŸ“‹ <b>UI, connexion, CLI â€” ~110 fonctions</b> â€” cliquer pour dÃ©plier</summary>

#### app/rover_ui_theme.py
- L45 `_family_or_fallback(root, preferred, fallback_named_font)` â€” Retourne la famille de police prÃ©fÃ©rÃ©e si elle est installÃ©e, sinon celle d'une police nommÃ©e de repli.
- L57 `_resolved_fonts(root)` â€” RÃ©sout les familles de polices effectives (UI, mono, big) disponibles sur le systÃ¨me.
- L66 `apply_theme(root)` â€” Applique le thÃ¨me sombre complet (fond, polices et styles ttk de tous les widgets) Ã  la fenÃªtre racine et retourne le style ttk.
- L183 `make_card(parent, title="")` â€” CrÃ©e une carte Ã  bordure avec titre optionnel et retourne le couple (carte, frame de contenu interne).
- L199 `set_status(widget, state)` â€” Colore le texte d'un widget selon un Ã©tat (ok/warn/err/off) et retourne la couleur appliquÃ©e.

#### app/rover_ui_layout.py
- L33 `_colors(colors=None)` â€” Fusionne les couleurs personnalisÃ©es avec `DEFAULT_COLORS` pour obtenir la palette effective.
- L40 `_shade(hexcol, f)` â€” Ã‰claircit (f > 0) ou assombrit (f < 0) une couleur hexadÃ©cimale et retourne la nouvelle valeur hex.
- L50 `_round_rect(canvas, x0, y0, x1, y1, r, **kw)` â€” Dessine sur le canvas un polygone lissÃ© Ã  coins arrondis de rayon `r`.
- L61 `class Card(tk.Canvas)` â€” Widget carte Ã  coins arrondis dessinÃ©s sur canvas, avec sÃ©parateur de titre et frame de contenu interne.
- L67 `Card.__init__(parent, title="", colors=None, radius=10, pad=14, width=240, height=140, **kw)` â€” Construit la carte, crÃ©e la frame interne, branche le redimensionnement et dessine l'Ã©tat initial.
- L81 `Card.set_title(t)` â€” Change le titre de la carte, replace le contenu et redessine.
- L86 `Card._title_h()` â€” Retourne la hauteur de la zone de titre (0 si la carte n'a pas de titre).
- L89 `Card._size()` â€” Retourne la taille courante du canvas en retombant sur les options width/height si le widget n'est pas encore affichÃ©.
- L97 `Card._place_inner()` â€” Repositionne et redimensionne la frame de contenu interne dans la carte.
- L105 `Card._on_configure(event)` â€” Callback de redimensionnement : redessine le fond et replace la frame interne.
- L113 `Card._redraw(w=None, h=None)` â€” Redessine le rectangle arrondi de fond et la ligne de titre.
- L133 `class Sidebar(tk.Frame)` â€” Barre de navigation verticale Ã  icÃ´nes avec indicateur d'item actif et callback de sÃ©lection.
- L138 `Sidebar.__init__(parent, items=(), on_select=None, colors=None, width=74, **kw)` â€” Construit la sidebar, ajoute chaque item et sÃ©lectionne le premier sans dÃ©clencher le callback.
- L158 `Sidebar.select(key, fire=True)` â€” Active visuellement l'item `key` (barre latÃ©rale, couleurs) et appelle `on_select` si `fire` est vrai.
- L179 `Sidebar.current()` â€” Retourne la clÃ© de l'item actuellement sÃ©lectionnÃ©.
- L182 `Sidebar._add(icon, label, key)` â€” Ajoute un item cliquable (icÃ´ne + lÃ©gende) avec ses binds de clic et de survol.
- L200 `Sidebar._hover(key, on)` â€” Change le fond d'un item au survol, sauf s'il est dÃ©jÃ  actif.
- L211 `class TopBar(tk.Frame)` â€” Barre supÃ©rieure avec point colorÃ©, titre et zones gauche/droite pour widgets additionnels.
- L212 `TopBar.__init__(parent, title="Rover Astra", colors=None, height=54, **kw)` â€” Construit la topbar avec son sÃ©parateur bas, sa zone droite, son point accent et son label de titre.
- L236 `class StatusPill(tk.Label)` â€” Pastille Â« â— texte Â» colorÃ©e selon un Ã©tat (ok/warn/err/off).
- L239 `StatusPill.__init__(parent, colors=None, **kw)` â€” CrÃ©e la pastille initialisÃ©e dans l'Ã©tat Â« off Â».
- L250 `StatusPill.set(state, text)` â€” Fixe l'Ã©tat et le texte de la pastille avec la couleur associÃ©e (Ã©tat inconnu ramenÃ© Ã  Â« off Â»).
- L258 `StatusPill.state()` â€” Retourne l'Ã©tat courant de la pastille.
- L262 `class StatusBar(tk.Frame)` â€” Barre de statut basse composÃ©e d'items texte et de pastilles sÃ©parÃ©s par Â« â”‚ Â».
- L263 `StatusBar.__init__(parent, colors=None, height=30, **kw)` â€” Construit la barre, son sÃ©parateur haut et sa rangÃ©e interne.
- L277 `StatusBar.add_item(text="")` â€” Ajoute un label texte (avec sÃ©parateur automatique) et le retourne.
- L285 `StatusBar.add_pill()` â€” Ajoute une `StatusPill` (avec sÃ©parateur automatique) et la retourne.
- L292 `StatusBar._sep()` â€” InsÃ¨re un sÃ©parateur Â« â”‚ Â» avant un nouvel Ã©lÃ©ment si la barre n'est pas vide.
- L300 `class _SegButton(tk.Button)` â€” Bouton interne d'un `SegmentedControl`, avec apparence sÃ©lectionnÃ©e/survol gÃ©rÃ©e en interne.
- L303 `_SegButton.__init__(parent, text, track, colors, command=None)` â€” Construit le bouton plat et branche les callbacks de survol et de clic.
- L317 `_SegButton.set_selected(sel)` â€” Applique l'apparence sÃ©lectionnÃ©e (fond accent) ou normale au bouton.
- L329 `_SegButton._set_hover(h)` â€” Ã‰claircit le bouton au survol s'il n'est pas sÃ©lectionnÃ©.
- L335 `_SegButton._click()` â€” Invoque le callback de commande associÃ© au bouton.
- L340 `class SegmentedControl(tk.Frame)` â€” Groupe de boutons Ã  sÃ©lection exclusive faÃ§on contrÃ´le segmentÃ©.
- L341 `SegmentedControl.__init__(parent, options=(), on_change=None, colors=None, **kw)` â€” Construit un `_SegButton` par option et sÃ©lectionne le premier sans dÃ©clencher le callback.
- L361 `SegmentedControl.select(key, fire=True)` â€” SÃ©lectionne le bouton `key`, met Ã  jour les apparences et appelle `on_change` si `fire`.
- L370 `SegmentedControl.current()` â€” Retourne la clÃ© du bouton actuellement sÃ©lectionnÃ©.

#### app/rover_widget.py (identique Ã  rover_widgets.py, alias d'import â€” `ScanPlot` supprimÃ© au nettoyage)

- L40 `_colors(colors=None)` â€” Fusionne les couleurs personnalisÃ©es avec le dictionnaire `DEFAULT_COLORS`.
- L47 `_shade(hexcol, f)` â€” Ã‰claircit (f â‰¥ 0) ou assombrit (f < 0) une couleur hexadÃ©cimale d'un facteur f.
- L57 `HeadingDial(tk.Canvas)` â€” Compas haute lisibilitÃ© avec graduations fines et lecture centrale.
- L60 `HeadingDial.__init__(self, parent, size=190, colors=None, **kw)` â€” Initialise le canvas du compas et positionne le cap initial Ã  0Â°.
- L68 `HeadingDial.set_heading(self, deg)` â€” DÃ©finit le cap en degrÃ©s (modulo 360) et redessine le cadran.
- L72 `HeadingDial.get_heading(self)` â€” Retourne le cap courant en degrÃ©s.
- L75 `HeadingDial._redraw(self)` â€” Redessine le cadran complet : graduations, points cardinaux, aiguilles et badge numÃ©rique.
- L119 `BatteryGauge(tk.Canvas)` â€” Jauge de batterie adaptative (mode compact horizontal si height â‰¤ 42).
- L122 `BatteryGauge.__init__(self, parent, width=148, height=34, colors=None, **kw)` â€” Initialise la jauge avec ses bornes par dÃ©faut (6.0â€“8.4 V) et la dessine Ã  vide.
- L137 `BatteryGauge.set_voltage(self, v, vmin=6.0, vmax=8.4)` â€” Met Ã  jour la tension affichÃ©e avec ses bornes et redessine la jauge.
- L143 `BatteryGauge.set_low(self, low)` â€” Active ou dÃ©sactive l'Ã©tat batterie faible avec son clignotement associÃ©.
- L160 `BatteryGauge._blink_tick(self)` â€” Alterne la phase de clignotement toutes les 450 ms tant que la batterie est faible.
- L167 `BatteryGauge._color_for(self, v)` â€” Retourne la couleur (ok/warn/err) selon le seuil de tension.
- L174 `BatteryGauge._redraw(self)` â€” Redessine la barre de batterie en mode compact ou Ã©tendu selon la hauteur.
- L220 `LogPane(tk.Frame)` â€” Panneau de journal avec tags colorÃ©s et limite de lignes configurable.
- L223 `LogPane.__init__(self, parent, colors=None, max_lines=2000, **kw)` â€” Construit la zone de texte, la barre de dÃ©filement et configure les tags colorÃ©s.
- L249 `LogPane.log(self, kind, msg)` â€” Ajoute une ligne horodatÃ©e au journal avec le tag de couleur, en tronquant au-delÃ  de `max_lines`.
- L260 `LogPane.clear(self)` â€” Efface tout le contenu du journal.
- L264 `StatCard(ttk.Frame)` â€” Carte d'affichage d'une statistique avec titre et valeur stylisÃ©s.
- L265 `StatCard.__init__(self, parent, title, unit="", colors=None, value_size=16, **kw)` â€” CrÃ©e la carte avec des styles ttk dÃ©diÃ©s pour le titre et la valeur.
- L286 `StatCard.set(self, value, state=None)` â€” Met Ã  jour la valeur affichÃ©e, son unitÃ© et sa couleur selon l'Ã©tat (ok/warn/err).
- L296 `DirectionPad(tk.Frame)` â€” PavÃ© 3Ã—3 hold-to-drive avec sous-titres directionnels et retour visuel actif.
- L305 `DirectionPad.__init__(self, parent, colors=None, on_press=None, on_release=None, **kw)` â€” Construit la grille de boutons, branche les callbacks press/release et mÃ©morise les touches maintenues.
- L333 `DirectionPad._press(self, key)` â€” Enregistre la touche comme maintenue, active le bouton visuellement et appelle `on_press`.
- L341 `DirectionPad._release(self, key)` â€” Retire la touche des maintenues, restaure le bouton et appelle `on_release`.
- L349 `DirectionPad.set_active(self, key, active)` â€” Applique ou retire l'Ã©tat visuel actif (accent ou err) d'un bouton du pavÃ©.
- L364 `RoundButton(tk.Button)` â€” Bouton personnalisable avec kinds colorÃ©s, Ã©tats actif/dÃ©sactivÃ© et callbacks press/release.
- L367 `RoundButton.__init__(self, parent, text="", command=None, kind="panel", colors=None, radius=14, padx=14, pady=6, font=None, on_press=None, on_release=None, enabled=True, **kw)` â€” Initialise le bouton selon son kind, branche le survol et les callbacks optionnels.
- L397 `RoundButton.set_text(self, text)` â€” Change le texte affichÃ© sur le bouton.
- L400 `RoundButton.set_enabled(self, enabled)` â€” Active ou dÃ©sactive le bouton.
- L403 `RoundButton.set_active(self, active)` â€” Force l'Ã©tat visuel actif (assombri) indÃ©pendamment du survol.
- L409 `RoundButton.set_kind(self, kind)` â€” Change le kind du bouton (accent/danger/ghost/panel) et met Ã  jour ses couleurs.
- L422 `RoundButton._hover(self, on)` â€” Ã‰claircit le bouton au survol si celui-ci n'est ni actif ni dÃ©sactivÃ©.
- L428 `RoundButton._press(self, e)` â€” Callback de clic : appelle `on_press` si dÃ©fini, sinon la commande associÃ©e.
- L434 `RoundButton._release(self, e)` â€” Callback de relÃ¢chement : appelle `on_release` si dÃ©fini.
- L438 `RoundButton._fire(self)` â€” ExÃ©cute la commande du bouton lors du clic quand aucun `on_press` n'est fourni.
- L443 `RssiGauge(tk.Canvas)` â€” Indicateur de niveau WiFi (RSSI) en barres avec valeur en dBm.
- L444 `RssiGauge.__init__(self, parent, colors=None, width=96, height=22, **kw)` â€” Initialise le canvas RSSI et dessine l'Ã©tat initial.
- L452 `RssiGauge.set_dbm(self, v)` â€” Met Ã  jour la valeur RSSI en dBm (0 si invalide) et redessine la jauge.
- L459 `RssiGauge._level(self)` â€” Convertit la valeur en dBm en niveau de 0 Ã  4 barres.
- L471 `RssiGauge._color(self)` â€” Retourne la couleur des barres selon le niveau (muted/err/warn/ok).
- L482 `RssiGauge._draw(self)` â€” Dessine les 4 barres de signal et le texte en dBm.
- L499 `MotorBars(tk.Canvas)` â€” Barres symÃ©triques des niveaux des 4 moteurs, bornÃ©es Ã  Â±3600.
- L502 `MotorBars.__init__(self, parent, colors=None, width=300, height=104, **kw)` â€” Initialise le canvas des moteurs Ã  zÃ©ro et le dessine.
- L510 `MotorBars.set_levels(self, v)` â€” Met Ã  jour les 4 niveaux moteurs (bornÃ©s Ã  Â±`LIMIT`) et redessine.
- L514 `MotorBars._draw(self)` â€” Dessine les 4 barres horizontales centrÃ©es avec leurs valeurs signÃ©es.

#### app/rover_conn.py
- L49 `_fusion(base, autre)` â€” Fusionne `autre` dans une copie Ã  deux niveaux de `base`.
- L60 `charger(chemin=None)` â€” Charge rover_conn.json, retourne toujours une config complÃ¨te avec les 3 profils garantis.
- L81 `enregistrer(cfg, chemin=None)` â€” Ã‰crit la config en JSON indentÃ© (best effort).
- L92 `_ip(chaine)` â€” Convertit une chaÃ®ne en adresse IP, ou None si invalide.
- L99 `est_tailnet(host)` â€” Vrai si l'hÃ´te est dans la plage CGNAT Tailscale 100.64.0.0/10.
- L105 `est_local(host)` â€” Vrai si localhost, `.local`, ou IP privÃ©e/loopback/lien-local.
- L118 `deviner(host)` â€” Devine le profil (Â« tailnet Â» / Â« local Â» / Â« relais Â») d'une adresse.
- L127 `resoudre(cfg, nom=None)` â€” Retourne le couple (host, port) du profil demandÃ© ou actif.
- L134 `memoriser(cfg, host, port=PORT_DEFAUT, nom=None)` â€” Enregistre hÃ´te+port dans le profil devinÃ©, le rend actif.

#### app/client_pc.py
- L61 `sparkline(values, width=60)` â€” SÃ©rie de valeurs â†’ sparkline ASCII 10 niveaux, tronquÃ©e aux `width` derniÃ¨res.
- L76 `recv_line(sock, buf)` â€” Lit une ligne terminÃ©e par `\n` en accumulant dans le buffer partagÃ© (lÃ¨ve ConnectionError si fermÃ©).
- L87 `parse_tl(line)` â€” Parse une ligne Â« tl Â» Ã  15 champs en dict, None si invalide.
- L107 `main()` â€” EntrÃ©e CLI : connexion (TLS optionnel 4243), auth token, mode interactif/`--cmd`/`--script`, threads pinger/reader, options `--plot`/`--csv`.
- L171 `send(data)` (dans main) â€” Envoi d'octets sous verrou (sÃ»r en TLS concurrent).
- L199 `metric_of(tl)` (dans main) â€” Extrait la mÃ©trique choisie (imu=|a|, bat, odo=distance intÃ©grÃ©e).
- L215 `render_plot()` (dans main) â€” Affiche la sparkline de la mÃ©trique toutes les â‰¥ 0,5 s.
- L229 `log_csv(kind, raw, tl=None)` (dans main) â€” Ã‰crit une ligne CSV (horodatage + brut + 15 champs tl) sous verrou.
- L244 `pinger()` (thread, dans main) â€” Envoie Â« ping Â» toutes les 10 s (keepalive anti-CGNAT).
- L252 `reader()` (thread, dans main) â€” Boucle de lecture des lignes : affichage, plot/CSV, dÃ©tection de perte.

</details>

### 7.7 Firmware â€” `net.c`, `motors.c`, `sensors.c`, `ota.c`, `ed25519.c` : toutes les fonctions

<details>
<summary>ðŸ“‹ <b>net.c, motors.c, sensors.c, ota.c, ed25519.c â€” ~90 fonctions</b> â€” cliquer pour dÃ©plier</summary>

#### firmware_c/src/net.c (dispatch texte, core0)
- L118 `static int rate_idx(int src)` â€” convertit une source (TCP/BLE/TLS) en index du ring de rate-limit.
- L153 `static void cfg_schedule_save(const char *resp)` â€” programme une sauvegarde flash diffÃ©rÃ©e de la config, avec la rÃ©ponse Ã  renvoyer aprÃ¨s Ã©criture.
- L159 `void send_line(const char *s)` â€” envoie une ligne vers la source courante (fifo TCP, BLE, TLS, ou printf console USB).
- L181 `void send_line_all(const char *s)` â€” diffuse une ligne Ã  tous les canaux distants connectÃ©s et authentifiÃ©s (fan-out tÃ©lÃ©mÃ©trie).
- L198 `static bool tx_room(void)` â€” indique s'il reste de la place dans la fifo TX circulaire de 8 lignes.
- L200 `void tx_flush(void)` â€” vide la fifo TX vers le client TCP via tcp_write/tcp_output (hors callback lwIP).
- L218 `static void rate_reset(int src)` â€” rÃ©initialise la fenÃªtre de rate-limit d'une source (nouveau client).
- L226 `static bool rate_allow(int src)` â€” autorise/refuse une commande selon la fenÃªtre glissante de RATE_MAX_PER_S commandes/s.
- L238 `int net_any_client(void)` â€” 1 si au moins un client distant (TCP/BLE/TLS) est connectÃ©.
- L251 `int net_move_busy(void)` â€” 1 si un mouvement (go/turn) ou une rÃ©ception OTA est en cours (bloque le power-save auto).
- L259 `static void i2c_scan_line(void)` â€” scanne les deux bus I2C sous mutex et envoie la liste des adresses trouvÃ©es, en lignes bornÃ©es (hors callback).
- L283 `void client_oublie(void)` â€” remet Ã  zÃ©ro tout l'Ã©tat client (auth, fifo, flags) et arrÃªte moteurs, OTA, scan, black box/macros.
- L317 `void client_perdu(void)` â€” ferme proprement le pcb du client courant (callbacks Ã  NULL avant tcp_close) puis nettoie via client_oublie.
- L330 `void net_ble_reset(void)` â€” rÃ©initialise l'Ã©tat du canal BLE (auth, rate-limit) et abandonne les go/turn en cours.
- L338 `int net_ble_consume_drop(void)` â€” consomme le flag de dÃ©connexion diffÃ©rÃ©e BLE (auth Ã©chouÃ©e).
- L346 `void net_handle_line_remote(char *line, int src)` â€” wrapper gÃ©nÃ©rique : applique le rate-limit puis passe la ligne au parser commun.
- L358 `int net_req_ota_pending(void)` â€” 1 si une rÃ©ception OTA (Â« flash Â»/Â« flashs Â») attend le binaire du mÃªme segment.
- L362 `void net_tls_reset(void)` â€” rÃ©initialise l'Ã©tat du canal TLS et abandonne les go/turn en cours.
- L370 `int net_tls_consume_drop(void)` â€” consomme le flag de dÃ©connexion diffÃ©rÃ©e TLS.
- L375 `void net_tls_accepted(void)` â€” initialise l'Ã©tat Ã  l'acceptation d'un client TLS et envoie Â« hello Â».
- L384 `static bool token_eq(const char *s)` â€” compare le token reÃ§u au token courant de la config.
- L392 `static void cmd_help(void)` â€” envoie ligne par ligne la liste de toutes les commandes du protocole.
- L446 `static void handle_line(char *line)` â€” parse et exÃ©cute une ligne de commande (auth + lockout, move, mot, scan, OTA flash/flashs, config, log, macrosâ€¦).
- L1083 `void cmd_handle_line(char *line, int src)` â€” point d'entrÃ©e commun multi-sources : fixe la source des rÃ©ponses, signale l'activitÃ© (power-save), lance le parser.
- L1090 `static void handle_line_tcp(char *line)` â€” wrapper TCP : rate-limit puis parser commun avec SRC_TCP.
- L1096 `void net_exec_line(char *line)` â€” exÃ©cute une ligne comme si elle venait de la source courante (rejeu de macro), boucle principale uniquement.
- L1104 `void console_usb_poll(void)` â€” lit la console USB CDC (non bloquant), soumet chaque ligne au parser en SRC_USB (sans auth).
- L1133 `void bootsel_poll(void)` â€” surveille BOOTSEL : appui > 2 s = arrÃªt d'urgence moteurs + LED erreur (tant que maintenu).
- L1162 `static err_t tcp_recv_cb(...)` â€” callback lwIP recv TCP : alimente le buffer de lignes texte ou le flux binaire OTA/hash (jamais de tcp_write ici).
- L1265 `static void tcp_err_cb(...)` â€” callback lwIP err (RST/timeout) : nettoie l'Ã©tat du client sans toucher au pcb dÃ©jÃ  dÃ©sallouÃ©.
- L1272 `static err_t tcp_accept_cb(...)` â€” callback lwIP accept : enregistre le nouveau client (remplace l'ancien), reset auth/rate-limit, envoie Â« hello Â».
- L1298 `void serveur_tcp_init(void)` â€” crÃ©e/lie/Ã©coute le serveur TCP port 4242.
- L1316 `void serveur_tcp(void)` â€” boucle principale infinie core0 : poll CYW43, console USB, BOOTSEL, hard-recover WiFi, traitements diffÃ©rÃ©s (OTA, dist, status, sleep, go/turn, saves), tÃ©lÃ©mÃ©trie 50 ms, dead-man, drop client inactif.
- L1642-1652 `host_test_*` â€” hooks de test host (`-DHOST_TEST`) : passer une ligne, reset l'Ã©tat, lire/vider la fifo TX.

#### firmware_c/src/motors.c (boucle moteurs core1 100 Hz)
- L55 `void set_cons(int32_t c0..c3)` â€” Ã©crit la consigne 4 canaux cÃ´tÃ© core0 avec seqlock (lecture cohÃ©rente core1).
- L71-73 `host_test_cons_seq/force_cons_seq/raw_cons` â€” hooks de test host pour le seqlock et les consignes brutes.
- L76 `void get_cons(int32_t c[4])` â€” lit la consigne de faÃ§on cohÃ©rente (seqlock, jusqu'Ã  1000 rÃ©-essais).
- L90 `void motors_hw_init(void)` â€” initialise le mutex et le bus I2C0 Ã  100 kHz sur GP4/GP5 (Yahboom @ 0x26).
- L100 `int moteurs_write(const int16_t m[4])` â€” Ã©crit les 4 consignes PWM (registre 0x07, 4Ã—int16 big-endian, clamp Â±3600, 1 retry) ; 0 si OK.
- L120 `void moteurs_stop(void)` â€” consigne Ã  0 + Ã©criture immÃ©diate de 0 sur le bus.
- L132 `void move_set(int vx, int vy, int w)` â€” conversion mecanum vx/vy/w (clamp [-100..100]) â†’ 4 canaux Ã—36 Ã— speed_pct, avec normalisation.
- L151 `float lire_batterie_v(void)` â€” tension batterie via le STM32 (REG_BAT, valeur/10 = V) ; -1 si bus KO.
- L157-158 `motors_i2c_lock/unlock` â€” mutex du bus I2C0 partagÃ© avec core1.
- L161 `int motors_i2c_read(adr, reg, b, len)` â€” lit un registre sur I2C0 sous mutex (i2cr, encodeurs) ; -1 si KO.
- L171 `core1_spin(void)` â€” routine en RAM (`__no_inline_not_in_flash_func`) qui parque core1 (WFE) pendant les Ã©critures flash.
- L179 `void core1_moteurs(void)` â€” boucle 100 Hz de core1 : rampe anti-dÃ©marrage, anti-patinage, parc flash, watchdog nourri seulement si core0 vivant.
- L250 `void motors_deadman_check(void)` â€” dead-man core0 : coupe les moteurs aprÃ¨s 3 s sans commande de mouvement.

#### firmware_c/src/sensors.c (MPU-6050 + SRF05 + servo + anti-collision)
- L8 `float lire_distance_cm(void)` â€” mesure SRF05 (impulsion 10 Âµs TRIG, largeur ECHO) ; -1 si timeout.
- L31 `void servo_angle(float a)` â€” positionne le servo SG90 (clamp 0..180Â°) en PWM 50 Hz (500..2500 Âµs).
- L40 `int imu_init(void)` â€” init MPU-6050 sur I2C1 (WHO_AM_I, PLL, gyro Â±250 dps, accel Â±8 g, ODR 20 Hz, DLPF 5 Hz + readback) ; -1 si Ã©chec.
- L72 `int lire_imu(int16_t v[7])` â€” lit les 7 valeurs brutes (ax ay az temp gx gy gz) en burst 14 octets ; -1 si bus KO.
- L89 `int imu_bias_is_calibrated(void)` â€” 1 si une calibration de biais valide existe.
- L90 `void imu_get_bias(int16_t b[7], float s[7])` â€” copie biais + sigma de calibration.
- L94 `float imu_temp_c(int16_t traw)` â€” tempÃ©rature brute MPU-6050 â†’ Â°C.
- L99 `int lire_imu_corrige(int16_t v[7])` â€” lecture IMU moins le biais gyro calibrÃ© ; -1 si KO.
- L108 `int imu_bias_calibrate(char *out, size_t outn)` â€” calibration au repos ~10 s (200 Ã©ch. Ã  20 Hz, rejet pics 4Ïƒ), remplit Â« bias ... Â» ; -1 si le rover a bougÃ©.
- L152 `void sensors_hw_init(void)` â€” init I2C1 400 kHz, PWM servo 50 Hz Ã  90Â°, broches TRIG/ECHO, wake IMU.
- L181 `void scan_start_oneshot(void)` â€” balayage ponctuel 0..180Â° + Â« scan_begin Â».
- L182 `void scan_start_continu(void)` â€” balayage continu va-et-vient 0â†”180Â° + Â« scan_begin Â».
- L183 `void scan_stop_all(void)` â€” arrÃªte le balayage, recentre le servo Ã  90Â°, envoie Â« scan_end Â».
- L184 `void scan_stop_all_silent(void)` â€” idem sans envoyer de ligne.
- L190 `void sensors_pinscan(void)` â€” recherche la paire TRIG/ECHO parmi les GPIO candidates (~1 s, hors callback lwIP), envoie Â« pinscan: ... Â».
- L249 `void anti_collision_set_cm(float d)` â€” injection manuelle/test de la distance obstacle.
- L250 `float obstacle_cm(void)` â€” derniÃ¨re distance mesurÃ©e Ã  l'avant (-1 si aucune).
- L252 `void anti_collision_poll(void)` â€” mesure pÃ©riodique avant (servo 90Â°), ignorÃ©e pendant un scan.
- L266 `int collision_gate_move(int *vx, *vy, *w)` â€” filtre une commande move selon l'obstacle (bloque/annule/ralentit) ; 0 si bloquÃ©.
- L282 `void scan_step(void)` â€” un pas de balayage toutes les 150 ms : servo, mesure, Â« pt <angle> <cm|None> Â», puis Â« scan_end Â».

#### firmware_c/src/ota.c (OTA slot B, fonctions critiques en RAM)
- L23 `crc32_update` / L31 `crc32_calc` â€” CRC32 (0xEDB88320) en RAM, jamais inlinÃ© en flash.
- L41 `flash_copy_run(dst, src, n_sect)` â€” copie n_sect secteurs flash via buffer RAM (IRQ off).
- L54 `ota_apply_run(a_len, b_len)` â€” applique l'OTA au boot : efface meta, Aâ†’BK, Bâ†’A, reboot (ne retourne jamais).
- L94 `ota_restore_bk_run(bk_len)` â€” restaure le backup BK vers A puis reboot.
- L104 `static bool vec_ok(void)` â€” valide la table de vecteurs du firmware (SP en RAM, reset vector cohÃ©rent).
- L112 `void ota_boot_check(void)` â€” au boot : applique l'OTA en attente si CRC slot B OK, sinon restaure BK si A corrompu, sinon signale BOOTSEL.
- L164 `static void ota_unpark(void)` â€” rÃ©veille core1 aprÃ¨s les opÃ©rations flash.
- L178 `void ota_abort(void)` â€” annule toute rÃ©ception OTA en cours (erase slot B, mode binaire, pass 1 hash).
- L200 `static int hexval1(char c)` â€” caractÃ¨re hex â†’ 0..15, -1 si invalide.
- L207 `int ota_sig_enabled(void)` â€” 1 si une clÃ© publique Ed25519 valide est embarquÃ©e (parsÃ©e une fois, en cache).
- L223 `int ota_rx_begin_sig(len, sig[64])` â€” arme la pass 1 signÃ©e : hash SHA-512 seul, aucune Ã©criture flash.
- L237 `int ota_feed_hash(d, n)` â€” hashe n octets en pass 1 ; 1 quand l'image est complÃ¨te.
- L256 `uint32_t ota_sig_pending_len(void)` â€” longueur attendue de la pass 1 en cours.
- L260 `int ota_verify_sig(void)` â€” vÃ©rifie la signature Ed25519 de SHA-512(image) (boucle principale uniquement, ~10-30 ms).
- L271 `int ota_erasing_now(void)` â€” 1 si l'erase progressif du slot B est en cours.
- L273 `int ota_rx_begin(len)` â€” arme la rÃ©ception OTA classique (erase secteur par secteur du slot B).
- L285 `void ota_rx_pump(void)` â€” efface un secteur du slot B par appel (poll rÃ©seau + watchdog entre chaque), puis arme le mode binaire et envoie Â« ready Â».
- L312 `int ota_feed(d, n)` â€” ingÃ¨re le flux binaire, programme la flash secteur par secteur, valide les vecteurs, Ã©crit la meta, envoie Â« ok <crc> Â».
- L377 `void ota_diag_line(buf, n)` â€” construit la ligne de diagnostic OTA (watchdog, ota_code, magic, len, CRC slot B, match).

#### firmware_c/src/ed25519.c (Ed25519 RFC 8032 en C pur, ~6 Ko)
- L21 `static uint64_t ror64(x, n)` â€” rotation droite 64 bits (helper SHA-512).
- L23 `static void sha512_block(c, p)` â€” compresse un bloc de 128 o dans l'Ã©tat SHA-512 (80 tours).
- L49 `sha512_init` / L54 `sha512_update` / L66 `sha512_final` / L83 `sha512` â€” contexte SHA-512 streaming + one-shot.
- L99-225 `fe_*` â€” arithmÃ©tique du corps F_p (p = 2^255-19) : add/sub/mul/sq/inv/pow, encodage/dÃ©codage 32 o.
- L241 `ge_add` / L259 `ge_identity` / L267 `ge_decompress` / L307 `ge_tobytes` / L320 `ge_scalarmult` â€” arithmÃ©tique de courbe (coordonnÃ©es Ã©tendues, dÃ©compression, double-and-add).
- L333 `static void mod_l(out, digest)` â€” rÃ©duit un condensÃ© 512 bits mod L (ordre du groupe).
- L377 `int ed25519_verify(pub, msg, msglen, sig)` â€” vÃ©rification RFC 8032 : S < L, [S]B == R + [k]A avec k = SHA-512(Râ€–Aâ€–msg) mod L.

</details>

### 7.8 Firmware â€” `main.c`, `wifi.c`, `cfgstore.c`, `alerts.c`, `odo.c`, `blackbox.c`, `macro.c`, `power.c`, `httpd_min.c`, `tls.c`, `ble.c`, `mdns_svc.c`, `clock.c`, `led.c` : toutes les fonctions

<details>
<summary>ðŸ“‹ <b>14 autres modules C â€” ~80 fonctions</b> â€” cliquer pour dÃ©plier</summary>

#### firmware_c/src/main.c
- L51 `int main(void)` â€” point d'entrÃ©e : stdio/watchdog, ota_boot_check, cfg_boot, RTC/blackbox/macros, WiFi (STA puis AP fallback Â« RoverAP Â»), capteurs, mDNS, HTTP, BLE/TLS, power, lancement core1 (boucle moteurs) puis boucle serveur TCP 4242.

#### firmware_c/src/wifi.c
- L28 `wifi_cfg_defaults` / L34 `wifi_cfg_set` / L44 `wifi_cfg_clear` â€” table RAM des SSID/mots de passe (dÃ©fauts, Ã©criture, vidage d'une entrÃ©e).
- L52 `static wifi_cfg_find(ssid)` â€” indice de l'entrÃ©e correspondant au SSID, -1 sinon.
- L59 `wifi_cfg_add(ssid, pass)` â€” ajoute un SSID (maj du mdp si existant), -1 si table pleine.
- L69 `wifi_cfg_del(ssid)` â€” supprime l'entrÃ©e du SSID.
- L76 `wifi_cfg_ssid(i)` / L80 `wifi_cfg_pass(i)` â€” accesseurs (NULL si hors limites).
- L100 `static wifi_scan_cb(env, res)` â€” callback CYW43 de scan : retient le meilleur BSSID (RSSI max) parmi les SSID connus, fallback prÃ©fixe Â« sfr_3af8 Â».
- L135 `static wifi_scan_run(b, max_ms)` â€” lance un scan actif, pompe poll/watchdog jusqu'Ã  la fin ou timeout.
- L165 `int wifi_sta_try(void)` â€” tentative STA (PM off, scan, join verrouillÃ© sur le meilleur BSSID) ; 1 si OK.
- L209 `void wifi_ap_start(void)` â€” dÃ©marre l'AP fallback Â« RoverAP Â» et pompe jusqu'au lien AP/DHCP.
- L221 `wifi_print_ip` / L227 `wifi_ssid_courant` / L231 `wifi_ip_str` â€” IP console, SSID courant, IP formatÃ©e.
- L237 `void wifi_keepalive(void)` â€” surveillance du lien : reconnexion auto STA, reboot aprÃ¨s 60 s de perte, rebascule APâ†’STA toutes les 30 s sans client.
- L297 `bool wifi_init(void)` â€” init driver CYW43 (pays France) + PM off.
- L304 `wifi_touch_last_check` / L307 `wifi_rssi_dbm` â€” repousse le prochain contrÃ´le ; RSSI STA en dBm.
- L316 `bool wifi_hard_recover(void)` â€” hard reset CYW43 sans reboot (deinit, pulse WL_REG_ON, rÃ©init) + recrÃ©e TCP/mDNS/HTTP ; reboot complet aprÃ¨s 3 Ã©checs.

#### firmware_c/src/cfgstore.c (config flash 0x1F0000, CFG_VERSION=3)
- L22 `static crc32_calc` / L32 `static cfg_crc_of` â€” CRC32 de buffer / de la partie utile de la config.
- L37 `void cfg_defaults(void)` â€” valeurs par dÃ©faut de config.h (token, vitesses, seuils, powersave, OTA non signÃ© refusÃ©).
- L53 `static cfg_sane(f)` â€” cohÃ©rence d'une image flash (plages, NUL, NaN exclus).
- L72 `bool cfg_flash_valid(void)` â€” magic + version + CRC + sanity du secteur 0x1F0000.
- L82 `cfg_sync_wifi_from_wifi` â€” copie la table WiFi RAM vers l'image Ã  sauvegarder.
- L94 `void cfg_boot(void)` â€” charge la config au boot (flash si valide, sinon dÃ©fauts) et applique token + SSID avant wifi_init.
- L124 `int cfg_save(void)` â€” Ã©criture atomique (core1 parkÃ© en RAM, erase + program + relecture) ; 0 si OK.

#### firmware_c/src/alerts.c (batterie + tilt + lockout + LED)
- L54 `alerts_init` / L64 `alerts_lockout` / L65 `alerts_tilt_active` / L66 `alerts_bat_v` / L67 `alerts_temp_c` â€” Ã©tat et accesseurs.
- L70 `static poll_imu(now)` â€” tilt persistant > 1 s (seuil cfg) â†’ Â« warn tilt Â» + lockout, relÃ¢chement Ã  plat.
=======
L233 `saveCfg` (IP+token en localStorage, `base=http://<ip>:8080`) Ãƒâ€šÃ‚Â· L267 `api()` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `fetch(...?token=)` Ãƒâ€šÃ‚Â·
L276 `connect()` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `/status.json` Ãƒâ€šÃ‚Â· L312 polling 2 Hz Ãƒâ€šÃ‚Â· L322-372 joystick tactile (vx,vy) + boutons ÃƒÂ¢Ã…Â¸Ã‚Â²ÃƒÂ¢Ã…Â¸Ã‚Â³ Ãƒâ€šÃ‚Â·
**L383 envoi `/move` ÃƒÆ’Ã‚Â  20 Hz (50 ms) tant que actif** Ãƒâ€šÃ‚Â· L396 dead-man client (stop si pas d'ACK 1,5 s) Ãƒâ€šÃ‚Â·
L401 STOP gÃƒÆ’Ã‚Â©ant ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `/stop` Ãƒâ€šÃ‚Â· L415 slider vitesse ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `/speed?p=`.

### 7.4 App Android `android/app/src/main/java/com/astrarover/app/`

**MainActivity.kt** : onglet 1 = visage (paysage), onglet 2 = contrÃƒÆ’Ã‚Â´les **portrait** avec
2 joysticks (gauche = vx,vy dÃƒÆ’Ã‚Â©placement ; droit = w pivot) + STOP gÃƒÆ’Ã‚Â©ant + slider vitesse + PUSH vidÃƒÆ’Ã‚Â©o ;
boucle 20 Hz ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `link.move(vx,vy,w)`. **RoverLink.kt** : L27-36 `connect()` (Socket 4242 +
`auth` 1re ligne), L86 `move`, L87 `stop`, L88 `speed`. **MjpegServer.kt** : L24-47 `startPush()`
(**push** vers le PC, ~15 fps), L50-108 serveur pull `:8081` (plan B). **FaceView.kt** :
ÃƒÆ’Ã‚Â©tats (IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR), yeux qui suivent (`lookX/lookY`), clignement,
bouche selon ÃƒÆ’Ã‚Â©tat, boucle 16 ms.

---

### 7.5 App PC ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `app/rover_app.py` : TOUTES les fonctions (triÃƒÆ’Ã‚Â©es par ligne)

<details>
<summary>ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã¢â‚¬Â¹ <b>rover_app.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â liste complÃƒÆ’Ã‚Â¨te des 84 fonctions (code nettoyÃƒÆ’Ã‚Â©)</b> ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â cliquer pour dÃƒÆ’Ã‚Â©plier</summary>


**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class Rover` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â connexion TCP, threads, keepalive (L75ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L262)**
- L75 `class Rover` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Connexion TCP au rover avec thread lecteur, keepalive Ãƒâ€šÃ‚Â« ping Ãƒâ€šÃ‚Â» et reconnexion automatique.
- L89 `Rover.__init__(self, ip, log, port=PORT, token=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise la connexion, fait le handshake/auth puis lance les threads lecteur et pinger.
- L110 `Rover._handshake(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Connecte la socket, lit la banniÃƒÆ’Ã‚Â¨re Ãƒâ€šÃ‚Â« hello Ãƒâ€šÃ‚Â» et envoie Ãƒâ€šÃ‚Â« auth <token> Ãƒâ€šÃ‚Â».
- L138 `Rover._readline_direct(self, s, timeout)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Lit une ligne en direct sur la socket (rÃƒÆ’Ã‚Â©servÃƒÆ’Ã‚Â© au handshake).
- L156 `Rover._mark_lost(self, raison)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Marque le lien perdu, ferme la socket et dÃƒÆ’Ã‚Â©pose l'ÃƒÆ’Ã‚Â©vÃƒÆ’Ã‚Â©nement `__lost__`.
- L169 `Rover._reader(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Thread de lecture : reÃƒÆ’Ã‚Â§oit les octets, dÃƒÆ’Ã‚Â©coupe les lignes et les pousse dans la file `q`.
- L193 `Rover._reconnect(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retente la connexion avec backoff (1 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 5 s) jusqu'au rÃƒÆ’Ã‚Â©tablissement du lien.
- L209 `Rover._pinger(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Thread keepalive envoyant Ãƒâ€šÃ‚Â« ping Ãƒâ€šÃ‚Â» toutes les `PING_EVERY_S` secondes.
- L216 `Rover.line(self, t=3.0)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Attend et retourne la prochaine ligne reÃƒÆ’Ã‚Â§ue (ou `None`).
- L231 `Rover.lines(self, t=3.0)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Attend et retourne toutes les lignes reÃƒÆ’Ã‚Â§ues pendant `t` secondes.
- L248 `Rover.send(self, c, quiet=False)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie une commande texte au rover (loggÃƒÆ’Ã‚Â©e sauf si `quiet`).
- L262 `Rover.close(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ArrÃƒÆ’Ã‚Âªt propre : dÃƒÆ’Ã‚Â©sactive la reconnexion, ferme et signale `__closed__`.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ VidÃƒÆ’Ã‚Â©o (pull/push), calibration, `rot_rate_dps` (L279ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L434)**
- L279 `_load_calib()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Charge le fichier `rover_calib.json` (vmax, wmax, drift, rot_dps, etc.).
- L293 `class MjpegReader(threading.Thread)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Thread lisant un flux MJPEG Ãƒâ€šÃ‚Â« pull Ãƒâ€šÃ‚Â» (HTTP) et gardant la derniÃƒÆ’Ã‚Â¨re frame.
- L295 `MjpegReader.__init__(self, url, log)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise le lecteur MJPEG (url, log, frame courante, fps).
- L302 `MjpegReader.run(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Boucle de lecture HTTP du flux multipart et extraction des frames JPEG.
- L347 `MjpegReader.stop(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Demande l'arrÃƒÆ’Ã‚Âªt du thread de lecture.
- L350 `MjpegReader.latest(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la derniÃƒÆ’Ã‚Â¨re frame JPEG reÃƒÆ’Ã‚Â§ue.
- L354 `class PushReader(threading.Thread)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Thread recevant un flux MJPEG poussÃƒÆ’Ã‚Â© par le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone sur un port local.
- L356 `PushReader.__init__(self, port, log)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise le rÃƒÆ’Ã‚Â©cepteur push (port d'ÃƒÆ’Ã‚Â©coute, frame courante, fps).
- L363 `PushReader.run(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Serveur TCP local attendant la connexion du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone et dÃƒÆ’Ã‚Â©codant les frames.
- L421 `PushReader.stop(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Demande l'arrÃƒÆ’Ã‚Âªt du rÃƒÆ’Ã‚Â©cepteur push.
- L424 `PushReader.latest(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la derniÃƒÆ’Ã‚Â¨re frame reÃƒÆ’Ã‚Â§ue en mode push.
- L434 `rot_rate_dps(speed_pct)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Taux de rotation rÃƒÆ’Ã‚Â©el (dps) ÃƒÆ’Ã‚Â  w=100 pour un `speed` donnÃƒÆ’Ã‚Â©, par interpolation de la table mesurÃƒÆ’Ã‚Â©e.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class Mapper` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â intÃƒÆ’Ã‚Â©gration pose (L451ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L617)**
- L451 `class Mapper` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â IntÃƒÆ’Ã‚Â©gration de pose (x, y, th) cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© PC ÃƒÆ’Ã‚Â  partir des lignes Ãƒâ€šÃ‚Â« tl Ãƒâ€šÃ‚Â».
- L452 `Mapper.__init__(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CrÃƒÆ’Ã‚Â©e le mapper et appelle `reset()`.
- L455 `Mapper.reset(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â RÃƒÆ’Ã‚Â©initialise pose, trajectoire, biais gyro, batterie et compteurs de diagnostic.
- L480 `Mapper.feed_line(self, l, speed_pct=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Parse une ligne Ãƒâ€šÃ‚Â« tl ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ Ãƒâ€šÃ‚Â» et dÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â¨gue ÃƒÆ’Ã‚Â  `feed()`.
- L497 `Mapper._om_cmd(self, w, speed_pct)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Convertit la consigne `w` en vitesse angulaire (rad/s) via la table de rotation.
- L503 `Mapper.feed(self, t_us, c, imu, speed_pct=None, seq=None, vbat=None, temp=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â IntÃƒÆ’Ã‚Â¨gre une trame de tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie (dt, moteurs, IMU, ZUPT, glissement) et met ÃƒÆ’Ã‚Â  jour la pose.
- L617 `Mapper.pose_line(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne une ligne texte de la pose courante (x, y, th, slip, cap).

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â shell, statut, log, connexion (L623ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L1005)**
- L623 `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Application Tkinter (tableau de bord) du rover.
- L624 `App.__init__(self, root)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la fenÃƒÆ’Ã‚Âªtre, le shell, les 5 pages, les bindings clavier et lance `poll()`.
- L665 `App._card(self, parent, title='')` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CrÃƒÆ’Ã‚Â©e une card (layout custom ou `LabelFrame` ttk en fallback).
- L675 `App._set_status(self, widget, state)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Colorie un label de statut (ok/warn/err/off) via le thÃƒÆ’Ã‚Â¨me.
- L679 `App._set_led(self, state)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Met ÃƒÆ’Ã‚Â  jour la LED de connexion (vert/rouge/gris).
- L692 `App.show_page(self, key)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Affiche la page demandÃƒÆ’Ã‚Â©e de la sidebar.
- L699 `App._build_shell(self, root)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la coque (TopBar, Sidebar 5 vues, StatusBar) ou le notebook fallback.
- L825 `App._build_statusbar(self, root)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la barre haute/statut en mode fallback sans `rover_ui_layout`.
- L875 `App.log(self, m)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ajoute un message colorÃƒÆ’Ã‚Â© au panneau de log de la console.
- L895 `App.send(self, c)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie une commande via `Rover` (ou log Ãƒâ€šÃ‚Â« non connectÃƒÆ’Ã‚Â© Ãƒâ€šÃ‚Â»).
- L903 `App._on_profile_selected(self, * _)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback de profil : prÃƒÆ’Ã‚Â©remplit l'adresse mÃƒÆ’Ã‚Â©morisÃƒÆ’Ã‚Â©e du profil choisi.
- L915 `App._sauver_profil(self, host)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â MÃƒÆ’Ã‚Â©morise l'adresse utilisÃƒÆ’Ã‚Â©e dans le profil courant (`rover_conn.json`).
- L923 `App.connect(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Lance la connexion en arriÃƒÆ’Ã‚Â¨re-plan vers l'IP saisie.
- L937 `App._connect_worker(self, host, generation)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Thread de connexion : crÃƒÆ’Ã‚Â©e l'objet `Rover` et dÃƒÆ’Ã‚Â©pose le rÃƒÆ’Ã‚Â©sultat.
- L945 `App._traiter_connexion(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Consomme le rÃƒÆ’Ã‚Â©sultat de connexion (OK/erreur) dans le thread UI.
- L961 `App._connect_failed(self, host, e)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â GÃƒÆ’Ã‚Â¨re l'ÃƒÆ’Ã‚Â©chec de connexion (log + ÃƒÆ’Ã‚Â©tat dÃƒÆ’Ã‚Â©connectÃƒÆ’Ã‚Â©).
- L968 `App._connect_ok(self, host, r)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Valide la connexion : enregistre le profil, envoie `speed`/`telemetry` et lance `poll_status`.
- L986 `App.disconnect(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â DÃƒÆ’Ã‚Â©connecte : envoie `stop` + `telemetry 0`, ferme `Rover` et met ÃƒÆ’Ã‚Â  jour l'UI.
- L999 `App.poll_status(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Boucle toutes les 2,5 s : demande `bat` et `status` au rover.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â conduite : ZQSD, dÃƒÆ’Ã‚Â©rive, pivot gyro, STOP (L1006ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L1203)**
- L1006 `App.build_drive(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit l'onglet Conduite (pavÃƒÆ’Ã‚Â© ZQSD/AE, vitesse, pivots, jauges moteurs).
- L1027 `mk(row, col, label, key)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_drive` : crÃƒÆ’Ã‚Â©e un bouton du pavÃƒÆ’Ã‚Â© fallback et le lie ÃƒÆ’Ã‚Â  `key_down`/`key_up`.
- L1068 `_set_pct(p=pct)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_drive` : fixe le slider de vitesse et envoie Ãƒâ€šÃ‚Â« speed p Ãƒâ€šÃ‚Â».
- L1101 `App.pivot(self, deg)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Lance une rotation one-shot de `deg` degrÃƒÆ’Ã‚Â©s en boucle fermÃƒÆ’Ã‚Â©e sur le gyro.
- L1118 `App._pivot_check(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â VÃƒÆ’Ã‚Â©rifie toutes les 100 ms si le pivot a atteint sa cible, puis envoie `stop`.
- L1135 `App.on_speed(self, v)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback du slider de vitesse : met ÃƒÆ’Ã‚Â  jour la variable et le label.
- L1139 `App.compute_move(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â AgrÃƒÆ’Ã‚Â¨ge les touches pressÃƒÆ’Ã‚Â©es en une consigne (vx, vy, w) clampÃƒÆ’Ã‚Â©e ÃƒÆ’Ã‚Â  Ãƒâ€šÃ‚Â±100.
- L1149 `App.send_move(self, vx, vy, w)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie Ãƒâ€šÃ‚Â« move vx vy w Ãƒâ€šÃ‚Â» avec correction de dÃƒÆ’Ã‚Â©rive en ligne droite.
- L1161 `App.key_down(self, k)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Appui touche : ajoute ÃƒÆ’Ã‚Â  `pressed` et envoie la consigne (ou STOP sur espace).
- L1174 `App.key_up(self, k)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â RelÃƒÆ’Ã‚Â¢chement touche : retire de `pressed` et renvoie la consigne ou `stop`.
- L1187 `App.on_key_press(self, e)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Binding clavier global (ignore les champs de saisie).
- L1192 `App.on_key_release(self, e)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Binding de relÃƒÆ’Ã‚Â¢chement global (ignore les champs de saisie).
- L1197 `App.full_stop(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ArrÃƒÆ’Ã‚Âªt d'urgence : vide `pressed`, envoie Ãƒâ€šÃ‚Â« stop Ãƒâ€šÃ‚Â» et affiche STOP.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â vidÃƒÆ’Ã‚Â©o pull/push (L1205ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L1275)**
- L1205 `App.build_video(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit l'onglet VidÃƒÆ’Ã‚Â©o (URL MJPEG, start/stop, push, canvas).
- L1229 `App.video_start(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â DÃƒÆ’Ã‚Â©marre le lecteur MJPEG pull sur l'URL saisie et lance le tick d'affichage.
- L1237 `App.video_stop(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ArrÃƒÆ’Ã‚Âªte le lecteur vidÃƒÆ’Ã‚Â©o et annule le tick d'affichage.
- L1246 `App._video_tick(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â DÃƒÆ’Ã‚Â©code la derniÃƒÆ’Ã‚Â¨re frame (PIL), la dessine, met ÃƒÆ’Ã‚Â  jour le fps puis replanifie (80 ms).
- L1267 `App.video_push(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â DÃƒÆ’Ã‚Â©marre le mode push : rÃƒÆ’Ã‚Â©cepteur MJPEG sur le port 9090.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â moteurs (L1276ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L1380)**
- L1276 `App.build_motors(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit l'onglet Moteurs (puissance/durÃƒÆ’Ã‚Â©e, sliders M1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“M4, presets).
- L1290 `_on_pow(v)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_motors` : met ÃƒÆ’Ã‚Â  jour `pow_var` et son label.
- L1304 `_on_dur(v)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_motors` : met ÃƒÆ’Ã‚Â  jour `dur_var` et son label.
- L1360 `App.pulse(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie Ãƒâ€šÃ‚Â« mot m1..m4 Ãƒâ€šÃ‚Â» puis programme `stop_mot` aprÃƒÆ’Ã‚Â¨s la durÃƒÆ’Ã‚Â©e rÃƒÆ’Ã‚Â©glÃƒÆ’Ã‚Â©e.
- L1368 `App.stop_mot(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie Ãƒâ€šÃ‚Â« stop Ãƒâ€šÃ‚Â» (arrÃƒÆ’Ã‚Âªt moteurs).
- L1371 `App.preset_move(self, mv)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Applique un preset directionnel (avancer/reculer/pivoter) mis ÃƒÆ’Ã‚Â  l'ÃƒÆ’Ã‚Â©chelle de la puissance.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â capteurs + console (L1381ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L1516)**
- L1381 `App.build_sensors(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit l'onglet Capteurs (labels imu/bat/diag + sondes commandes).
- L1417 `App.build_console(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit l'onglet Console (raccourcis, entrÃƒÆ’Ã‚Â©e avec historique/autocomplÃƒÆ’Ã‚Â©tion, panneau de log).
- L1454 `hist_up(ev)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_console` : remonte dans l'historique des commandes (flÃƒÆ’Ã‚Â¨che haut).
- L1460 `hist_down(ev)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_console` : descend dans l'historique (flÃƒÆ’Ã‚Â¨che bas).
- L1469 `tab_complete(ev)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback local de `build_console` : autocomplÃƒÆ’Ã‚Â¨te la commande avec Tab.
- L1495 `App.cli_send(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie la commande saisie (avec confirmation pour reboot/bootloader/flash) et la pousse dans l'historique.

**ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¸ `class App` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â boucle principale, batterie, HUD, quit (L1517ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“L1670)**
- L1517 `App.poll(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Boucle principale (100 ms) : dÃƒÆ’Ã‚Â©pile les ÃƒÆ’Ã‚Â©vÃƒÆ’Ã‚Â©nements `Rover`, met ÃƒÆ’Ã‚Â  jour labels/HUD puis se replanifie.
- L1611 `App._bat_check(self, vb)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â SÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© batterie : warn < 6,4 V et envoi d'un STOP auto une fois par ÃƒÆ’Ã‚Â©pisode bas.
- L1628 `App._update_hud(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Met ÃƒÆ’Ã‚Â  jour la barre de statut et les cards (pose, cap, diag, batterie, cadran).
- L1658 `App.quit(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Fermeture propre : `stop` + `telemetry 0`, ferme `Rover` et dÃƒÆ’Ã‚Â©truit la fenÃƒÆ’Ã‚Âªtre.

</details>

### 7.6 App PC ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `rover_ui_theme.py`, `rover_ui_layout.py`, `rover_widget.py` (+ alias `rover_widgets.py`), `rover_conn.py`, `client_pc.py` : toutes les fonctions

<details>
<summary>ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã¢â‚¬Â¹ <b>UI, connexion, CLI ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ~110 fonctions</b> ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â cliquer pour dÃƒÆ’Ã‚Â©plier</summary>

#### app/rover_ui_theme.py
- L45 `_family_or_fallback(root, preferred, fallback_named_font)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la famille de police prÃƒÆ’Ã‚Â©fÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©e si elle est installÃƒÆ’Ã‚Â©e, sinon celle d'une police nommÃƒÆ’Ã‚Â©e de repli.
- L57 `_resolved_fonts(root)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â RÃƒÆ’Ã‚Â©sout les familles de polices effectives (UI, mono, big) disponibles sur le systÃƒÆ’Ã‚Â¨me.
- L66 `apply_theme(root)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Applique le thÃƒÆ’Ã‚Â¨me sombre complet (fond, polices et styles ttk de tous les widgets) ÃƒÆ’Ã‚Â  la fenÃƒÆ’Ã‚Âªtre racine et retourne le style ttk.
- L183 `make_card(parent, title="")` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CrÃƒÆ’Ã‚Â©e une carte ÃƒÆ’Ã‚Â  bordure avec titre optionnel et retourne le couple (carte, frame de contenu interne).
- L199 `set_status(widget, state)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Colore le texte d'un widget selon un ÃƒÆ’Ã‚Â©tat (ok/warn/err/off) et retourne la couleur appliquÃƒÆ’Ã‚Â©e.

#### app/rover_ui_layout.py
- L33 `_colors(colors=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Fusionne les couleurs personnalisÃƒÆ’Ã‚Â©es avec `DEFAULT_COLORS` pour obtenir la palette effective.
- L40 `_shade(hexcol, f)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã¢â‚¬Â°claircit (f > 0) ou assombrit (f < 0) une couleur hexadÃƒÆ’Ã‚Â©cimale et retourne la nouvelle valeur hex.
- L50 `_round_rect(canvas, x0, y0, x1, y1, r, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Dessine sur le canvas un polygone lissÃƒÆ’Ã‚Â© ÃƒÆ’Ã‚Â  coins arrondis de rayon `r`.
- L61 `class Card(tk.Canvas)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Widget carte ÃƒÆ’Ã‚Â  coins arrondis dessinÃƒÆ’Ã‚Â©s sur canvas, avec sÃƒÆ’Ã‚Â©parateur de titre et frame de contenu interne.
- L67 `Card.__init__(parent, title="", colors=None, radius=10, pad=14, width=240, height=140, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la carte, crÃƒÆ’Ã‚Â©e la frame interne, branche le redimensionnement et dessine l'ÃƒÆ’Ã‚Â©tat initial.
- L81 `Card.set_title(t)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Change le titre de la carte, replace le contenu et redessine.
- L86 `Card._title_h()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la hauteur de la zone de titre (0 si la carte n'a pas de titre).
- L89 `Card._size()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la taille courante du canvas en retombant sur les options width/height si le widget n'est pas encore affichÃƒÆ’Ã‚Â©.
- L97 `Card._place_inner()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Repositionne et redimensionne la frame de contenu interne dans la carte.
- L105 `Card._on_configure(event)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback de redimensionnement : redessine le fond et replace la frame interne.
- L113 `Card._redraw(w=None, h=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Redessine le rectangle arrondi de fond et la ligne de titre.
- L133 `class Sidebar(tk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Barre de navigation verticale ÃƒÆ’Ã‚Â  icÃƒÆ’Ã‚Â´nes avec indicateur d'item actif et callback de sÃƒÆ’Ã‚Â©lection.
- L138 `Sidebar.__init__(parent, items=(), on_select=None, colors=None, width=74, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la sidebar, ajoute chaque item et sÃƒÆ’Ã‚Â©lectionne le premier sans dÃƒÆ’Ã‚Â©clencher le callback.
- L158 `Sidebar.select(key, fire=True)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Active visuellement l'item `key` (barre latÃƒÆ’Ã‚Â©rale, couleurs) et appelle `on_select` si `fire` est vrai.
- L179 `Sidebar.current()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la clÃƒÆ’Ã‚Â© de l'item actuellement sÃƒÆ’Ã‚Â©lectionnÃƒÆ’Ã‚Â©.
- L182 `Sidebar._add(icon, label, key)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ajoute un item cliquable (icÃƒÆ’Ã‚Â´ne + lÃƒÆ’Ã‚Â©gende) avec ses binds de clic et de survol.
- L200 `Sidebar._hover(key, on)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Change le fond d'un item au survol, sauf s'il est dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  actif.
- L211 `class TopBar(tk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Barre supÃƒÆ’Ã‚Â©rieure avec point colorÃƒÆ’Ã‚Â©, titre et zones gauche/droite pour widgets additionnels.
- L212 `TopBar.__init__(parent, title="Rover Astra", colors=None, height=54, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la topbar avec son sÃƒÆ’Ã‚Â©parateur bas, sa zone droite, son point accent et son label de titre.
- L236 `class StatusPill(tk.Label)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Pastille Ãƒâ€šÃ‚Â« ÃƒÂ¢Ã¢â‚¬â€Ã‚Â texte Ãƒâ€šÃ‚Â» colorÃƒÆ’Ã‚Â©e selon un ÃƒÆ’Ã‚Â©tat (ok/warn/err/off).
- L239 `StatusPill.__init__(parent, colors=None, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CrÃƒÆ’Ã‚Â©e la pastille initialisÃƒÆ’Ã‚Â©e dans l'ÃƒÆ’Ã‚Â©tat Ãƒâ€šÃ‚Â« off Ãƒâ€šÃ‚Â».
- L250 `StatusPill.set(state, text)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Fixe l'ÃƒÆ’Ã‚Â©tat et le texte de la pastille avec la couleur associÃƒÆ’Ã‚Â©e (ÃƒÆ’Ã‚Â©tat inconnu ramenÃƒÆ’Ã‚Â© ÃƒÆ’Ã‚Â  Ãƒâ€šÃ‚Â« off Ãƒâ€šÃ‚Â»).
- L258 `StatusPill.state()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne l'ÃƒÆ’Ã‚Â©tat courant de la pastille.
- L262 `class StatusBar(tk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Barre de statut basse composÃƒÆ’Ã‚Â©e d'items texte et de pastilles sÃƒÆ’Ã‚Â©parÃƒÆ’Ã‚Â©s par Ãƒâ€šÃ‚Â« ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ Ãƒâ€šÃ‚Â».
- L263 `StatusBar.__init__(parent, colors=None, height=30, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la barre, son sÃƒÆ’Ã‚Â©parateur haut et sa rangÃƒÆ’Ã‚Â©e interne.
- L277 `StatusBar.add_item(text="")` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ajoute un label texte (avec sÃƒÆ’Ã‚Â©parateur automatique) et le retourne.
- L285 `StatusBar.add_pill()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ajoute une `StatusPill` (avec sÃƒÆ’Ã‚Â©parateur automatique) et la retourne.
- L292 `StatusBar._sep()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â InsÃƒÆ’Ã‚Â¨re un sÃƒÆ’Ã‚Â©parateur Ãƒâ€šÃ‚Â« ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ Ãƒâ€šÃ‚Â» avant un nouvel ÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©ment si la barre n'est pas vide.
- L300 `class _SegButton(tk.Button)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Bouton interne d'un `SegmentedControl`, avec apparence sÃƒÆ’Ã‚Â©lectionnÃƒÆ’Ã‚Â©e/survol gÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©e en interne.
- L303 `_SegButton.__init__(parent, text, track, colors, command=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit le bouton plat et branche les callbacks de survol et de clic.
- L317 `_SegButton.set_selected(sel)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Applique l'apparence sÃƒÆ’Ã‚Â©lectionnÃƒÆ’Ã‚Â©e (fond accent) ou normale au bouton.
- L329 `_SegButton._set_hover(h)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã¢â‚¬Â°claircit le bouton au survol s'il n'est pas sÃƒÆ’Ã‚Â©lectionnÃƒÆ’Ã‚Â©.
- L335 `_SegButton._click()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Invoque le callback de commande associÃƒÆ’Ã‚Â© au bouton.
- L340 `class SegmentedControl(tk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Groupe de boutons ÃƒÆ’Ã‚Â  sÃƒÆ’Ã‚Â©lection exclusive faÃƒÆ’Ã‚Â§on contrÃƒÆ’Ã‚Â´le segmentÃƒÆ’Ã‚Â©.
- L341 `SegmentedControl.__init__(parent, options=(), on_change=None, colors=None, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit un `_SegButton` par option et sÃƒÆ’Ã‚Â©lectionne le premier sans dÃƒÆ’Ã‚Â©clencher le callback.
- L361 `SegmentedControl.select(key, fire=True)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â SÃƒÆ’Ã‚Â©lectionne le bouton `key`, met ÃƒÆ’Ã‚Â  jour les apparences et appelle `on_change` si `fire`.
- L370 `SegmentedControl.current()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la clÃƒÆ’Ã‚Â© du bouton actuellement sÃƒÆ’Ã‚Â©lectionnÃƒÆ’Ã‚Â©.

#### app/rover_widget.py (identique ÃƒÆ’Ã‚Â  rover_widgets.py, alias d'import ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `ScanPlot` supprimÃƒÆ’Ã‚Â© au nettoyage)

- L40 `_colors(colors=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Fusionne les couleurs personnalisÃƒÆ’Ã‚Â©es avec le dictionnaire `DEFAULT_COLORS`.
- L47 `_shade(hexcol, f)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã¢â‚¬Â°claircit (f ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥ 0) ou assombrit (f < 0) une couleur hexadÃƒÆ’Ã‚Â©cimale d'un facteur f.
- L57 `HeadingDial(tk.Canvas)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Compas haute lisibilitÃƒÆ’Ã‚Â© avec graduations fines et lecture centrale.
- L60 `HeadingDial.__init__(self, parent, size=190, colors=None, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise le canvas du compas et positionne le cap initial ÃƒÆ’Ã‚Â  0Ãƒâ€šÃ‚Â°.
- L68 `HeadingDial.set_heading(self, deg)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â DÃƒÆ’Ã‚Â©finit le cap en degrÃƒÆ’Ã‚Â©s (modulo 360) et redessine le cadran.
- L72 `HeadingDial.get_heading(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne le cap courant en degrÃƒÆ’Ã‚Â©s.
- L75 `HeadingDial._redraw(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Redessine le cadran complet : graduations, points cardinaux, aiguilles et badge numÃƒÆ’Ã‚Â©rique.
- L119 `BatteryGauge(tk.Canvas)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Jauge de batterie adaptative (mode compact horizontal si height ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¤ 42).
- L122 `BatteryGauge.__init__(self, parent, width=148, height=34, colors=None, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise la jauge avec ses bornes par dÃƒÆ’Ã‚Â©faut (6.0ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“8.4 V) et la dessine ÃƒÆ’Ã‚Â  vide.
- L137 `BatteryGauge.set_voltage(self, v, vmin=6.0, vmax=8.4)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Met ÃƒÆ’Ã‚Â  jour la tension affichÃƒÆ’Ã‚Â©e avec ses bornes et redessine la jauge.
- L143 `BatteryGauge.set_low(self, low)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Active ou dÃƒÆ’Ã‚Â©sactive l'ÃƒÆ’Ã‚Â©tat batterie faible avec son clignotement associÃƒÆ’Ã‚Â©.
- L160 `BatteryGauge._blink_tick(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Alterne la phase de clignotement toutes les 450 ms tant que la batterie est faible.
- L167 `BatteryGauge._color_for(self, v)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la couleur (ok/warn/err) selon le seuil de tension.
- L174 `BatteryGauge._redraw(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Redessine la barre de batterie en mode compact ou ÃƒÆ’Ã‚Â©tendu selon la hauteur.
- L220 `LogPane(tk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Panneau de journal avec tags colorÃƒÆ’Ã‚Â©s et limite de lignes configurable.
- L223 `LogPane.__init__(self, parent, colors=None, max_lines=2000, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la zone de texte, la barre de dÃƒÆ’Ã‚Â©filement et configure les tags colorÃƒÆ’Ã‚Â©s.
- L249 `LogPane.log(self, kind, msg)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ajoute une ligne horodatÃƒÆ’Ã‚Â©e au journal avec le tag de couleur, en tronquant au-delÃƒÆ’Ã‚Â  de `max_lines`.
- L260 `LogPane.clear(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Efface tout le contenu du journal.
- L264 `StatCard(ttk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Carte d'affichage d'une statistique avec titre et valeur stylisÃƒÆ’Ã‚Â©s.
- L265 `StatCard.__init__(self, parent, title, unit="", colors=None, value_size=16, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CrÃƒÆ’Ã‚Â©e la carte avec des styles ttk dÃƒÆ’Ã‚Â©diÃƒÆ’Ã‚Â©s pour le titre et la valeur.
- L286 `StatCard.set(self, value, state=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Met ÃƒÆ’Ã‚Â  jour la valeur affichÃƒÆ’Ã‚Â©e, son unitÃƒÆ’Ã‚Â© et sa couleur selon l'ÃƒÆ’Ã‚Â©tat (ok/warn/err).
- L296 `DirectionPad(tk.Frame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â PavÃƒÆ’Ã‚Â© 3ÃƒÆ’Ã¢â‚¬â€3 hold-to-drive avec sous-titres directionnels et retour visuel actif.
- L305 `DirectionPad.__init__(self, parent, colors=None, on_press=None, on_release=None, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Construit la grille de boutons, branche les callbacks press/release et mÃƒÆ’Ã‚Â©morise les touches maintenues.
- L333 `DirectionPad._press(self, key)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Enregistre la touche comme maintenue, active le bouton visuellement et appelle `on_press`.
- L341 `DirectionPad._release(self, key)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retire la touche des maintenues, restaure le bouton et appelle `on_release`.
- L349 `DirectionPad.set_active(self, key, active)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Applique ou retire l'ÃƒÆ’Ã‚Â©tat visuel actif (accent ou err) d'un bouton du pavÃƒÆ’Ã‚Â©.
- L364 `RoundButton(tk.Button)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Bouton personnalisable avec kinds colorÃƒÆ’Ã‚Â©s, ÃƒÆ’Ã‚Â©tats actif/dÃƒÆ’Ã‚Â©sactivÃƒÆ’Ã‚Â© et callbacks press/release.
- L367 `RoundButton.__init__(self, parent, text="", command=None, kind="panel", colors=None, radius=14, padx=14, pady=6, font=None, on_press=None, on_release=None, enabled=True, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise le bouton selon son kind, branche le survol et les callbacks optionnels.
- L397 `RoundButton.set_text(self, text)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Change le texte affichÃƒÆ’Ã‚Â© sur le bouton.
- L400 `RoundButton.set_enabled(self, enabled)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Active ou dÃƒÆ’Ã‚Â©sactive le bouton.
- L403 `RoundButton.set_active(self, active)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Force l'ÃƒÆ’Ã‚Â©tat visuel actif (assombri) indÃƒÆ’Ã‚Â©pendamment du survol.
- L409 `RoundButton.set_kind(self, kind)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Change le kind du bouton (accent/danger/ghost/panel) et met ÃƒÆ’Ã‚Â  jour ses couleurs.
- L422 `RoundButton._hover(self, on)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã¢â‚¬Â°claircit le bouton au survol si celui-ci n'est ni actif ni dÃƒÆ’Ã‚Â©sactivÃƒÆ’Ã‚Â©.
- L428 `RoundButton._press(self, e)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback de clic : appelle `on_press` si dÃƒÆ’Ã‚Â©fini, sinon la commande associÃƒÆ’Ã‚Â©e.
- L434 `RoundButton._release(self, e)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Callback de relÃƒÆ’Ã‚Â¢chement : appelle `on_release` si dÃƒÆ’Ã‚Â©fini.
- L438 `RoundButton._fire(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ExÃƒÆ’Ã‚Â©cute la commande du bouton lors du clic quand aucun `on_press` n'est fourni.
- L443 `RssiGauge(tk.Canvas)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Indicateur de niveau WiFi (RSSI) en barres avec valeur en dBm.
- L444 `RssiGauge.__init__(self, parent, colors=None, width=96, height=22, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise le canvas RSSI et dessine l'ÃƒÆ’Ã‚Â©tat initial.
- L452 `RssiGauge.set_dbm(self, v)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Met ÃƒÆ’Ã‚Â  jour la valeur RSSI en dBm (0 si invalide) et redessine la jauge.
- L459 `RssiGauge._level(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Convertit la valeur en dBm en niveau de 0 ÃƒÆ’Ã‚Â  4 barres.
- L471 `RssiGauge._color(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne la couleur des barres selon le niveau (muted/err/warn/ok).
- L482 `RssiGauge._draw(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Dessine les 4 barres de signal et le texte en dBm.
- L499 `MotorBars(tk.Canvas)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Barres symÃƒÆ’Ã‚Â©triques des niveaux des 4 moteurs, bornÃƒÆ’Ã‚Â©es ÃƒÆ’Ã‚Â  Ãƒâ€šÃ‚Â±3600.
- L502 `MotorBars.__init__(self, parent, colors=None, width=300, height=104, **kw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Initialise le canvas des moteurs ÃƒÆ’Ã‚Â  zÃƒÆ’Ã‚Â©ro et le dessine.
- L510 `MotorBars.set_levels(self, v)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Met ÃƒÆ’Ã‚Â  jour les 4 niveaux moteurs (bornÃƒÆ’Ã‚Â©s ÃƒÆ’Ã‚Â  Ãƒâ€šÃ‚Â±`LIMIT`) et redessine.
- L514 `MotorBars._draw(self)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Dessine les 4 barres horizontales centrÃƒÆ’Ã‚Â©es avec leurs valeurs signÃƒÆ’Ã‚Â©es.

#### app/rover_conn.py
- L49 `_fusion(base, autre)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Fusionne `autre` dans une copie ÃƒÆ’Ã‚Â  deux niveaux de `base`.
- L60 `charger(chemin=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Charge rover_conn.json, retourne toujours une config complÃƒÆ’Ã‚Â¨te avec les 3 profils garantis.
- L81 `enregistrer(cfg, chemin=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã¢â‚¬Â°crit la config en JSON indentÃƒÆ’Ã‚Â© (best effort).
- L92 `_ip(chaine)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Convertit une chaÃƒÆ’Ã‚Â®ne en adresse IP, ou None si invalide.
- L99 `est_tailnet(host)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Vrai si l'hÃƒÆ’Ã‚Â´te est dans la plage CGNAT Tailscale 100.64.0.0/10.
- L105 `est_local(host)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Vrai si localhost, `.local`, ou IP privÃƒÆ’Ã‚Â©e/loopback/lien-local.
- L118 `deviner(host)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Devine le profil (Ãƒâ€šÃ‚Â« tailnet Ãƒâ€šÃ‚Â» / Ãƒâ€šÃ‚Â« local Ãƒâ€šÃ‚Â» / Ãƒâ€šÃ‚Â« relais Ãƒâ€šÃ‚Â») d'une adresse.
- L127 `resoudre(cfg, nom=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Retourne le couple (host, port) du profil demandÃƒÆ’Ã‚Â© ou actif.
- L134 `memoriser(cfg, host, port=PORT_DEFAUT, nom=None)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Enregistre hÃƒÆ’Ã‚Â´te+port dans le profil devinÃƒÆ’Ã‚Â©, le rend actif.

#### app/client_pc.py
- L61 `sparkline(values, width=60)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â SÃƒÆ’Ã‚Â©rie de valeurs ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ sparkline ASCII 10 niveaux, tronquÃƒÆ’Ã‚Â©e aux `width` derniÃƒÆ’Ã‚Â¨res.
- L76 `recv_line(sock, buf)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Lit une ligne terminÃƒÆ’Ã‚Â©e par `\n` en accumulant dans le buffer partagÃƒÆ’Ã‚Â© (lÃƒÆ’Ã‚Â¨ve ConnectionError si fermÃƒÆ’Ã‚Â©).
- L87 `parse_tl(line)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Parse une ligne Ãƒâ€šÃ‚Â« tl Ãƒâ€šÃ‚Â» ÃƒÆ’Ã‚Â  15 champs en dict, None si invalide.
- L107 `main()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â EntrÃƒÆ’Ã‚Â©e CLI : connexion (TLS optionnel 4243), auth token, mode interactif/`--cmd`/`--script`, threads pinger/reader, options `--plot`/`--csv`.
- L171 `send(data)` (dans main) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoi d'octets sous verrou (sÃƒÆ’Ã‚Â»r en TLS concurrent).
- L199 `metric_of(tl)` (dans main) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Extrait la mÃƒÆ’Ã‚Â©trique choisie (imu=|a|, bat, odo=distance intÃƒÆ’Ã‚Â©grÃƒÆ’Ã‚Â©e).
- L215 `render_plot()` (dans main) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Affiche la sparkline de la mÃƒÆ’Ã‚Â©trique toutes les ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥ 0,5 s.
- L229 `log_csv(kind, raw, tl=None)` (dans main) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã¢â‚¬Â°crit une ligne CSV (horodatage + brut + 15 champs tl) sous verrou.
- L244 `pinger()` (thread, dans main) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Envoie Ãƒâ€šÃ‚Â« ping Ãƒâ€šÃ‚Â» toutes les 10 s (keepalive anti-CGNAT).
- L252 `reader()` (thread, dans main) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Boucle de lecture des lignes : affichage, plot/CSV, dÃƒÆ’Ã‚Â©tection de perte.

</details>

### 7.7 Firmware ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `net.c`, `motors.c`, `sensors.c`, `ota.c`, `ed25519.c` : toutes les fonctions

<details>
<summary>ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã¢â‚¬Â¹ <b>net.c, motors.c, sensors.c, ota.c, ed25519.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ~90 fonctions</b> ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â cliquer pour dÃƒÆ’Ã‚Â©plier</summary>

#### firmware_c/src/net.c (dispatch texte, core0)
- L118 `static int rate_idx(int src)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â convertit une source (TCP/BLE/TLS) en index du ring de rate-limit.
- L153 `static void cfg_schedule_save(const char *resp)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â programme une sauvegarde flash diffÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©e de la config, avec la rÃƒÆ’Ã‚Â©ponse ÃƒÆ’Ã‚Â  renvoyer aprÃƒÆ’Ã‚Â¨s ÃƒÆ’Ã‚Â©criture.
- L159 `void send_line(const char *s)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â envoie une ligne vers la source courante (fifo TCP, BLE, TLS, ou printf console USB).
- L181 `void send_line_all(const char *s)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â diffuse une ligne ÃƒÆ’Ã‚Â  tous les canaux distants connectÃƒÆ’Ã‚Â©s et authentifiÃƒÆ’Ã‚Â©s (fan-out tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie).
- L198 `static bool tx_room(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â indique s'il reste de la place dans la fifo TX circulaire de 8 lignes.
- L200 `void tx_flush(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â vide la fifo TX vers le client TCP via tcp_write/tcp_output (hors callback lwIP).
- L218 `static void rate_reset(int src)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©initialise la fenÃƒÆ’Ã‚Âªtre de rate-limit d'une source (nouveau client).
- L226 `static bool rate_allow(int src)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â autorise/refuse une commande selon la fenÃƒÆ’Ã‚Âªtre glissante de RATE_MAX_PER_S commandes/s.
- L238 `int net_any_client(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 1 si au moins un client distant (TCP/BLE/TLS) est connectÃƒÆ’Ã‚Â©.
- L251 `int net_move_busy(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 1 si un mouvement (go/turn) ou une rÃƒÆ’Ã‚Â©ception OTA est en cours (bloque le power-save auto).
- L259 `static void i2c_scan_line(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â scanne les deux bus I2C sous mutex et envoie la liste des adresses trouvÃƒÆ’Ã‚Â©es, en lignes bornÃƒÆ’Ã‚Â©es (hors callback).
- L283 `void client_oublie(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â remet ÃƒÆ’Ã‚Â  zÃƒÆ’Ã‚Â©ro tout l'ÃƒÆ’Ã‚Â©tat client (auth, fifo, flags) et arrÃƒÆ’Ã‚Âªte moteurs, OTA, scan, black box/macros.
- L317 `void client_perdu(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ferme proprement le pcb du client courant (callbacks ÃƒÆ’Ã‚Â  NULL avant tcp_close) puis nettoie via client_oublie.
- L330 `void net_ble_reset(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©initialise l'ÃƒÆ’Ã‚Â©tat du canal BLE (auth, rate-limit) et abandonne les go/turn en cours.
- L338 `int net_ble_consume_drop(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â consomme le flag de dÃƒÆ’Ã‚Â©connexion diffÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©e BLE (auth ÃƒÆ’Ã‚Â©chouÃƒÆ’Ã‚Â©e).
- L346 `void net_handle_line_remote(char *line, int src)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â wrapper gÃƒÆ’Ã‚Â©nÃƒÆ’Ã‚Â©rique : applique le rate-limit puis passe la ligne au parser commun.
- L358 `int net_req_ota_pending(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 1 si une rÃƒÆ’Ã‚Â©ception OTA (Ãƒâ€šÃ‚Â« flash Ãƒâ€šÃ‚Â»/Ãƒâ€šÃ‚Â« flashs Ãƒâ€šÃ‚Â») attend le binaire du mÃƒÆ’Ã‚Âªme segment.
- L362 `void net_tls_reset(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©initialise l'ÃƒÆ’Ã‚Â©tat du canal TLS et abandonne les go/turn en cours.
- L370 `int net_tls_consume_drop(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â consomme le flag de dÃƒÆ’Ã‚Â©connexion diffÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©e TLS.
- L375 `void net_tls_accepted(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â initialise l'ÃƒÆ’Ã‚Â©tat ÃƒÆ’Ã‚Â  l'acceptation d'un client TLS et envoie Ãƒâ€šÃ‚Â« hello Ãƒâ€šÃ‚Â».
- L384 `static bool token_eq(const char *s)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â compare le token reÃƒÆ’Ã‚Â§u au token courant de la config.
- L392 `static void cmd_help(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â envoie ligne par ligne la liste de toutes les commandes du protocole.
- L446 `static void handle_line(char *line)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â parse et exÃƒÆ’Ã‚Â©cute une ligne de commande (auth + lockout, move, mot, scan, OTA flash/flashs, config, log, macrosÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦).
- L1083 `void cmd_handle_line(char *line, int src)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â point d'entrÃƒÆ’Ã‚Â©e commun multi-sources : fixe la source des rÃƒÆ’Ã‚Â©ponses, signale l'activitÃƒÆ’Ã‚Â© (power-save), lance le parser.
- L1090 `static void handle_line_tcp(char *line)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â wrapper TCP : rate-limit puis parser commun avec SRC_TCP.
- L1096 `void net_exec_line(char *line)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â exÃƒÆ’Ã‚Â©cute une ligne comme si elle venait de la source courante (rejeu de macro), boucle principale uniquement.
- L1104 `void console_usb_poll(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lit la console USB CDC (non bloquant), soumet chaque ligne au parser en SRC_USB (sans auth).
- L1133 `void bootsel_poll(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â surveille BOOTSEL : appui > 2 s = arrÃƒÆ’Ã‚Âªt d'urgence moteurs + LED erreur (tant que maintenu).
- L1162 `static err_t tcp_recv_cb(...)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback lwIP recv TCP : alimente le buffer de lignes texte ou le flux binaire OTA/hash (jamais de tcp_write ici).
- L1265 `static void tcp_err_cb(...)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback lwIP err (RST/timeout) : nettoie l'ÃƒÆ’Ã‚Â©tat du client sans toucher au pcb dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  dÃƒÆ’Ã‚Â©sallouÃƒÆ’Ã‚Â©.
- L1272 `static err_t tcp_accept_cb(...)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback lwIP accept : enregistre le nouveau client (remplace l'ancien), reset auth/rate-limit, envoie Ãƒâ€šÃ‚Â« hello Ãƒâ€šÃ‚Â».
- L1298 `void serveur_tcp_init(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â crÃƒÆ’Ã‚Â©e/lie/ÃƒÆ’Ã‚Â©coute le serveur TCP port 4242.
- L1316 `void serveur_tcp(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â boucle principale infinie core0 : poll CYW43, console USB, BOOTSEL, hard-recover WiFi, traitements diffÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©s (OTA, dist, status, sleep, go/turn, saves), tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie 50 ms, dead-man, drop client inactif.
- L1642-1652 `host_test_*` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â hooks de test host (`-DHOST_TEST`) : passer une ligne, reset l'ÃƒÆ’Ã‚Â©tat, lire/vider la fifo TX.

#### firmware_c/src/motors.c (boucle moteurs core1 100 Hz)
- L55 `void set_cons(int32_t c0..c3)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©crit la consigne 4 canaux cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© core0 avec seqlock (lecture cohÃƒÆ’Ã‚Â©rente core1).
- L71-73 `host_test_cons_seq/force_cons_seq/raw_cons` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â hooks de test host pour le seqlock et les consignes brutes.
- L76 `void get_cons(int32_t c[4])` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lit la consigne de faÃƒÆ’Ã‚Â§on cohÃƒÆ’Ã‚Â©rente (seqlock, jusqu'ÃƒÆ’Ã‚Â  1000 rÃƒÆ’Ã‚Â©-essais).
- L90 `void motors_hw_init(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â initialise le mutex et le bus I2C0 ÃƒÆ’Ã‚Â  100 kHz sur GP4/GP5 (Yahboom @ 0x26).
- L100 `int moteurs_write(const int16_t m[4])` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©crit les 4 consignes PWM (registre 0x07, 4ÃƒÆ’Ã¢â‚¬â€int16 big-endian, clamp Ãƒâ€šÃ‚Â±3600, 1 retry) ; 0 si OK.
- L120 `void moteurs_stop(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â consigne ÃƒÆ’Ã‚Â  0 + ÃƒÆ’Ã‚Â©criture immÃƒÆ’Ã‚Â©diate de 0 sur le bus.
- L132 `void move_set(int vx, int vy, int w)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â conversion mecanum vx/vy/w (clamp [-100..100]) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 4 canaux ÃƒÆ’Ã¢â‚¬â€36 ÃƒÆ’Ã¢â‚¬â€ speed_pct, avec normalisation.
- L151 `float lire_batterie_v(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â tension batterie via le STM32 (REG_BAT, valeur/10 = V) ; -1 si bus KO.
- L157-158 `motors_i2c_lock/unlock` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â mutex du bus I2C0 partagÃƒÆ’Ã‚Â© avec core1.
- L161 `int motors_i2c_read(adr, reg, b, len)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lit un registre sur I2C0 sous mutex (i2cr, encodeurs) ; -1 si KO.
- L171 `core1_spin(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â routine en RAM (`__no_inline_not_in_flash_func`) qui parque core1 (WFE) pendant les ÃƒÆ’Ã‚Â©critures flash.
- L179 `void core1_moteurs(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â boucle 100 Hz de core1 : rampe anti-dÃƒÆ’Ã‚Â©marrage, anti-patinage, parc flash, watchdog nourri seulement si core0 vivant.
- L250 `void motors_deadman_check(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dead-man core0 : coupe les moteurs aprÃƒÆ’Ã‚Â¨s 3 s sans commande de mouvement.

#### firmware_c/src/sensors.c (MPU-6050 + SRF05 + servo + anti-collision)
- L8 `float lire_distance_cm(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â mesure SRF05 (impulsion 10 Ãƒâ€šÃ‚Âµs TRIG, largeur ECHO) ; -1 si timeout.
- L31 `void servo_angle(float a)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â positionne le servo SG90 (clamp 0..180Ãƒâ€šÃ‚Â°) en PWM 50 Hz (500..2500 Ãƒâ€šÃ‚Âµs).
- L40 `int imu_init(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init MPU-6050 sur I2C1 (WHO_AM_I, PLL, gyro Ãƒâ€šÃ‚Â±250 dps, accel Ãƒâ€šÃ‚Â±8 g, ODR 20 Hz, DLPF 5 Hz + readback) ; -1 si ÃƒÆ’Ã‚Â©chec.
- L72 `int lire_imu(int16_t v[7])` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lit les 7 valeurs brutes (ax ay az temp gx gy gz) en burst 14 octets ; -1 si bus KO.
- L89 `int imu_bias_is_calibrated(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 1 si une calibration de biais valide existe.
- L90 `void imu_get_bias(int16_t b[7], float s[7])` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â copie biais + sigma de calibration.
- L94 `float imu_temp_c(int16_t traw)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â tempÃƒÆ’Ã‚Â©rature brute MPU-6050 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Ãƒâ€šÃ‚Â°C.
- L99 `int lire_imu_corrige(int16_t v[7])` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lecture IMU moins le biais gyro calibrÃƒÆ’Ã‚Â© ; -1 si KO.
- L108 `int imu_bias_calibrate(char *out, size_t outn)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â calibration au repos ~10 s (200 ÃƒÆ’Ã‚Â©ch. ÃƒÆ’Ã‚Â  20 Hz, rejet pics 4ÃƒÂÃ†â€™), remplit Ãƒâ€šÃ‚Â« bias ... Ãƒâ€šÃ‚Â» ; -1 si le rover a bougÃƒÆ’Ã‚Â©.
- L152 `void sensors_hw_init(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init I2C1 400 kHz, PWM servo 50 Hz ÃƒÆ’Ã‚Â  90Ãƒâ€šÃ‚Â°, broches TRIG/ECHO, wake IMU.
- L181 `void scan_start_oneshot(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â balayage ponctuel 0..180Ãƒâ€šÃ‚Â° + Ãƒâ€šÃ‚Â« scan_begin Ãƒâ€šÃ‚Â».
- L182 `void scan_start_continu(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â balayage continu va-et-vient 0ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬Â180Ãƒâ€šÃ‚Â° + Ãƒâ€šÃ‚Â« scan_begin Ãƒâ€šÃ‚Â».
- L183 `void scan_stop_all(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â arrÃƒÆ’Ã‚Âªte le balayage, recentre le servo ÃƒÆ’Ã‚Â  90Ãƒâ€šÃ‚Â°, envoie Ãƒâ€šÃ‚Â« scan_end Ãƒâ€šÃ‚Â».
- L184 `void scan_stop_all_silent(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â idem sans envoyer de ligne.
- L190 `void sensors_pinscan(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â recherche la paire TRIG/ECHO parmi les GPIO candidates (~1 s, hors callback lwIP), envoie Ãƒâ€šÃ‚Â« pinscan: ... Ãƒâ€šÃ‚Â».
- L249 `void anti_collision_set_cm(float d)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â injection manuelle/test de la distance obstacle.
- L250 `float obstacle_cm(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â derniÃƒÆ’Ã‚Â¨re distance mesurÃƒÆ’Ã‚Â©e ÃƒÆ’Ã‚Â  l'avant (-1 si aucune).
- L252 `void anti_collision_poll(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â mesure pÃƒÆ’Ã‚Â©riodique avant (servo 90Ãƒâ€šÃ‚Â°), ignorÃƒÆ’Ã‚Â©e pendant un scan.
- L266 `int collision_gate_move(int *vx, *vy, *w)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â filtre une commande move selon l'obstacle (bloque/annule/ralentit) ; 0 si bloquÃƒÆ’Ã‚Â©.
- L282 `void scan_step(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â un pas de balayage toutes les 150 ms : servo, mesure, Ãƒâ€šÃ‚Â« pt <angle> <cm|None> Ãƒâ€šÃ‚Â», puis Ãƒâ€šÃ‚Â« scan_end Ãƒâ€šÃ‚Â».

#### firmware_c/src/ota.c (OTA slot B, fonctions critiques en RAM)
- L23 `crc32_update` / L31 `crc32_calc` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CRC32 (0xEDB88320) en RAM, jamais inlinÃƒÆ’Ã‚Â© en flash.
- L41 `flash_copy_run(dst, src, n_sect)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â copie n_sect secteurs flash via buffer RAM (IRQ off).
- L54 `ota_apply_run(a_len, b_len)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â applique l'OTA au boot : efface meta, AÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢BK, BÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢A, reboot (ne retourne jamais).
- L94 `ota_restore_bk_run(bk_len)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â restaure le backup BK vers A puis reboot.
- L104 `static bool vec_ok(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â valide la table de vecteurs du firmware (SP en RAM, reset vector cohÃƒÆ’Ã‚Â©rent).
- L112 `void ota_boot_check(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â au boot : applique l'OTA en attente si CRC slot B OK, sinon restaure BK si A corrompu, sinon signale BOOTSEL.
- L164 `static void ota_unpark(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©veille core1 aprÃƒÆ’Ã‚Â¨s les opÃƒÆ’Ã‚Â©rations flash.
- L178 `void ota_abort(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â annule toute rÃƒÆ’Ã‚Â©ception OTA en cours (erase slot B, mode binaire, pass 1 hash).
- L200 `static int hexval1(char c)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â caractÃƒÆ’Ã‚Â¨re hex ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 0..15, -1 si invalide.
- L207 `int ota_sig_enabled(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 1 si une clÃƒÆ’Ã‚Â© publique Ed25519 valide est embarquÃƒÆ’Ã‚Â©e (parsÃƒÆ’Ã‚Â©e une fois, en cache).
- L223 `int ota_rx_begin_sig(len, sig[64])` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â arme la pass 1 signÃƒÆ’Ã‚Â©e : hash SHA-512 seul, aucune ÃƒÆ’Ã‚Â©criture flash.
- L237 `int ota_feed_hash(d, n)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â hashe n octets en pass 1 ; 1 quand l'image est complÃƒÆ’Ã‚Â¨te.
- L256 `uint32_t ota_sig_pending_len(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â longueur attendue de la pass 1 en cours.
- L260 `int ota_verify_sig(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â vÃƒÆ’Ã‚Â©rifie la signature Ed25519 de SHA-512(image) (boucle principale uniquement, ~10-30 ms).
- L271 `int ota_erasing_now(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 1 si l'erase progressif du slot B est en cours.
- L273 `int ota_rx_begin(len)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â arme la rÃƒÆ’Ã‚Â©ception OTA classique (erase secteur par secteur du slot B).
- L285 `void ota_rx_pump(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â efface un secteur du slot B par appel (poll rÃƒÆ’Ã‚Â©seau + watchdog entre chaque), puis arme le mode binaire et envoie Ãƒâ€šÃ‚Â« ready Ãƒâ€šÃ‚Â».
- L312 `int ota_feed(d, n)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ingÃƒÆ’Ã‚Â¨re le flux binaire, programme la flash secteur par secteur, valide les vecteurs, ÃƒÆ’Ã‚Â©crit la meta, envoie Ãƒâ€šÃ‚Â« ok <crc> Ãƒâ€šÃ‚Â».
- L377 `void ota_diag_line(buf, n)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â construit la ligne de diagnostic OTA (watchdog, ota_code, magic, len, CRC slot B, match).

#### firmware_c/src/ed25519.c (Ed25519 RFC 8032 en C pur, ~6 Ko)
- L21 `static uint64_t ror64(x, n)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rotation droite 64 bits (helper SHA-512).
- L23 `static void sha512_block(c, p)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â compresse un bloc de 128 o dans l'ÃƒÆ’Ã‚Â©tat SHA-512 (80 tours).
- L49 `sha512_init` / L54 `sha512_update` / L66 `sha512_final` / L83 `sha512` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â contexte SHA-512 streaming + one-shot.
- L99-225 `fe_*` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â arithmÃƒÆ’Ã‚Â©tique du corps F_p (p = 2^255-19) : add/sub/mul/sq/inv/pow, encodage/dÃƒÆ’Ã‚Â©codage 32 o.
- L241 `ge_add` / L259 `ge_identity` / L267 `ge_decompress` / L307 `ge_tobytes` / L320 `ge_scalarmult` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â arithmÃƒÆ’Ã‚Â©tique de courbe (coordonnÃƒÆ’Ã‚Â©es ÃƒÆ’Ã‚Â©tendues, dÃƒÆ’Ã‚Â©compression, double-and-add).
- L333 `static void mod_l(out, digest)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©duit un condensÃƒÆ’Ã‚Â© 512 bits mod L (ordre du groupe).
- L377 `int ed25519_verify(pub, msg, msglen, sig)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â vÃƒÆ’Ã‚Â©rification RFC 8032 : S < L, [S]B == R + [k]A avec k = SHA-512(RÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬â€œAÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬â€œmsg) mod L.

</details>

### 7.8 Firmware ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `main.c`, `wifi.c`, `cfgstore.c`, `alerts.c`, `odo.c`, `blackbox.c`, `macro.c`, `power.c`, `httpd_min.c`, `tls.c`, `ble.c`, `mdns_svc.c`, `clock.c`, `led.c` : toutes les fonctions

<details>
<summary>ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã¢â‚¬Â¹ <b>14 autres modules C ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ~80 fonctions</b> ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â cliquer pour dÃƒÆ’Ã‚Â©plier</summary>

#### firmware_c/src/main.c
- L51 `int main(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â point d'entrÃƒÆ’Ã‚Â©e : stdio/watchdog, ota_boot_check, cfg_boot, RTC/blackbox/macros, WiFi (STA puis AP fallback Ãƒâ€šÃ‚Â« RoverAP Ãƒâ€šÃ‚Â»), capteurs, mDNS, HTTP, BLE/TLS, power, lancement core1 (boucle moteurs) puis boucle serveur TCP 4242.

#### firmware_c/src/wifi.c
- L28 `wifi_cfg_defaults` / L34 `wifi_cfg_set` / L44 `wifi_cfg_clear` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â table RAM des SSID/mots de passe (dÃƒÆ’Ã‚Â©fauts, ÃƒÆ’Ã‚Â©criture, vidage d'une entrÃƒÆ’Ã‚Â©e).
- L52 `static wifi_cfg_find(ssid)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â indice de l'entrÃƒÆ’Ã‚Â©e correspondant au SSID, -1 sinon.
- L59 `wifi_cfg_add(ssid, pass)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ajoute un SSID (maj du mdp si existant), -1 si table pleine.
- L69 `wifi_cfg_del(ssid)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â supprime l'entrÃƒÆ’Ã‚Â©e du SSID.
- L76 `wifi_cfg_ssid(i)` / L80 `wifi_cfg_pass(i)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â accesseurs (NULL si hors limites).
- L100 `static wifi_scan_cb(env, res)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback CYW43 de scan : retient le meilleur BSSID (RSSI max) parmi les SSID connus, fallback prÃƒÆ’Ã‚Â©fixe Ãƒâ€šÃ‚Â« sfr_3af8 Ãƒâ€šÃ‚Â».
- L135 `static wifi_scan_run(b, max_ms)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lance un scan actif, pompe poll/watchdog jusqu'ÃƒÆ’Ã‚Â  la fin ou timeout.
- L165 `int wifi_sta_try(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â tentative STA (PM off, scan, join verrouillÃƒÆ’Ã‚Â© sur le meilleur BSSID) ; 1 si OK.
- L209 `void wifi_ap_start(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dÃƒÆ’Ã‚Â©marre l'AP fallback Ãƒâ€šÃ‚Â« RoverAP Ãƒâ€šÃ‚Â» et pompe jusqu'au lien AP/DHCP.
- L221 `wifi_print_ip` / L227 `wifi_ssid_courant` / L231 `wifi_ip_str` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â IP console, SSID courant, IP formatÃƒÆ’Ã‚Â©e.
- L237 `void wifi_keepalive(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â surveillance du lien : reconnexion auto STA, reboot aprÃƒÆ’Ã‚Â¨s 60 s de perte, rebascule APÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢STA toutes les 30 s sans client.
- L297 `bool wifi_init(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init driver CYW43 (pays France) + PM off.
- L304 `wifi_touch_last_check` / L307 `wifi_rssi_dbm` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â repousse le prochain contrÃƒÆ’Ã‚Â´le ; RSSI STA en dBm.
- L316 `bool wifi_hard_recover(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â hard reset CYW43 sans reboot (deinit, pulse WL_REG_ON, rÃƒÆ’Ã‚Â©init) + recrÃƒÆ’Ã‚Â©e TCP/mDNS/HTTP ; reboot complet aprÃƒÆ’Ã‚Â¨s 3 ÃƒÆ’Ã‚Â©checs.

#### firmware_c/src/cfgstore.c (config flash 0x1F0000, CFG_VERSION=3)
- L22 `static crc32_calc` / L32 `static cfg_crc_of` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â CRC32 de buffer / de la partie utile de la config.
- L37 `void cfg_defaults(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â valeurs par dÃƒÆ’Ã‚Â©faut de config.h (token, vitesses, seuils, powersave, OTA non signÃƒÆ’Ã‚Â© refusÃƒÆ’Ã‚Â©).
- L53 `static cfg_sane(f)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â cohÃƒÆ’Ã‚Â©rence d'une image flash (plages, NUL, NaN exclus).
- L72 `bool cfg_flash_valid(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â magic + version + CRC + sanity du secteur 0x1F0000.
- L82 `cfg_sync_wifi_from_wifi` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â copie la table WiFi RAM vers l'image ÃƒÆ’Ã‚Â  sauvegarder.
- L94 `void cfg_boot(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â charge la config au boot (flash si valide, sinon dÃƒÆ’Ã‚Â©fauts) et applique token + SSID avant wifi_init.
- L124 `int cfg_save(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©criture atomique (core1 parkÃƒÆ’Ã‚Â© en RAM, erase + program + relecture) ; 0 si OK.

#### firmware_c/src/alerts.c (batterie + tilt + lockout + LED)
- L54 `alerts_init` / L64 `alerts_lockout` / L65 `alerts_tilt_active` / L66 `alerts_bat_v` / L67 `alerts_temp_c` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©tat et accesseurs.
- L70 `static poll_imu(now)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â tilt persistant > 1 s (seuil cfg) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Ãƒâ€šÃ‚Â« warn tilt Ãƒâ€šÃ‚Â» + lockout, relÃƒÆ’Ã‚Â¢chement ÃƒÆ’Ã‚Â  plat.
- L102 `static poll_bat(now)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ãƒâ€šÃ‚Â« warn bat_low Ãƒâ€šÃ‚Â»/Ãƒâ€šÃ‚Â« warn bat_crit Ãƒâ€šÃ‚Â» sous les seuils, hystÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©sis de relÃƒÆ’Ã‚Â¢chement.
- L137 `void alerts_poll(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â poll principal core0 : lance poll_imu/poll_bat, calcule le lockout, rÃƒÆ’Ã‚Â©-affirme moteurs_stop(), positionne led_alert.
- L154 `void alerts_status_line(buf, n)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ligne Ãƒâ€šÃ‚Â« status ... Ãƒâ€šÃ‚Â» complÃƒÆ’Ã‚Â¨te (uptime, wifi, ssid, ip, rssi, bat, temp, tilt, lockout, ota, vbus, pm).

#### firmware_c/src/odo.c (odomÃƒÆ’Ã‚Â©trie encodeurs reg 0x20+)
- L42 `odo_init` / L50 `odo_read(raw)` / L63 `odo_update` / L84 `odo_get(c)` / L96 `odo_reset` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init, lecture brute, cumul des deltas, copie seqlock, raz.
- L107 `odo_moy_imp` / L114 `odo_dist_m` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â moyenne des 4 compteurs en impulsions / en mÃƒÆ’Ã‚Â¨tres.
- L121 `void odo_do_go(m)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ãƒâ€šÃ‚Â« go <m> Ãƒâ€šÃ‚Â» en boucle fermÃƒÆ’Ã‚Â©e encodeurs (timeout 30 s, abandon obstacle), puis Ãƒâ€šÃ‚Â« go_end Ãƒâ€šÃ‚Â».
- L174 `void odo_do_turn(deg)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ãƒâ€šÃ‚Â« turn <deg> Ãƒâ€šÃ‚Â» en boucle fermÃƒÆ’Ã‚Â©e (diffÃƒÆ’Ã‚Â©rence roues G/D, gyro Z en secours), puis Ãƒâ€šÃ‚Â« turn_end Ãƒâ€šÃ‚Â».
- L229 `void odo_stall_check(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â blocage dÃƒÆ’Ã‚Â©tectÃƒÆ’Ã‚Â© (consigne non nulle > 2 s, encodeurs immobiles) : stop + Ãƒâ€šÃ‚Â« warn stall Ãƒâ€šÃ‚Â».

#### firmware_c/src/blackbox.c (ring flash 0x1E0000, 15 secteurs)
- L73 `bb_flash_lock` / L93 `bb_flash_unlock` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â parque/rÃƒÆ’Ã‚Â©veille core1 en RAM autour des opÃƒÆ’Ã‚Â©rations flash.
- L101 `static bb_erase_sect` / L109 `static bb_prog_page` / L118 `static bb_new_sector` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â erase 4 Ko, program 256 o, en-tÃƒÆ’Ã‚Âªte de secteur (magic+seq+crc16), IRQ off.
- L131 `static bb_hdr_valid` / L136 `static bb_rec_valid` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â validation en-tÃƒÆ’Ã‚Âªte secteur / record 64 o.
- L141 `void bb_init(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â au boot, relit le ring pour reprendre ÃƒÆ’Ã‚Â  la bonne position.
- L191 `bb_start` / L199 `bb_stop` / L205 `bb_is_active` / L206 `bb_is_dumping` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â contrÃƒÆ’Ã‚Â´le de l'enregistrement.
- L208 `bb_status_line` / L218 `void bb_tick(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ligne Ãƒâ€šÃ‚Â« log status Ãƒâ€šÃ‚Â» ; ÃƒÆ’Ã‚Â©criture d'un record 64 o toutes les BB_PERIOD_US (gel pendant l'OTA).
- L283 `int bb_erase_all(void)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â efface tout le ring (jamais pendant l'OTA).
- L305 `bb_dump_start` / L330 `bb_dump_stop` / L334 `bb_dump_tick` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dump : liste des secteurs triÃƒÆ’Ã‚Â©s par seq, envoi de 8 records Ãƒâ€šÃ‚Â« log ... Ãƒâ€šÃ‚Â» par tour puis Ãƒâ€šÃ‚Â« log_end Ãƒâ€šÃ‚Â».

#### firmware_c/src/macro.c (RAM 4ÃƒÆ’Ã¢â‚¬â€256 cmd + flash 0x1EF000)
- L34 `static macro_find` / L40 `static macro_free_slot` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â recherche par nom / premier slot libre.
- L46 `macro_init` / L55 `macro_rec_start` / L72 `macro_rec_stop` / L78 `macro_rec_stop_silent` / L80 `macro_rec_hook` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init flash, dÃƒÆ’Ã‚Â©but/fin d'enregistrement (avec/sans notification), ajout d'une commande timestampÃƒÆ’Ã‚Â©e.
- L92 `macro_play_start` / L103 `macro_play_stop_silent` / L106 `macro_play_tick` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rejeu d'une macro via l'interprÃƒÆ’Ã‚Â©teur commun, Ãƒâ€šÃ‚Â« play_end Ãƒâ€šÃ‚Â» ÃƒÆ’Ã‚Â  la fin.
- L126 `macro_list_send` / L137 `macro_del` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â liste Ãƒâ€šÃ‚Â« macro <nom> n=<n> Ãƒâ€šÃ‚Â» + Ãƒâ€šÃ‚Â« macro_end Ãƒâ€šÃ‚Â» ; suppression RAM.
- L148 `macro_flash_save` / L209 `macro_flash_load` / L253 `macro_flash_erase` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â persistance flash secteur 0x1EF000 (core1 parkÃƒÆ’Ã‚Â©) / rechargement XIP / effacement.

#### firmware_c/src/power.c (powersave opt-in + sleep logiciel)
- L52 `ps_mode_str(m)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â mode ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ chaÃƒÆ’Ã‚Â®ne (Ãƒâ€šÃ‚Â« min Ãƒâ€šÃ‚Â»/Ãƒâ€šÃ‚Â« perf Ãƒâ€šÃ‚Â»/Ãƒâ€šÃ‚Â« off Ãƒâ€šÃ‚Â»).
- L62 `ps_auto_engage(...)` / L74 `ps_select_mode(...)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â fonctions pures testables host : dÃƒÆ’Ã‚Â©cision du PM auto (batterie, sans client, inactif ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥ 30 s, moteurs au repos) et choix du mode effectif.
- L86 `static power_read_vbus_impl` / L94 `power_vbus` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lecture VBUS via GPIO du CYW43 (GP24 pris par le WiFi sur Pico W).
- L98 `static ps_pm_value` / L107 `power_set_mode` / L114 `power_invalidate` / L116 `power_pm_mode` / L117 `power_auto_active` / L119 `power_pm_str` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â application du PM CYW43 (ioctl SDIO, boucle principale uniquement) et accesseurs.
- L129 `power_touch` / L130 `power_last_activity` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â signalement d'activitÃƒÆ’Ã‚Â© pour le dÃƒÆ’Ã‚Â©lai d'inactivitÃƒÆ’Ã‚Â©.
- L132 `power_init` / L143 `power_poll` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init (VBUS + PM cfg) ; poll 1 Hz : relit VBUS, recalcule/rÃƒÆ’Ã‚Â©applique le PM (rÃƒÆ’Ã‚Â©pare un hard recover).
- L169 `power_sleeping` / L170 `power_sleep_remaining` / L185 `int power_do_sleep(s)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â sleep logiciel bloquant : moteurs stop, core1 parkÃƒÆ’Ã‚Â© RAM, PM max, CPU 48 MHz, LED off, rÃƒÆ’Ã‚Â©veil timer/commande/client/BOOTSEL/VBUS, restauration complÃƒÆ’Ã‚Â¨te.

#### firmware_c/src/httpd_min.c (HTTP 8080 + CORS build 1415)
- L52 `static tx_push` / L61 `tx_push_str` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â empilement octets/chaÃƒÆ’Ã‚Â®ne dans le ring TX HTTP (troncature sÃƒÆ’Ã‚Â©curisÃƒÆ’Ã‚Â©e).
- L64 `static http_respond(...)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â construit une rÃƒÆ’Ã‚Â©ponse HTTP complÃƒÆ’Ã‚Â¨te (en-tÃƒÆ’Ã‚Âªtes CORS + body + Connection: close).
- L82 `http_respond_json` / L88 `static query_has_token(q)` / L102 `static qparam` / L119 `static qint` / L128 `static clamp_l` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rÃƒÆ’Ã‚Â©ponse JSON, vÃƒÆ’Ã‚Â©rification `token=`, extraction paramÃƒÆ’Ã‚Â¨tres query, clamp.
- L133 `page_index` / L159 `page_help` / L185 `page_status` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â pages HTML pilotage, aide texte, JSON /status.json (bat, imu, ip, ssid, mode, uptime_s, fw, rssi, lockout).
- L215 `static http_handle(path, query)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â aiguillage des endpoints (`/`, `/move`, `/stop`, `/speed`, `/status.json`, `/help`) aprÃƒÆ’Ã‚Â¨s vÃƒÆ’Ã‚Â©rification du token (403 sinon).
- L264 `static http_cli_reset_state` / L272 `http_close_cli` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â reset ÃƒÆ’Ã‚Â©tat client / fermeture propre (callbacks dÃƒÆ’Ã‚Â©tachÃƒÆ’Ã‚Â©s avant close).
- L284 `static http_recv_cb` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback lwIP recv : accumule la requÃƒÆ’Ã‚Âªte, parse mÃƒÆ’Ã‚Â©thode/URI/query, flag traitÃƒÆ’Ã‚Â© hors callback ; 204 pour OPTIONS (preflight CORS).
- L342 `static http_err_cb` / L351 `static http_accept_cb` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â erreur (RST/timeout) ; accept (un seul client HTTP ÃƒÆ’Ã‚Â  la fois).
- L372 `httpd_min_init` / L386 `httpd_min_reset` / L395 `httpd_min_pump` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â crÃƒÆ’Ã‚Â©ation listen 8080 / fermeture (hard recover) / boucle principale : recrÃƒÆ’Ã‚Â©e le listen si perdu, traite la requÃƒÆ’Ã‚Âªte (204/400/405/431), flush ring TX, ferme aprÃƒÆ’Ã‚Â¨s envoi.

#### firmware_c/src/tls.c (TLS 4243, compilÃƒÆ’Ã‚Â© si ROVER_TLS=ON)
- L53 `tls_is_connected` / L55 `tls_send_line` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©tat connexion / empilement fifo TX TLS.
- L65 `static tls_client_oublie` / L77 `static tls_client_perdu` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â reset ÃƒÆ’Ã‚Â©tat sans toucher au pcb / fermeture propre du pcb courant.
- L90 `static tls_recv_cb` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback altcp recv : alimente OTA binaire/hash si actif, dÃƒÆ’Ã‚Â©coupe les lignes texte pour le parser commun.
- L195 `static tls_err_cb` / L202 `static tls_accept_cb` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â erreur (RST/handshake KO) ; accept client TLS unique + auth + Ãƒâ€šÃ‚Â« hello Ãƒâ€šÃ‚Â».
- L225 `tls_srv_init` / L255 `static tls_tx_flush` / L274 `tls_poll` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â crÃƒÆ’Ã‚Â©ation serveur altcp_tls port 4243 (cert auto-signÃƒÆ’Ã‚Â© DER embarquÃƒÆ’Ã‚Â©) / vidage fifo TX / boucle principale (retry listen, flush OTA stagÃƒÆ’Ã‚Â©, drop auth KO ou inactif > CLIENT_IDLE_S).

#### firmware_c/src/ble.c (BLE NUS Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â», compilÃƒÆ’Ã‚Â© si ROVER_BLE=ON)
- L56 `ble_send_line` / L65 `ble_is_connected` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â empilement fifo TX BLE (notifications) / ÃƒÆ’Ã‚Â©tat connexion.
- L71 `static ble_tx_pump` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â envoi des lignes en attente en notifications NUS, fragmentÃƒÆ’Ã‚Â©es selon le MTU (ATT_EVENT_CAN_SEND_NOW).
- L94 `static ble_spp_handler` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â handler btstack NUS : octets RX (lignes ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ parser commun) + ÃƒÆ’Ã‚Â©vÃƒÆ’Ã‚Â©nements CCCD.
- L135 `static ble_packet_handler` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©vÃƒÆ’Ã‚Â©nements HCI/ATT : rÃƒÆ’Ã‚Â©-advertising, connexion LE (reset auth + Ãƒâ€šÃ‚Â« hello Ãƒâ€šÃ‚Â»), dÃƒÆ’Ã‚Â©connexion (stop moteurs/scan si plus aucun client), CAN_SEND_NOW.
- L194 `ble_init` / L222 `ble_poll` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init pile (L2CAP, SMP, GATT NUS) + advertising + BT on ; poll non bloquant (CAN_SEND_NOW, dÃƒÆ’Ã‚Â©connexion aprÃƒÆ’Ã‚Â¨s Ãƒâ€šÃ‚Â« err auth Ãƒâ€šÃ‚Â»).

#### firmware_c/src/mdns_svc.c, clock.c, led.c
- mdns_svc.c L23 `static mdns_add_all` / L42 `mdns_svc_start` / L48 `mdns_svc_restart` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â annonce `astra-rover.local` + `_rover._tcp:4242` (UDP 5353), re-annonce aprÃƒÆ’Ã‚Â¨s hard recover.
- clock.c L26 `clock_sntp_cb` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callback SNTP : mÃƒÆ’Ã‚Â©morise l'heure, pose un flag (jamais de rtc_set_datetime en callback). L33/L42 `days_from_civil`/`civil_from_days` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â conversion date civile ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬Â jours epoch (Hinnant). L55 `clock_init` / L72 `clock_sntp_start` / L90 `clock_poll` / L122 `clock_is_synced` / L124 `clock_ts_ms` / L136 `clock_format` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â RTC 1 Hz, SNTP poll (pool.ntp.org, fallback DNS 1.1.1.1), application diffÃƒÆ’Ã‚Â©rÃƒÆ’Ã‚Â©e, ts ms, format ISO 8601.
- led.c L10 `led_hw(on)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â pilote la GPIO LED du CYW43 (jamais depuis un callback lwIP ni l'autre core). L14 `led_update` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â patterns (5 Hz erreur, 1 Hz warn, boot/wifi/AP/OTA/client) + flash prioritaire paquet < 100 ms.

</details>

### 7.9 Android (`android/app/src/main/java/com/astrarover/app/`) + webapp (`github/webapp/index.html`) : toutes les fonctions

<details>
<summary>ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã¢â‚¬Â¹ <b>Android (4 fichiers Kotlin) + webapp (JS) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ~45 fonctions</b> ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â cliquer pour dÃƒÆ’Ã‚Â©plier</summary>

#### MainActivity.kt
- L23 `class MainActivity` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ActivitÃƒÆ’Ã‚Â© principale : visage animÃƒÆ’Ã‚Â© (FaceView), tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©commande 2 joysticks, serveur camÃƒÆ’Ã‚Â©ra MJPEG.
- L39 `onCreate(savedInstanceState)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â init vue, restaure IP/token/cible push (SharedPreferences), branche boutons/joysticks, boucle `move` 20 Hz, permissions camÃƒÆ’Ã‚Â©ra, dÃƒÆ’Ã‚Â©marre MJPEG.
- L57/L58 callbacks onglets ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â affichent visage (`showFace()`) ou contrÃƒÆ’Ã‚Â´les (`showControls()`).
- L60-61 callback `RoverLink.onState` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â met ÃƒÆ’Ã‚Â  jour le statut et l'humeur du visage (HAPPY si connectÃƒÆ’Ã‚Â©, ERROR sinon).
- L68 callback `btnConnect` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â enregistre IP/token, connecte ou dÃƒÆ’Ã‚Â©connecte selon l'ÃƒÆ’Ã‚Â©tat.
- L73 callback `btnStop` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â remet joysticks et consignes ÃƒÆ’Ã‚Â  zÃƒÆ’Ã‚Â©ro, envoie `stop`.
- L77-83 `SeekBar.OnSeekBarChangeListener` (`onProgressChanged`/`onStartTrackingTouch`/`onStopTrackingTouch`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â slider vitesse : affiche le % et envoie `speed` (clamp 15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40).
- L85 callback `btnPush` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â enregistre la cible push, dÃƒÆ’Ã‚Â©marre le push MJPEG vers elle, toast de confirmation.
- L95/L101 callbacks `attachStick.onChange` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â joystick gauche : vx/vy + regard du visage ; joystick droit : pivot w.
- L107 `Thread { ... }` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â boucle infinie : envoie `move(vx,vy,w)` ÃƒÆ’Ã‚Â  20 Hz tant qu'un joystick est actif, visage MOVING.
- L131 `showFace()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â onglet visage seul, paysage.
- L140 `showControls()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â onglet tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©commande, portrait.
- L150 `attachStick(stick, knob, onChange)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â joystick tactile gÃƒÆ’Ã‚Â©nÃƒÆ’Ã‚Â©rique : dx/dy normalisÃƒÆ’Ã‚Â©s [-100,100], dÃƒÆ’Ã‚Â©place le knob, notifie, `stop` au relÃƒÆ’Ã‚Â¢chement.
- L151 `stick.setOnTouchListener` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©vÃƒÆ’Ã‚Â©nements DOWN/MOVE/UP/CANCEL (calcul dÃƒÆ’Ã‚Â©placements, recentrage, dÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©gation).
- L173 `localIp()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â premiÃƒÆ’Ã‚Â¨re IPv4 non-loopback de l'appareil (URL camÃƒÆ’Ã‚Â©ra pull affichÃƒÆ’Ã‚Â©e).
- L188 `onDestroy()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dÃƒÆ’Ã‚Â©connecte le lien TCP et arrÃƒÆ’Ã‚Âªte le serveur MJPEG.

#### FaceView.kt
- L15 constructeur ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â initialise les peintures de la vue personnalisÃƒÆ’Ã‚Â©e.
- L19 `enum State` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â IDLE, HAPPY, MOVING, OBSTACLE, LOWBAT, ERROR.
- L22 setter `state` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dÃƒÆ’Ã‚Â©clenche `invalidate()`.
- L25 setters `lookX/lookY` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â direction du regard [-1,1], dÃƒÆ’Ã‚Â©clenche le redessin.
- L38 `onDraw(c)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dessine fond/panneau arrondi, yeux avec clignement + pupilles suivant le regard, bouche selon l'ÃƒÆ’Ã‚Â©tat.
- L109 `onAttachedToWindow()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dÃƒÆ’Ã‚Â©marre la boucle d'animation (Handler 16 ms).
- L114 `Runnable.run()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â invalide la vue toutes les 16 ms (~60 fps).

#### RoverLink.kt
- L13 constructeur(onState) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â client TCP avec callback de changement d'ÃƒÆ’Ã‚Â©tat.
- L27 `connect()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Socket 4242, `auth <token>`, attend `ok auth`, envoie `speed 25`, lance readLoop/pollLoop.
- L51 `disconnect()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â envoie `stop`, annule les coroutines, ferme la socket, notifie.
- L59 `readLoop()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lit les lignes reÃƒÆ’Ã‚Â§ues : relaie les `warn` au callback, signale la perte en fin de flux.
- L73 `pollLoop()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â envoie `status` toutes les 2 s tant que connectÃƒÆ’Ã‚Â©.
- L80 `sendRaw(cmd)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©crit une commande terminÃƒÆ’Ã‚Â©e par `\n`, synchronisÃƒÆ’Ã‚Â©.
- L86 `move(vx,vy,w)` / L87 `stop()` / L88 `speed(p)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â commandes vers le rover si connectÃƒÆ’Ã‚Â©.

#### MjpegServer.kt
- L14 constructeur(port=8081) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â serveur MJPEG paramÃƒÆ’Ã‚Â©trÃƒÆ’Ã‚Â© par le port.
- L24 `startPush()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â thread poussant le flux MJPEG vers `pushTarget` (PC:9090).
- L29 callback thread push ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©crit chaque frame JPEG en multipart vers le PC ÃƒÆ’Ã‚Â  ~15 fps.
- L50 `start(onFrame)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ouvre la camÃƒÆ’Ã‚Â©ra arriÃƒÆ’Ã‚Â¨re, preview NV21 ~640x480, conversion JPEG, tampon, serveur HTTP d'acceptation.
- L63 `Camera.setPreviewCallback` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â NV21 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ JPEG (YuvImage qualitÃƒÆ’Ã‚Â© 70), `onFrame` + tampon circulaire (3 frames).
- L74/L78 threads accept/service ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â boucle d'acceptation ServerSocket, un thread de service par client.
- L86 `serve(client)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â sert un client en multipart/x-mixed-replace ~15 fps, ferme proprement.
- L111 `stop()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â arrÃƒÆ’Ã‚Âªte le push, ferme le serveur, libÃƒÆ’Ã‚Â¨re la camÃƒÆ’Ã‚Â©ra, vide le tampon.

#### github/webapp/index.html (JS)
- L224 `const $ = id => ...` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â raccourci getElementById.
- L233 `saveCfg()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â enregistre IP+token en localStorage, construit `base=http://<IP>:8080`, loggue, lance la connexion.
- L244 `log(msg, cls)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ligne horodatÃƒÆ’Ã‚Â©e au journal visuel (120 lignes max, classes ok/err).
- L256 `setConn(ok)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â pastille de connexion verte/rouge, affiche/masque cartes et STOP.
- L267 `async api(path, params)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â GET HTTP avec `?token=`, retourne le JSON (ou `{http_<status>}`).
- L276 `async connect()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â teste `/status.json` pour valider l'auth, applique le statut, loggue.
- L294 `applyStatus(s)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â jauges (batterie seuils couleur, RSSI, mode, fw), bandeau LOCKOUT + stop auto si lockout.
- L312 `setInterval(2000)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â polling `/status.json` toutes les 2 s, marque hors ligne si ÃƒÆ’Ã‚Â©chec.
- L322 `stickSet(dx, dy)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â joystick px ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ vx/vy [-100,100], dÃƒÆ’Ã‚Â©place le knob, ÃƒÆ’Ã‚Â©tat actif.
- L336 `stickReset()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â joystick au centre, vx/vy=0, recalcule rotation.
- L342 `updateRot()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â consigne w (boutons rotatifs ÃƒÆ’Ã¢â‚¬â€60, stick relÃƒÆ’Ã‚Â¢chÃƒÆ’Ã‚Â© uniquement).
- L348/L355 pointerdown/pointermove ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â capture du pointeur, `stickSet` ÃƒÆ’Ã‚Â  chaque dÃƒÆ’Ã‚Â©placement.
- L360 `stickEnd(e)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â fin de toucher : libÃƒÆ’Ã‚Â¨re le pointeur, centre le stick.
- L369 `bindHold(id, dir)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â bouton rotation en mode maintien.
- L371/L372 `on`/`off` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â callbacks appui/relÃƒÆ’Ã‚Â¢chement des boutons rotatifs (`rotHeld`).
- L383 `setInterval(50)` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â envoi `/move` ÃƒÆ’Ã‚Â  20 Hz tant que mouvement actif, `/stop` au relÃƒÆ’Ã‚Â¢chement.
- L396 `setInterval(300)` dead-man ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â `stop` si mouvement actif sans envoi rÃƒÆ’Ã‚Â©ussi depuis > 1,5 s.
- L401 `async sendStop()` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â appelle `/stop`, remet la consigne courante ÃƒÆ’Ã‚Â  zÃƒÆ’Ã‚Â©ro.
- L407 callback `btnStop` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â reset joystick/rotation, envoie STOP, loggue.
- L415 callback `speedEl change` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â affiche le % et envoie `/speed?p=`, loggue.

</details>

## 8. Connexion depuis Internet (ex-infra/CONNEXION_INTERNET.md)

Le rover est une Pico W : **pas de client de tunnel embarquÃƒÆ’Ã‚Â©** (pas de 4G, CGNAT) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ le
**tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone embarquÃƒÆ’Ã‚Â© est la passerelle**. Deux variantes, mÃƒÆ’Ã‚Âªmes ports/protocole :

| Variante | Chemin | Latence | Fichiers |
|---|---|---|---|
| **A ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Tailscale** (recommandÃƒÆ’Ã‚Â©e, en place) | PC ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬WireGuardÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ tel ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬hotspotÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover | 10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40 ms direct (60ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“150 si DERP) | `infra/tailscale/` |
| **B ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â VPS + frp** (plan B dÃƒÆ’Ã‚Â©terministe) | PC ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬VPS:4242ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ frps ÃƒÂ¢Ã¢â‚¬Â¢Ã‚ÂÃƒÂ¢Ã¢â‚¬Â¢Ã‚Â frpc (tel) ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬hotspotÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover | 35ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“70 ms | `infra/frp/` |

**Mise en service Tailscale (dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  faite)** : PC `<IP-PC-TAILSCALE>` annonce `10.194.178.0/24`
(route approuvÃƒÆ’Ã‚Â©e) ; tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone `<IP-TEL-TAILSCALE>` accepte les routes ; hotspot Ãƒâ€šÃ‚Â« RoverPC Ãƒâ€šÃ‚Â»
(10.194.178.x) hÃƒÆ’Ã‚Â©bergÃƒÆ’Ã‚Â© par le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ; rover = `10.194.178.52`. Test : `tailscale ping 10.194.178.52`.
ÃƒÂ¢Ã…Â¡Ã‚Â ÃƒÂ¯Ã‚Â¸Ã‚Â Ne PAS activer Ãƒâ€šÃ‚Â« Bloquer les connexions hors VPN Ãƒâ€šÃ‚Â» sur le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone (ÃƒÆ’Ã‚Â§a couperait le hotspot).

**Profils app PC** (`rover_conn.py` + `rover_conn.json`) : `local` (IP rover en direct),
`tailnet` (100.x du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone), `relais` (IP VPS frp). Token via variable d'env `ROVER_TOKEN`.
Test de bout en bout : `py infra\pc\relay_check.py --host <ip>` (auth + RTT + gigue + `status` + verdict).

**SÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© si exposition** : token obligatoire + `settoken`, tunnel frp chiffrÃƒÆ’Ã‚Â©
(`transport.tls.enable=true`), OTA signÃƒÆ’Ã‚Â©e, ACL Tailscale limitÃƒÆ’Ã‚Â©es, Security List Oracle
(7000/tcp + 4242/tcp) pour la variante B. **Ne jamais rejouer une consigne moteur aprÃƒÆ’Ã‚Â¨s
reconnexion** (le code ne le fait pas ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â volontaire).

**DÃƒÆ’Ã‚Â©pannage** : `no matching peer` Tailscale ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ vÃƒÆ’Ã‚Â©rifier `tailscale status` (relay Ãƒâ€šÃ‚Â« par Ãƒâ€šÃ‚Â» = DERP,
route bien prÃƒÆ’Ã‚Â©sente des deux cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â©s) ; dÃƒÆ’Ã‚Â©connexion toutes les 60 s ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ keepalive ping 10 s cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© app ;
lien OK mais moteurs immobiles ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `status` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `lockout=1` (charger la 2S).

---

## 9. Application PC (`app/`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â rover_app.py

Lancer : `py app\rover_app.py` (Python 3.12, tkinter, thÃƒÆ’Ã‚Â¨me sombre). Pages : **ÃƒÂ°Ã…Â¸Ã…Â½Ã‚Â® Conduite /
ÃƒÂ¢Ã…Â¡Ã¢â€žÂ¢ Moteurs / ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã‚Â¡ Capteurs / ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã‚Â· VidÃƒÆ’Ã‚Â©o / ÃƒÂ¢Ã…â€™Ã‚Â¨ Console**.
*(La page Carte, le scan ultrason, le dÃƒÆ’Ã‚Â©tecteur de collision et la page DÃƒÆ’Ã‚Â©mos ont ÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© supprimÃƒÆ’Ã‚Â©s
lors du nettoyage ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â la carte sera recrÃƒÆ’Ã‚Â©ÃƒÆ’Ã‚Â©e intÃƒÆ’Ã‚Â©gralement plus tard.)*

- **Conduite** : clavier **ZQSD** (avant/arriÃƒÆ’Ã‚Â¨re/latÃƒÆ’Ã‚Â©ral) + **Q/E** rotation, envoi `move` ÃƒÆ’Ã‚Â  20 Hz
  tant que touche enfoncÃƒÆ’Ã‚Â©e, `stop` au relÃƒÆ’Ã‚Â¢chÃƒÆ’Ã‚Â© ; STOP gÃƒÆ’Ã‚Â©ant fixe + **ESPACE** ; slider vitesse 15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40 %.
- **Correction de dÃƒÆ’Ã‚Â©rive** : `app/rover_calib.json` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `drift_dps=8.5` (avant : 20 cm ÃƒÆ’Ã‚Â  gauche
  sur 60 cm, ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€ 18,4Ãƒâ€šÃ‚Â°), `drift_dps_back=-8.5` (arriÃƒÆ’Ã‚Â¨re, signe inverse). Lu au dÃƒÆ’Ã‚Â©marrage
  (rover_app.py L153/154), appliquÃƒÆ’Ã‚Â© dans `send_move` (L1445) : `w += radians(DRIFT)/om*100`
  en ligne droite. **Pour changer la correction : ÃƒÆ’Ã‚Â©diter `app/rover_calib.json` et relancer l'app.**
- **VidÃƒÆ’Ã‚Â©o** : onglet ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã‚Â· ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â bouton Ãƒâ€šÃ‚Â« ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â¶ Start Ãƒâ€šÃ‚Â» = pull MJPEG, bouton Ãƒâ€šÃ‚Â« ÃƒÂ¢Ã¢â‚¬Â¡Ã‚Âª Push (rÃƒÆ’Ã‚Â©ception :9090) Ãƒâ€šÃ‚Â» =
  mode push retenu (Ãƒâ€šÃ‚Â§12).
- Reconnexion auto 1ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢5 s, ping keepalive 10 s, **aucune consigne rejouÃƒÆ’Ã‚Â©e aprÃƒÆ’Ã‚Â¨s reconnexion**,
  journal + historique de commandes.

Client CLI : `app/client_pc.py` (`--host --token --cmd`, `--script`, `--plot`, `--csv`, `--tls`).

---

## 10. Webapp GitHub Pages

Repo **public** `Hugo-Pineau/Astra-Rover` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ https://hugo-pineau.github.io/Astra-Rover/ (HTTP 200).
Un seul fichier `github/webapp/index.html`. TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone sur le mÃƒÆ’Ã‚Âªme WiFi que le rover, IP + token
en localStorage. Joystick ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `/move` 20 Hz, STOP gÃƒÆ’Ã‚Â©ant, slider vitesse, tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie `/status.json`
2 Hz (batterie rouge < 6,4 V, RSSI, bandeau LOCKOUT + auto-stop).
**PrÃƒÆ’Ã‚Â©requis firmware ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥ 1415** (CORS `*` + `OPTIONSÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢204` + rssi/lockout dans `/status.json`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â
sinon la page HTTPS bloque le contenu mixte cross-origin. La page servie par le rover lui-mÃƒÆ’Ã‚Âªme
(`http://10.194.178.52:8080/`) marche aussi sans CORS.
ÃƒÂ¢Ã…Â¡Ã‚Â ÃƒÂ¯Ã‚Â¸Ã‚Â Le token transite en `?token=` dans l'URL : ne pas partager l'URL complÃƒÆ’Ã‚Â¨te.

---

## 11. Application Android Ãƒâ€šÃ‚Â« tÃƒÆ’Ã‚Âªte du robot Ãƒâ€šÃ‚Â» (`android/`)

Appli 100 % personnalisable : le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone affiche un **visage de robot animÃƒÆ’Ã‚Â©** qui rÃƒÆ’Ã‚Â©agit ÃƒÆ’Ã‚Â 
l'ÃƒÆ’Ã‚Â©tat du rover, fait tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©commande (2 joysticks), et sert sa camÃƒÆ’Ã‚Â©ra.

- **Onglet 1 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â visage** (paysage) : `FaceView.kt`, yeux qui suivent le joystick, clignement,
  bouches par ÃƒÆ’Ã‚Â©tat (happy/obstacle/lowbat/error/sleepÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦).
- **Onglet 2 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â contrÃƒÆ’Ã‚Â´les** (portrait) : **joystick gauche = dÃƒÆ’Ã‚Â©placement (vx, vy)**, **joystick
  droit = pivot (w)**, STOP gÃƒÆ’Ã‚Â©ant, slider vitesse 15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40 %, bouton CONNECTER (IP `10.194.178.52`
  + token), bouton PUSH vidÃƒÆ’Ã‚Â©o vers le PC.
- Build : ouvrir `android/` dans Android Studio (SDK `C:\Users\hugop\AppData\Local\Android\Sdk`,
  AGP 8.5.2, Kotlin 1.9.24, compileSdk 34) ou `android\build_apk.bat` (Gradle 9.6.0 cachÃƒÆ’Ã‚Â© +
  JBR Android Studio, `gradle.properties` avec `android.useAndroidX=true`, `local.properties`
  avec `sdk.dir=C:/Users/...` en slashes). APK : `android/app/build/outputs/apk/debug/app-debug.apk`,
  installÃƒÆ’Ã‚Â© via `adb install` (tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone en USB debugging).
- Fichiers : `MainActivity.kt` (2 onglets + boucle 20 Hz), `RoverLink.kt` (TCP 4242 auth+move),
  `MjpegServer.kt` (camÃƒÆ’Ã‚Â©ra ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ MJPEG), `FaceView.kt` (visage), `res/layout/activity_main.xml`.

---

## 12. VidÃƒÆ’Ã‚Â©o tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC (intÃƒÆ’Ã‚Â©grÃƒÆ’Ã‚Â©e)

ProblÃƒÆ’Ã‚Â¨me : l'entrÃƒÆ’Ã‚Â©e PCÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone est **filtrÃƒÆ’Ã‚Â©e** (pare-feu Android / ACL Tailscale / isolement AP),
donc le **pull** (`http://<IP-TEL-TAILSCALE>:8081/video` depuis le PC) est bloquÃƒÆ’Ã‚Â©. **Solution retenue :
le PUSH** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone pousse son flux MJPEG vers le PC.

- **TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone** : app AstraRover ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ bouton **PUSH** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `MjpegServer.startPush()` vers
  `<IP-PC-TAILSCALE>:9090` (IP Tailscale du PC), ~15 fps, camÃƒÆ’Ã‚Â©ra arriÃƒÆ’Ã‚Â¨re.
- **PC** : app ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ onglet **ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã‚Â· VidÃƒÆ’Ã‚Â©o** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Ãƒâ€šÃ‚Â« **ÃƒÂ¢Ã¢â‚¬Â¡Ã‚Âª Push (rÃƒÆ’Ã‚Â©ception :9090)** Ãƒâ€šÃ‚Â» ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `PushReader` (rover_app.py L377)
  ÃƒÆ’Ã‚Â©coute :9090 et affiche le flux (Pillow requis, installÃƒÆ’Ã‚Â©).
- Fallback debug : `adb reverse tcp:9090 tcp:9090` + pull `http://127.0.0.1:8081/video`.
- Le flux MJPEG pull reste dispo sur le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone : `http://<IP-tel>:8081/video` (mÃƒÆ’Ã‚Âªme rÃƒÆ’Ã‚Â©seau direct).

---

## 13. Tests, revues et historique (rÃƒÆ’Ã‚Â©sultats clÃƒÆ’Ã‚Â©s)

- **Tests host C** (gcc mingw contre les vrais modules + flash 2 Mo simulÃƒÆ’Ã‚Â©e) : 18 suites,
  **1 437 checks, 0 ÃƒÆ’Ã‚Â©chec** (intÃƒÆ’Ã‚Â©gration2). **Simulateur Python** : 123 tests 0 ÃƒÆ’Ã‚Â©chec
  (54 in-process + 54 standalone 4 canaux + 8 client_pc + 7 TLS).
- **Ancienne suite MicroPython** : 88/88 (massif 17 + sim 9 + connexion 51 + wifi 11) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â bugs
  corrigÃƒÆ’Ã‚Â©s : RST non dÃƒÆ’Ã‚Â©tectÃƒÆ’Ã‚Â© (client zombie bloquait le serveur), buffer RX non bornÃƒÆ’Ã‚Â© (OOM),
  thread recv tuÃƒÆ’Ã‚Â© par paquet corrompu, WiFi sans timeout + fallback AP.
- **Check massif firmware** (8 sessions IA) : 10 critiques C1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“C10 identifiÃƒÆ’Ã‚Â©s (pinscan dans
  callback lwIP, ota_rx_pump aprÃƒÆ’Ã‚Â¨s abort, flash+binaire mÃƒÆ’Ã‚Âªme paquet, i2csc non bornÃƒÆ’Ã‚Â© C8,
  tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie vers client non auth C7, etc.) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â **corrigÃƒÆ’Ã‚Â©s** dans les builds rÃƒÆ’Ã‚Â©cents ; faux positifs
  ÃƒÆ’Ã‚Â©cartÃƒÆ’Ã‚Â©s documentÃƒÆ’Ã‚Â©s. 1 majeur restant connu (N1 : `cyw43_arch_poll()` sans garde `cyw43_up`,
  3 sites ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â  corriger avant exposition publique).
- **Revue UX** (5 sessions) : dÃƒÆ’Ã‚Â©cisions retenues = GUI tkinter hybride, thÃƒÆ’Ã‚Â¨me sombre
  `#1E1E2E/#4ADE80/#F87171`, STOP gÃƒÆ’Ã‚Â©ant + ESPACE, ZQSD+Q/E ÃƒÆ’Ã‚Â  20 Hz, slider 15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40, vidÃƒÆ’Ã‚Â©o MJPEG,
  radar polar, dashboard tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ implÃƒÆ’Ã‚Â©mentÃƒÆ’Ã‚Â© dans `app/rover_app.py`.
- **Dossier Bluetooth SPP** (5 sessions, **non appliquÃƒÆ’Ã‚Â©**) : 4 bloqueurs identifiÃƒÆ’Ã‚Â©s (offset flash
  BTstack = meta OTA 0x1FE000, hard_recover tue BT, `bootloader` joignable par BT, stop inconditionnel
  ÃƒÆ’Ã‚Â  la perte TCP) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â  corriger avant tout patch SPP. Le BLE NUS du firmware reste le canal BT actif.
- Les rapports bruts (check-*, ux-*, bt-*, RAPPORT_*.md) ont ÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© supprimÃƒÆ’Ã‚Â©s au nettoyage ;
  ce Ãƒâ€šÃ‚Â§13 en est le rÃƒÆ’Ã‚Â©sumÃƒÆ’Ã‚Â©.

---

## 14. Repos GitHub & procÃƒÆ’Ã‚Â©dure de push

| Repo | VisibilitÃƒÆ’Ã‚Â© | Contenu |
|---|---|---|
| `Hugo-Pineau/Astra-Rover` | **public** | webapp seule ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ GitHub Pages live |
| `Hugo-Pineau/astra-rover-firmware` | **privÃƒÆ’Ã‚Â©** | source firmware dÃƒÆ’Ã‚Â©polluÃƒÆ’Ã‚Â©e (secrets `***REMOVED***`, `.pem`/`ota_dev_key.txt`/`.bak` exclus, `build*/` exclus via .gitignore) |

**Avant tout push** : copier `GUIDE.md` dans `github/` (miroir de doc), vÃƒÆ’Ã‚Â©rifier qu'aucun
secret n'est prÃƒÆ’Ã‚Â©sent (`config.h` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `***REMOVED***`), ne jamais ajouter `reste/`, `*.uf2`,
`*.pem`, `build*/`. Le connecteur GitHub de l'app ne peut PAS crÃƒÆ’Ã‚Â©er de repo (403) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â crÃƒÆ’Ã‚Â©ation
manuelle sur github.com, push via PAT ou `push_files` (upsert ; les suppressions distantes ne
sont pas automatiques).

---

## 15. Checklist flash / rollback

1. Charger la batterie 2S (ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥ 6,4 V) si conduite prÃƒÆ’Ã‚Â©vue ; USB branchÃƒÆ’Ã‚Â© = carte alimentÃƒÆ’Ã‚Â©e (flash OK mÃƒÆ’Ã‚Âªme batterie faible).
2. `auth <token>` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `bootloader` (ou BOOTSEL physique + replug).
3. `reste\outils\flash_watcher3.ps1 -uf2 reste\firmwares\rover_fw_BUILD1415.uf2` (surveille RPI-RP2).
4. Rebrancher sans BOOTSEL ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ attendre WiFi ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ check read-only : `auth`, `ping`, `status` (ssid/ip/rssi/bat/lockout), `diag ota_code=0`.
5. Rollback si besoin : `rover_fw_BUILD1397_rollback.uf2` (mÃƒÆ’Ã‚Âªme procÃƒÆ’Ã‚Â©dure, BOOTSEL+USB).
6. Jamais d'OTA WiFi sous 6,4 V ; OTA WiFi signÃƒÆ’Ã‚Â©e uniquement (`ota_flash.py --sign-key-file ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦`).

---

---

## 16. Diagramme UML du rover (app + firmware)

### 16.1 Architecture globale (dÃƒÆ’Ã‚Â©ploiement + rÃƒÆ’Ã‚Â©seau)

```mermaid
flowchart LR
    subgraph PC["PC <PC> (<IP-PC-TAILSCALE> Tailscale / 192.168.1.69 WiFi)"]
        APP["app/rover_app.py\ntkinter : App + Rover + Mapper\n+ PushReader :9090"]
        WEB["Navigateur\nwebapp GitHub Pages"]
        CLI["app/client_pc.py\nCLI --cmd/--tls"]
    end
    subgraph TS["Tailscale (WireGuard)"]
        DERP["route 10.194.178.0/24\nannoncÃƒÆ’Ã‚Â©e par le PC"]
    end
    subgraph TEL["TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone Android <TEL> (<IP-TEL-TAILSCALE>)"]
        AND["App AstraRover\nMainActivity / FaceView\nRoverLink / MjpegServer"]
        HOT["Hotspot WiFi Ãƒâ€šÃ‚Â« RoverPC Ãƒâ€šÃ‚Â»\n10.194.178.0/24"]
    end
    subgraph ROVER["Rover ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Pico W 10.194.178.52 (build 1415)"]
        FW["firmware C\nTCP 4242 Ãƒâ€šÃ‚Â· HTTP 8080 Ãƒâ€šÃ‚Â· BLE NUS\nmDNS astra-rover.local"]
        HW["Yahboom 0x26 (I2C0 GP4/5)\nMPU-6050 0x68 (I2C1 GP6/7)\nSRF05 GP16/17 + servo GP22"]
    end
    APP -->|TCP 4242 auth token| DERP
    CLI -->|TCP 4242 / TLS 4243| DERP
    WEB -->|HTTP 8080 ?token=| DERP
    DERP -->|<IP-TEL-TAILSCALE>| AND
    AND -->|TCP 4242| HOT
    HOT -->|10.194.178.52:4242| FW
    FW --> HW
    AND -->|PUSH MJPEG :9090| APP
    FW -.->|mDNS| ROVER
```

### 16.2 Diagramme de classes ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â firmware C (`firmware_c/src/`, build 1415)

```mermaid
classDiagram
    class main["main.c"] {
        +main() : init + multicore_launch_core1 + boucle core0
    }
    class net["net.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â dispatch texte (core0)"] {
        +serveur_tcp() port 4242
        +cmd_handle_line(line, src) L486..L1041
        +net_handle_line_remote(line, src)
        +send_line(s) / send_line_all(tl)
        +client_perdu() / client_oublie()
        +console_usb_poll() +bootsel_poll() e-stop 2 s
        +auth token + lockout 5x/60s + rate-limit 20/s
    }
    class motors["motors.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â boucle moteurs core1 100 Hz"] {
        +move_set(vx,vy,w) L132
        +moteurs_write(m[4]) clamp Ãƒâ€šÃ‚Â±3600, I2C0 0x26 reg 0x07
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
    class ota["ota.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â OTA slot B (fonctions en RAM)"] {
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
    class cfgstore["cfgstore.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â secteur 0x1F0000, CFG_VERSION=3"] {
        +cfg_boot() +cfg_save()
        +cfg : token, wifi[], seuils bat/tilt, powersave, ota_allow_unsigned
    }
    class alerts["alerts.c"] {
        +alerts_poll() bat 5 s + tilt 200 ms
        +alerts_lockout() +alerts_bat_v()
    }
    class odo["odo.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â encodeurs Yahboom reg 0x20+"] {
        +odo_update() +odo_dist_m()
        +odo_do_go(m) +odo_do_turn(deg)
        +odo_stall_check()
    }
    class blackbox["blackbox.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ring 0x1E0000"] { +bb_tick() +bb_start/stop +bb_dump_tick() }
    class macro["macro.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â RAM 4x256 + flash 0x1EF000"] { +macro_rec_hook() +macro_play_tick() }
    class power["power.c"] { +power_poll() +power_do_sleep(s) +power_vbus() }
    class httpd["httpd_min.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â HTTP 8080 + CORS"] { +httpd_min_init() +httpd_min_pump() /status.json /move }
    class tls["tls.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â TLS 4243 optionnel"] { +tls_srv_init() +tls_poll() }
    class ble["ble.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â NUS AstraRover"] { +ble_init() +ble_poll() +ble_send_line() }
    class mdns["mdns_svc.c"] { +mdns_svc_start() astra-rover.local }
    class clock["clock.c ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â RTC + SNTP"] { +clock_poll() +clock_ts_ms() }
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

### 16.3 Diagramme de classes ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â application PC (`app/`, tkinter)

```mermaid
classDiagram
    class App["rover_app.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â App (UI, boucle after())"] {
        +send(c) L1138
        +connect()/_connect_worker() L1166
        +send_move(vx,vy,w) (dÃƒÆ’Ã‚Â©rive calib rover_calib.json)
        +key_down/key_up (ZQSD+Q/E)
        +full_stop() (STOP/ESPACE)
        +video_push() (PushReader :9090)
        +poll_status()
    }
    class Rover["rover_app.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Rover (thread rÃƒÆ’Ã‚Â©seau)"] {
        +_handshake() auth L111
        +send(c) L249 (lock _send_lock)
        +_reader() thread L170
        +_pinger() keepalive 10 s L210
        +_reconnect() auto 1..5 s L194
        +line()/lines()
    }
    class Mapper["rover_app.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Mapper (pose odomÃƒÆ’Ã‚Â©trie/gyro)"] {
        +feed_line(tl) L503 +feed() L526
        +pose_line() L640
    }
    class MjpegReader["rover_app.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â MjpegReader (pull MJPEG :8081)"] {
        +run() +latest()
    }
    class PushReader["rover_app.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â PushReader (ÃƒÆ’Ã‚Â©coute :9090)"] {
        +run() +latest()
    }
    class UI["rover_ui_theme/layout/widgets.py"] {
        TopBar, Sidebar, Card, RoundButton, jauges bat/RSSI, ScanPlot supprimÃƒÆ’Ã‚Â©
    }
    class Conn["rover_conn.py + rover_conn.json"] {
        profils local/relais/tailnet persistÃƒÆ’Ã‚Â©s
    }
    App --> Rover : TCP 4242
    App --> Mapper : flux tl 50 ms (pose HUD + pivot gyro)
    App --> MjpegReader : vidÃƒÆ’Ã‚Â©o pull
    App --> PushReader : vidÃƒÆ’Ã‚Â©o push
    App --> UI
    App --> Conn : profils
```

### 16.4 Diagramme de classes ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â application Android (`android/`, Kotlin)

```mermaid
classDiagram
    class MainActivity["MainActivity.kt ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 2 onglets"] {
        +showFace() paysage
        +showControls() portrait
        +attachStick() joystick -> nx,ny [-100,100]
        +boucle 20 Hz -> link.move(vx,vy,w)
        stickL = vx,vy ; stickR = w (pivot)
    }
    class RoverLink["RoverLink.kt ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â TCP 4242"] {
        +connect() : Socket + auth token 1re ligne
        +move(vx,vy,w) L86 +stop() +speed()
        +readLoop() : lignes warn
    }
    class MjpegServer["MjpegServer.kt ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â camÃƒÆ’Ã‚Â©ra"] {
        +startPush(host,port) : PUSH vers PC:9090 ~15 fps L24
        +start() : serveur pull MJPEG :8081 L77
    }
    class FaceView["FaceView.kt ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â visage animÃƒÆ’Ã‚Â©"] {
        +State : IDLE/HAPPY/MOVING/OBSTACLE/LOWBAT/ERROR
        +lookX/lookY (regard) +blink
        +onDraw() : yeux + bouche, boucle 16 ms
    }
    MainActivity --> RoverLink
    MainActivity --> MjpegServer
    MainActivity --> FaceView
```

### 16.5 Diagramme de sÃƒÆ’Ã‚Â©quence ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Ãƒâ€šÃ‚Â« avancer Ãƒâ€šÃ‚Â» (ZQSD ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ moteurs)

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
    UI->>A: touche Z enfoncÃƒÆ’Ã‚Â©e (vx=100)
    A->>A: correction dÃƒÆ’Ã‚Â©rive (rover_calib.json drift_dps)
    A->>R: send("move 100 0 <w>")
    R->>N: (1re ligne: "auth <token>" -> ok auth)
    R->>N: "move 100 0 <w>"
    N->>AL: lockout=1 ? obstacle < 25 cm ?
    alt garde OK
        N->>M: move_set(100, 0, w)
        M->>M: c = sÃƒâ€šÃ‚Â·MÃƒâ€šÃ‚Â·[vx,vy,w] ; clamp Ãƒâ€šÃ‚Â±3600
        M->>D: trame 8 octets int16 big-endian
        D-->>M: ACK + encodeurs (reg 0x20+)
        N-->>R: flux "tl ..." 50 ms (tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie)
        R-->>A: parse tl -> Mapper.feed -> carte
    else garde KO
        N-->>R: "err lockout" / "err obstacle"
        R-->>UI: stop auto
    end
    UI->>A: touche relÃƒÆ’Ã‚Â¢chÃƒÆ’Ã‚Â©e -> full_stop -> "stop"
```

### 16.6 Diagramme de sÃƒÆ’Ã‚Â©quence ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â OTA signÃƒÆ’Ã‚Â©e (`flashs`)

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
    N->>O: ota_feed_hash() -> SHA-512 uniquement, 0 ÃƒÆ’Ã‚Â©criture
    O->>E: ota_verify_sig() (boucle principale, jamais en callback)
    alt signature OK
        E-->>O: 1
        O-->>N: "ok_sig" -> park core1 en RAM (core1_spin)
        N-->>PC: "ready" (pass 2)
        PC->>N: <len> octets renvoyÃƒÆ’Ã‚Â©s
        N->>O: ota_feed() -> erase secteur par secteur + program
        O->>F: ÃƒÆ’Ã‚Â©criture slot B + meta 0x1FF000 (crc)
        O-->>N: "ok <crc>"
        PC->>N: "reboot" -> applique au boot (ota_boot_check)
    else signature KO
        E-->>O: 0
        O-->>PC: "ko badsig" (aucune ÃƒÆ’Ã‚Â©criture, slot B intact)
    end
```

## 17. Nettoyage Phase 1 (2026-12-07 16:34)

Objectif : ne garder dans `Astra-Rover/` que ce qui sert la **Phase 1** de `ROADMAP.md`
(fondations & fiabilitÃƒÆ’Ã‚Â© : connexion fiable, sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© token/batterie, bug N1).

- **Backup complÃƒÆ’Ã‚Â¨te avant toute action** : `C:\ALL\Cours\AERO 2\Rover\Documents Mistral\Astra-Rover_backup_phase1_20261207_1634\`
  (robocopy /E, exclusions : `__pycache__`, `build*`, `.gradle`, `*.pyc` ; **186 fichiers source = 186 fichiers backup**, `reste/` inclus, `cp/` est un dossier frÃƒÆ’Ã‚Â¨re hors `Astra-Rover/` donc inchangÃƒÆ’Ã‚Â©).
- **DÃƒÆ’Ã‚Â©placÃƒÆ’Ã‚Â©s vers `Astra-Rover/_hors_phase1/`** (rien n'a ÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© supprimÃƒÆ’Ã‚Â©) :
  - `_hors_phase1/android/` (app Android Ãƒâ€šÃ‚Â« tÃƒÆ’Ã‚Âªte de robot Ãƒâ€šÃ‚Â» ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Phase 2, objectif #8)
  - `_hors_phase1/github/webapp/` (GitHub Pages ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Phase 2, tÃƒÆ’Ã‚Â¢che 2.3)
  - `_hors_phase1/infra/frp/` (relais VPS plan B ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Phase 1 utilise Tailscale)
- **ConservÃƒÆ’Ã‚Â©s dans `Astra-Rover/`** : `GUIDE.md`, `ROADMAP.md`, `app/` (rover_app.py + UI + client_pc.py + rover_conn.py + json ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â vidÃƒÆ’Ã‚Â©o `MjpegReader`/`PushReader` gardÃƒÆ’Ã‚Â©e car dans l'app de base), `github/firmware_c/` (cÃƒâ€¦Ã¢â‚¬Å“ur firmware C), `github/tools/`, `github/client_pc.py`, `github/client_ble.py`, `github/ota_flash.py`, `infra/tailscale/`, `infra/pc/`, `reste/` (secrets, intact), `_hors_phase1/`.
- **VÃƒÆ’Ã‚Â©rifications** : `py_compile` OK sur `app/rover_app.py`, `app/client_pc.py`, `app/rover_conn.py`.
  Build C du firmware (copie temporaire de `github/firmware_c`, toolchain `C:\tools` + `C:\pico-sdk`) : **OK** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â 284/284, `text 493600 data 0 bss 138404`, `rover_fw.uf2` 1929 blocs VALIDE.
- **Restaurer** : copier le contenu de la backup (ou de `_hors_phase1/`) back ÃƒÆ’Ã‚Â  sa place d'origine, ex. :
  `Copy-Item 'ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦\Astra-Rover_backup_phase1_20261207_1634\*' 'ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦\Astra-Rover\' -Recurse -Force`
  ou pour un seul dossier : `Move-Item 'ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦\Astra-Rover\_hors_phase1\android' 'ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦\Astra-Rover\android'`

---

*Fin du guide. Toute la doc du projet est dans ce fichier ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â les anciens README/rapports ont ÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© supprimÃƒÆ’Ã‚Â©s.*
>>>>>>> Stashed changes
