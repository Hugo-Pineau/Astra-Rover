# firmware_c â€” firmware du rover en C (pico-sdk 2.1.1, Pico W)

Base du rover Astra, **version integration2** (fusion des 8 chantiers `_work/p-*`
voir `../RAPPORT_INTEGRATION.md`, puis des 3 chantiers de la vague 2
`_work/q-lowpower` + `_work/q-otasign` + `_work/q-tls`, voir `../RAPPORT_INTEGRATION2.md`).

## Architecture

- **core1** : boucle moteurs Ã  100 Hz (I2C0 driver Yahboom 0x26) â€” rampe, dead-man 3 s,
  anti-patinage (encodeurs, selon `cfg.anti_patinage`), park **EN RAM** pendant TOUTE
  Ã©criture flash (OTA / config / black box / macros)
- **core0** : WiFi STA WPA2 (scan + join BSSID, PM off, reconnexion auto), fallback AP
  `RoverAP` (mdp `***REMOVED***`), BOOTSEL maintenu au boot â†’ AP forcÃ© (mode config) ;
  **serveur TCP port 4242** + **canal BLE NUS** + **console USB CDC locale** (mÃªmes commandes),
  mini **HTTP port 8080**, **mDNS** `astra-rover.local` ; watchdog 8 s
- **SÃ©curitÃ©** : arrÃªt moteurs Ã  la perte du client (FIN/RST/inactivitÃ© 60 s) + *dead man
  switch* 3 s ; auth obligatoire sur TCP **et** TLS **et** BLE (lockout anti-bruteforce
  5 Ã©checs/60 s **partagÃ©** entre canaux, rate-limit 20 cmd/s **par canal** distant) ;
  pas d'auth sur la console USB (confiance physique) ; BOOTSEL
  appuyÃ© > 2 s â†’ arrÃªt d'urgence ; clamp moteurs Â±3600 ; anti-collision ultrason
  (`err obstacle` sur `move`/`mot`/`go`)

## Canaux de commande (mÃªme protocole texte, lignes `\n`)

| Canal | Comment | Auth |
|---|---|---|
| TCP 4242 | `client_pc.py --host â€¦ --token â€¦` | oui (`auth <token>`, 1re ligne) |
| **TLS 4243** (option `ROVER_TLS=ON`) | `client_pc.py --tls [--cacert â€¦]` | oui (idem 4242 ; cert auto-signÃ© embarquÃ©) |
| BLE NUS `6E400001-â€¦` annonce `AstraRover` | `client_ble.py` (bleak) | oui |
| Console USB CDC (COMx) | terminal sÃ©rie | non (physique) |
| HTTP 8080 | navigateur, `?token=` sur chaque requÃªte | oui (`?token=`, 403 sinon) |

mDNS : `astra-rover.local`, service `_rover._tcp` port 4242.

**Canal TLS 4243 (optionnel, `ROVER_TLS=ON`, OFF par dÃ©faut)** : altcp_tls + mbedTLS
2.28 (`src/tls.c`), **Ã  cÃ´tÃ©** de 4242 plain (jamais de remplacement : compat OTA frp
+ appli). MÃªme protocole texte + `auth <token>` 1re ligne, mÃªme parser (`SRC_TLS`) : le
rate-limit (20 cmd/s) et le lockout anti-bruteforce (5 Ã©checs/60 s) sont **partagÃ©s**
TCP/TLS/BLE. TLS 1.2, suite ECDHE-ECDSA-AES128-GCM-SHA256, certificat + clÃ© privÃ©e
auto-signÃ©s embarquÃ©s en DER (`src/tls_cert.h`, gÃ©nÃ©rÃ©s par `tools/gen_cert.py`,
CN=astra-rover, 10 ans ; PEM pour le client : `tools/astra-rover-cert.pem`). Handshake
NO_SYS=1 pilotÃ© par les callbacks recv + `cyw43_arch_poll()` (mÃªme pattern que lwIP).
âš ï¸ Taille : +~59 Ko de flash â†’ **ne tient dans SLOT_B_MAX (0x7F000) qu'avec
`ROVER_BLE=OFF`** : build livrable TLS = `-DROVER_TLS=ON -DROVER_BLE=OFF`
(voir matrice dans `../RAPPORT_TLS.md` et `../RAPPORT_INTEGRATION2.md`). Client :
`client_pc.py --tls` (port 4243) avec `--cacert tools/astra-rover-cert.pem`
(vÃ©rification) ou sans (verification off + warning, cert auto-signÃ©).

## Protocole (TCP / TLS / BLE / USB)

| Envoi | RÃ©ponse |
|---|---|
| `auth <token>` | `ok auth` (5 Ã©checs â†’ `err lockout <s>` 60 s ; puis drop) |
| `help` | liste des commandes |
| `ping` | `pong` |
| `stop` | consigne 0 + canaux I2C Ã  0 immÃ©diat (+ abandon `go`/`turn`) |
| `speed [min..max]` | `speed <p>` (clamp = `cfg.speed_min..cfg.speed_max`) |
| `move vx vy w` | consigne mecanum [-100..100] (`err obstacle` / `err lockout`) |
| `mot m1 m2 m3 m4` | canaux directs [-3600..3600] â†’ `mot ok` (`err obstacle`/`err lockout`) |
| `telemetry 1\|0` | flux `tl <t_us> c0..c3 ax ay az gx gy gz seq vbat temp` / 50 ms (TCP+BLE) |
| `imu` | `imu ax ay az temp gx gy gz` (`imu None` si KO) |
| `dist` | `dist <cm>` (ultrason SRF05, `None` si timeout) |
| `scan` / `scan_start` / `scan_stop` | `scan_begin`, 19Ã— `pt <angle> <cm\|None>`, `scan_end` |
| `pinscan` | `pinscan: T<trig>E<echo> <cm> ...` |
| `i2csc` | `i2csc: 0:26 1:68 ...` |
| `i2cr <adr_hex> <reg> [len]` | `i2cr <adr> <reg>: <octets>` |
| `bat` | `bat <V>` / `bat None` |
| `bias` | calibration biais IMU ~10 s â†’ `bias ...` |
| `diag` | `diag wd=â€¦ ota_code=â€¦ magic=â€¦ len=â€¦ crc=â€¦ slotB_crc=â€¦ match=â€¦` |
| `status` | `status uptime_s=â€¦ wifi=sta\|ap ssid=â€¦ ip=â€¦ bat=â€¦ temp_c=â€¦ tilt=0\|1 lockout=0\|1 ota=â€¦ vbus=0\|1 pm=off\|min\|perf[\|(auto)]` |
| `odo` / `odo reset` | `odo <c0> <c1> <c2> <c3> <dist_m>` / `odo reset ok` |
| `go <m>` | avance/recule de m m â†’ `go_end <m>` (`err obstacle` si < 25 cm devant) |
| `turn <deg>` | rotation sur place â†’ `turn_end <deg>` |
| `stall` | `stall <n>` (`warn stall` envoyÃ© en direct Ã  la dÃ©tection) |
| `time` | `time <ts_ms> synced=0\|1 iso=<YYYY-MM-DDTHH:MM:SSZ\|uptime+Ns>` |
| `log start\|stop\|status\|dump\|erase` | `log on` / `log off recs=<n>` / `log status â€¦` / NÃ— `log <ts> â€¦` + `log_end` / `log erased sectors=15` |
| `rec <nom>` / `rec stop` | `ok rec <nom>` / `ok rec_stop n=<n>` (enregistre mot/move/speed/stop) |
| `play <nom>` | `ok play <nom> n=<n>` â€¦ `play_end <nom>` |
| `macro list\|del <nom>\|save\|load\|erase` | `macro <nom> n=<n>` â€¦ + `macro_end` / `ok macro_*` |
| `settoken <t>` | `ok settoken` (token RAM + flash) |
| `wifi list\|add <ssid> <pass>\|del <ssid>` | `wifi <i> <ssid>` â€¦ `ok wifi_list` / `ok wifi_add` / `ok wifi_del` |
| `set <cle> <v>` | `speed_min\|speed_max\|bat_warn_v\|bat_crit_v\|tilt_threshold_g\|anti_patinage\|powersave (0\|1\|2)\|powersave_auto (0\|1)\|ota_allow_unsigned (0\|1)` â†’ `ok set <cle> <v>` (persistÃ©) |
| `get [cle]` | `cfg <cle> <v>` â€¦ + `ok get` |
| `powersave [off\|min\|perf]` | `powersave <mode>` â€” PM CYW43, persistÃ© (voir Â§Basse conso) |
| `sleep [s]` | `sleep <s>` (1..3600) puis sleep logiciel â†’ `wake` au rÃ©veil (voir Â§Basse conso) |
| `conf save\|reset` | `ok conf_save` / `ok conf_reset` (flash / usine) |
| `reboot` | `bye` + reboot |
| `bootloader` | `bootloader` + reset BOOTSEL (flash USB) |
| `flash <len>` | OTA : `ready`, `<len>` octets binaires, `ok <crc>` ; `reboot` applique. Si une clÃ© Ed25519 est embarquÃ©e (`OTA_ED25519_PUB`) et `ota_allow_unsigned=0` â†’ `err need_sign` |
| `flashs <len> <sig_hex 128 car>` | **OTA signÃ©e** (q-otasign) : `ready`, `<len>` octets (pass 1 : hashÃ©s SHA-512 SEULEMENT, **aucune Ã©criture flash**), puis `ok_sig` (â†’ erase slot B, `ready`, le client **renvoie** `<len>` octets, `ok <crc>`) ou `ko badsig` (**aucune Ã©criture flash, slot B inchangÃ©**). `len` invalide â†’ `ko too_big` ; sig invalide â†’ `err bad_args` ; pas de clÃ© embarquÃ©e â†’ `err no_key` |

### OTA signÃ©e Ed25519 (chantier q-otasign)

- ClÃ© publique 32 o embarquÃ©e dans `config.h` (`OTA_ED25519_PUB`, 64 car. hex ; vide = dÃ©sactivÃ©,
  `flash` CRC seul redevient disponible). ClÃ© privÃ©e cÃ´tÃ© PC uniquement (`tools/sign_ota.py`).
- `sig = Ed25519_sign(sk, SHA-512(image))` ; le firmware vÃ©rifie `ed25519_verify(pub, SHA-512(image), sig)`
  (`src/ed25519.c`, C11 pur, ~6 Ko flash) **avant toute erase/Ã©criture du slot B** : pass 1 hash-only,
  vÃ©rification dans la boucle principale (jamais en callback lwIP), puis flow OTA normal (park core1,
  erase secteur par secteur, pass 2, meta, `ok <crc>`).
- `set ota_allow_unsigned 0|1` (persistÃ©, dÃ©faut 0, `CFG_VERSION=2`) : autorise `flash` non signÃ© mÃªme avec clÃ© dÃ©finie.
- Outils PC (Python 3.12 **stdlib uniquement**, Ed25519 en pur Python RFC 8032 dans `tools/ed25519_pure.py`) :
  `py -3.12 tools/sign_ota.py rover_fw.bin --key-file tools/ota_dev_key.txt` (affiche la sig hex),
  `py -3.12 ota_flash.py <ip> rover_fw.bin --sign-key-file tools/ota_dev_key.txt` (flash signÃ©e, 2 passes).

En fond (boucle principale) : `warn bat_low <V>`, `warn bat_crit <V>`, `warn tilt`,
`warn stall` ; tant que `lockout=1`, `move`/`mot` rÃ©pondent `err lockout`.

## HTTP (port 8080, `?token=` obligatoire, 403 sinon)

`GET /` (page de pilotage) Â· `GET /move?vx=&vy=&w=` Â· `GET /stop` Â·
`GET /speed?p=` Â· `GET /status.json` (`{"ok","bat","imu","ip","ssid","mode","uptime_s","fw"}`) Â·
`GET /help`. RÃ©ponse toujours `Connection: close`.

## Alertes & surveillance

- Batterie (reg 0x08) toutes les 5 s : `< cfg.bat_warn_v` â†’ `warn bat_low <V>` + LED lent ;
  `< cfg.bat_crit_v` â†’ `warn bat_crit <V>` + stop moteurs + `lockout` + LED rapide.
  HystÃ©rÃ©sis : relÃ¢chement crit â‰¥ 6,8 V / warn â‰¥ 7,0 V (config.h).
- Tilt IMU toutes les 200 ms : `|ax|` ou `|ay|` > `cfg.tilt_threshold_g` (0,5 g â‰ˆ 30Â°) > 1 s
  â†’ stop + `warn tilt` + `lockout` + LED rapide.
- `status` reflÃ¨te `tilt` et `lockout`.

## Horloge, black box, macros

- **RTC + SNTP** : `sntp_init()` aprÃ¨s WiFi up (re-sync 5 min) ; le RTC est calÃ© via le hook
  `SNTP_SET_SYSTEM_TIME_US` qui ne pose qu'un flag â€” `rtc_set_datetime()` (busy-wait) est
  diffÃ©rÃ© dans la boucle principale (`clock_poll`). Sans WiFi, `time` retombe sur l'uptime.
- **Black box flash** (ring 0x1E0000..0x1EEFFF = 15 secteurs Ã— 4 Ko) : 64 o toutes les 100 ms
  (ts, c0..c3, enc, imu, vbat, temp) ; Ã©criture par pages 256 o, erase du secteur suivant
  quand plein ; core1 parkÃ© en RAM + watchdog nourri pendant erase/program, gel pendant l'OTA.
- **Macros** (RAM : 4 Ã— 256 commandes ; persistance flash optionnelle secteur 0x1EF000,
  auto-load au boot) : `rec`/`play`/`macro â€¦` (voir table ci-dessus).

## Basse conso / power-save (chantier q-lowpower â€” tout est OPT-IN)

> âš ï¸ **CALIBRAGE.md 5c** : les power-save du CYW43 ont provoquÃ© des **freezes WiFi connus**
> sur ce rover (fix historique : `PM_NONE`). Tout ci-dessous est donc **opt-in** : le dÃ©faut
> reste `powersave off` = `CYW43_NONE_PM` = comportement identique Ã  avant.

- **DÃ©tection alimentation** : `vbus=0|1` dans `status`. Sur Pico W, GP24 appartient au CYW43
  (pas au pad VBUS du Pico nu) : VBUS se lit sur une GPIO **du CYW43**
  (`cyw43_gpio_get(CYW43_WL_GPIO_VBUS_PIN=2)`, voir `boards/pico_w.h`). 1 = USB (VBUS prÃ©sent),
  0 = batterie. Si le driver CYW43 est down, la derniÃ¨re valeur connue est rapportÃ©e.
- **`powersave <off|min|perf>`** â†’ rÃ©ponse `powersave <mode>`, persistÃ© en flash (cfg, secteur
  0x1F0000, `CFG_VERSION=2`) :
  - `off` = `CYW43_NONE_PM` (dÃ©faut, aucun PM â€” sÃ©curitÃ© 5c)
  - `min` = `CYW43_AGGRESSIVE_PM` (PM1, conso mini, dÃ©bit rÃ©duit)
  - `perf` = `CYW43_PERFORMANCE_PM` (PM2 = `CYW43_DEFAULT_PM` du chip, sauve quand idle)
  - SDK 2.1.1 : `CYW43_NO_PM`/`CYW43_MIN_PM` n'existent pas ; les constantes rÃ©elles sont
    `CYW43_NONE_PM`/`CYW43_AGGRESSIVE_PM`/`CYW43_PERFORMANCE_PM` (`lib/cyw43-driver/src/cyw43.h`).
  - Le PM est appliquÃ© par `power_poll()` dans la boucle principale (1 Hz) â€” **jamais d'ioctl
    SDIO (`cyw43_wifi_pm`) dans un callback lwIP** ; il est rÃ©-assert 1Ã—/s (rÃ©pare un hard
    recover WiFi qui retombe Ã  NONE_PM).
- **Mode auto** : `set powersave_auto 1` (dÃ©faut 0, persistÃ©). Si `vbus=0` (batterie) ET aucun
  client TCP/TLS/BLE connectÃ© ET aucune commande depuis > 30 s (`POWERSAVE_IDLE_S`) ET consignes
  moteurs nulles ET pas de go/turn/OTA en cours â†’ PM `perf` (affichÃ© `pm=perf(auto)` dans
  `status`) ; dÃ¨s qu'une commande arrive ou qu'un client se connecte â†’ retour au mode cfg.
  Machine Ã  Ã©tats dans `power.c` (`ps_auto_engage`/`ps_select_mode`, fonctions pures testÃ©es
  en host), pilotÃ©e par `power_poll()` toutes les 1 s depuis `serveur_tcp()` â€” **jamais dans
  un callback lwIP**.
- **`sleep <s>`** (1..3600 s, opt-in, dÃ©sactivÃ© par dÃ©faut) â†’ `sleep <s>` puis `wake` :
  **sleep logiciel** (pas de dormant XOSC). Pourquoi pas de vrai dormant : le SDK 2.1.1 n'a
  plus `sleep_goto_dormant_until_*` ; un dormant rÃ©el = `xosc_dormant()` + reconfiguration
  manuelle des horloges + `watchdog_disable()` + **power-cycle du CYW43 (WL_REG_ON)** â€”
  or le power-cycle/PM du CYW43 est justement la source des freezes connus (5c, et B7/B9
  du RAPPORT_BUGS), et un dormant non testÃ© sur matÃ©riel risquerait un rover injoignable.
  Le sleep logiciel fait : moteurs stop + **core1 parkÃ© EN RAM** (aucun mouvement possible,
  mÃªme si une commande `move` arrive pendant le sleep) + PM max (`AGGRESSIVE_PM`) + CPU
  ralenti Ã  48 MHz (`POWER_SLEEP_CPU_KHZ`) + LED off, avec **watchdog 8 s nourri et
  `cyw43_arch_poll()` pompÃ© en permanence** (le rÃ©seau reste vivant). RÃ©veil sur timer,
  commande reÃ§ue, connexion client, BOOTSEL, ou front VBUS. Au rÃ©veil : horloge 125 MHz
  restaurÃ©e, core1 rÃ©veillÃ©, moteurs remis Ã  0, PM cfg rÃ©-appliquÃ©.
- `status` gagne `vbus=0|1` et `pm=off|min|perf|perf(auto)`.
- Tests host : `test_host/run_power_tests.py` (mocks horloge/CYW43/net/moteurs) â€” machine Ã 
  Ã©tats `powersave_auto` complÃ¨te (vbus, clients, consignes, timers, wrap 32 bits) + sleep
  (rÃ©veils timer/commande/client/BOOTSEL/VBUS + restauration).

## Config persistÃ©e (secteur flash 0x1F0000)

`cfg_boot()` au boot (avant `wifi_init`) : magic+crc OK â†’ valeurs flash, sinon dÃ©fauts de
`config.h` (`CFG_VERSION=2` = ajout `powersave` + `powersave_auto` (q-lowpower) et
`ota_allow_unsigned` (q-otasign) ; une image v1 est **rejetÃ©e** â†’ dÃ©fauts, jamais de crash).
Modifiable Ã  chaud par `settoken` / `wifi add|del` / `set` (dont `powersave`,
`powersave_auto`, `ota_allow_unsigned`) / `conf save|reset`
(Ã©criture atomique : park core1 en RAM + erase + program + vÃ©rif, watchdog nourri).

## Layout flash 2 Mo (FINAL)

| Offset | Taille | Contenu |
|---|---|---|
| 0x000000 | 512 Ko | slot A = firmware actif |
| 0x080000 | 512 Ko | slot BK = backup anti-brick |
| 0x100000 | 508 Ko (`SLOT_B_MAX` 0x7F000) | slot B = nouveau firmware OTA |
| 0x1E0000..0x1EEFFF | 60 Ko | black box : ring 15 secteurs |
| 0x1EF000 | 4 Ko | macros persistÃ©es |
| 0x1F0000 | 4 Ko | config persistÃ©e (cfgstore) |
| 0x1F1000..0x1F2FFF | 8 Ko | TLV btstack (bonding BLE, `PICO_FLASH_BANK_STORAGE_OFFSET`) |
| 0x1FE000 | 4 Ko | meta backup OTA (magic/len/crc de A) |
| 0x1FF000 | 4 Ko | meta OTA (magic/len/crc de B) |

## Brochage

| Fonction        | Broches                          |
|-----------------|----------------------------------|
| I2C0 moteurs    | SDA GP4 / SCL GP5 (adr 0x26)     |
| I2C1 IMU MPU6050| SDA GP6 / SCL GP7 (adr 0x68)     |
| SRF05 TRIG/ECHO | GP16 / GP17                      |
| Servo SG90      | GP22 (PWM 50 Hz)                 |

## Build & flash

```bat
set PICO_SDK_PATH=C:\pico-sdk
cd firmware_c
build.ps1                      :: ou : cmake -B build -G Ninja -DPICO_BOARD=pico_w ... ; cmake --build build
py make_uf2.py --from-bin build\rover_fw.bin
py make_uf2.py --check build\rover_fw.uf2
:: -DROVER_BLE=OFF au cmake = build sans BLE
:: -DROVER_TLS=ON  au cmake = canal TLS 4243 (altcp_tls+mbedTLS) ; livrable OTA
::                   uniquement avec -DROVER_BLE=OFF (sinon > SLOT_B_MAX 0x7F000)
:: -DROVER_TLS=ON -DROVER_BLE=OFF -> build-tls-noble (voir ../RAPPORT_INTEGRATION2.md)
:: matrice A-D + tailles : ../RAPPORT_INTEGRATION2.md
```

Puis BOOTSEL + copier `build/rover_fw.uf2` sur le lecteur RPI-RP2 (le fichier doit
disparaÃ®tre = flash consommÃ© par le bootrom). **Ne jamais rÃ©gÃ©nÃ©rer un .uf2 autrement**
que `make_uf2.py --from-bin` (endMagic 0x0AB16F30 obligatoire).

Tests host (gcc hÃ´te, `-DHOST_TEST`) : `tests/` (simulateur + protocole),
`firmware_c/tests/`, `tests_host/`, `firmware_c/test_host/`.
