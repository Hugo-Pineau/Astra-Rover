# firmware_c — firmware du rover en C (pico-sdk 2.1.1, Pico W)

Base du rover Astra, **version integration2** (fusion des 8 chantiers `_work/p-*`
voir `../RAPPORT_INTEGRATION.md`, puis des 3 chantiers de la vague 2
`_work/q-lowpower` + `_work/q-otasign` + `_work/q-tls`, voir `../RAPPORT_INTEGRATION2.md`).

## Architecture

- **core1** : boucle moteurs à 100 Hz (I2C0 driver Yahboom 0x26) — rampe, dead-man 3 s,
  anti-patinage (encodeurs, selon `cfg.anti_patinage`), park **EN RAM** pendant TOUTE
  écriture flash (OTA / config / black box / macros)
- **core0** : WiFi STA WPA2 (scan + join BSSID, PM off, reconnexion auto), fallback AP
  `RoverAP` (mdp `***REMOVED***`), BOOTSEL maintenu au boot → AP forcé (mode config) ;
  **serveur TCP port 4242** + **canal BLE NUS** + **console USB CDC locale** (mêmes commandes),
  mini **HTTP port 8080**, **mDNS** `astra-rover.local` ; watchdog 8 s
- **Sécurité** : arrêt moteurs à la perte du client (FIN/RST/inactivité 60 s) + *dead man
  switch* 3 s ; auth obligatoire sur TCP **et** TLS **et** BLE (lockout anti-bruteforce
  5 échecs/60 s **partagé** entre canaux, rate-limit 20 cmd/s **par canal** distant) ;
  pas d'auth sur la console USB (confiance physique) ; BOOTSEL
  appuyé > 2 s → arrêt d'urgence ; clamp moteurs ±3600 ; anti-collision ultrason
  (`err obstacle` sur `move`/`mot`/`go`)

## Canaux de commande (même protocole texte, lignes `\n`)

| Canal | Comment | Auth |
|---|---|---|
| TCP 4242 | `client_pc.py --host … --token …` | oui (`auth <token>`, 1re ligne) |
| **TLS 4243** (option `ROVER_TLS=ON`) | `client_pc.py --tls [--cacert …]` | oui (idem 4242 ; cert auto-signé embarqué) |
| BLE NUS `6E400001-…` annonce `AstraRover` | `client_ble.py` (bleak) | oui |
| Console USB CDC (COMx) | terminal série | non (physique) |
| HTTP 8080 | navigateur, `?token=` sur chaque requête | oui (`?token=`, 403 sinon) |

mDNS : `astra-rover.local`, service `_rover._tcp` port 4242.

**Canal TLS 4243 (optionnel, `ROVER_TLS=ON`, OFF par défaut)** : altcp_tls + mbedTLS
2.28 (`src/tls.c`), **à côté** de 4242 plain (jamais de remplacement : compat OTA frp
+ appli). Même protocole texte + `auth <token>` 1re ligne, même parser (`SRC_TLS`) : le
rate-limit (20 cmd/s) et le lockout anti-bruteforce (5 échecs/60 s) sont **partagés**
TCP/TLS/BLE. TLS 1.2, suite ECDHE-ECDSA-AES128-GCM-SHA256, certificat + clé privée
auto-signés embarqués en DER (`src/tls_cert.h`, générés par `tools/gen_cert.py`,
CN=astra-rover, 10 ans ; PEM pour le client : `tools/astra-rover-cert.pem`). Handshake
NO_SYS=1 piloté par les callbacks recv + `cyw43_arch_poll()` (même pattern que lwIP).
⚠️ Taille : +~59 Ko de flash → **ne tient dans SLOT_B_MAX (0x7F000) qu'avec
`ROVER_BLE=OFF`** : build livrable TLS = `-DROVER_TLS=ON -DROVER_BLE=OFF`
(voir matrice dans `../RAPPORT_TLS.md` et `../RAPPORT_INTEGRATION2.md`). Client :
`client_pc.py --tls` (port 4243) avec `--cacert tools/astra-rover-cert.pem`
(vérification) ou sans (verification off + warning, cert auto-signé).

## Protocole (TCP / TLS / BLE / USB)

| Envoi | Réponse |
|---|---|
| `auth <token>` | `ok auth` (5 échecs → `err lockout <s>` 60 s ; puis drop) |
| `help` | liste des commandes |
| `ping` | `pong` |
| `stop` | consigne 0 + canaux I2C à 0 immédiat (+ abandon `go`/`turn`) |
| `speed [min..max]` | `speed <p>` (clamp = `cfg.speed_min..cfg.speed_max`) |
| `move vx vy w` | consigne mecanum [-100..100] (`err obstacle` / `err lockout`) |
| `mot m1 m2 m3 m4` | canaux directs [-3600..3600] → `mot ok` (`err obstacle`/`err lockout`) |
| `telemetry 1\|0` | flux `tl <t_us> c0..c3 ax ay az gx gy gz seq vbat temp` / 50 ms (TCP+BLE) |
| `imu` | `imu ax ay az temp gx gy gz` (`imu None` si KO) |
| `dist` | `dist <cm>` (ultrason SRF05, `None` si timeout) |
| `scan` / `scan_start` / `scan_stop` | `scan_begin`, 19× `pt <angle> <cm\|None>`, `scan_end` |
| `pinscan` | `pinscan: T<trig>E<echo> <cm> ...` |
| `i2csc` | `i2csc: 0:26 1:68 ...` |
| `i2cr <adr_hex> <reg> [len]` | `i2cr <adr> <reg>: <octets>` |
| `bat` | `bat <V>` / `bat None` |
| `bias` | calibration biais IMU ~10 s → `bias ...` |
| `diag` | `diag wd=… ota_code=… magic=… len=… crc=… slotB_crc=… match=…` |
| `status` | `status uptime_s=… wifi=sta\|ap ssid=… ip=… bat=… temp_c=… tilt=0\|1 lockout=0\|1 ota=… vbus=0\|1 pm=off\|min\|perf[\|(auto)]` |
| `odo` / `odo reset` | `odo <c0> <c1> <c2> <c3> <dist_m>` / `odo reset ok` |
| `go <m>` | avance/recule de m m → `go_end <m>` (`err obstacle` si < 25 cm devant) |
| `turn <deg>` | rotation sur place → `turn_end <deg>` |
| `stall` | `stall <n>` (`warn stall` envoyé en direct à la détection) |
| `time` | `time <ts_ms> synced=0\|1 iso=<YYYY-MM-DDTHH:MM:SSZ\|uptime+Ns>` |
| `log start\|stop\|status\|dump\|erase` | `log on` / `log off recs=<n>` / `log status …` / N× `log <ts> …` + `log_end` / `log erased sectors=15` |
| `rec <nom>` / `rec stop` | `ok rec <nom>` / `ok rec_stop n=<n>` (enregistre mot/move/speed/stop) |
| `play <nom>` | `ok play <nom> n=<n>` … `play_end <nom>` |
| `macro list\|del <nom>\|save\|load\|erase` | `macro <nom> n=<n>` … + `macro_end` / `ok macro_*` |
| `settoken <t>` | `ok settoken` (token RAM + flash) |
| `wifi list\|add <ssid> <pass>\|del <ssid>` | `wifi <i> <ssid>` … `ok wifi_list` / `ok wifi_add` / `ok wifi_del` |
| `set <cle> <v>` | `speed_min\|speed_max\|bat_warn_v\|bat_crit_v\|tilt_threshold_g\|anti_patinage\|powersave (0\|1\|2)\|powersave_auto (0\|1)\|ota_allow_unsigned (0\|1)` → `ok set <cle> <v>` (persisté) |
| `get [cle]` | `cfg <cle> <v>` … + `ok get` |
| `powersave [off\|min\|perf]` | `powersave <mode>` — PM CYW43, persisté (voir §Basse conso) |
| `sleep [s]` | `sleep <s>` (1..3600) puis sleep logiciel → `wake` au réveil (voir §Basse conso) |
| `conf save\|reset` | `ok conf_save` / `ok conf_reset` (flash / usine) |
| `reboot` | `bye` + reboot |
| `bootloader` | `bootloader` + reset BOOTSEL (flash USB) |
| `flash <len>` | OTA : `ready`, `<len>` octets binaires, `ok <crc>` ; `reboot` applique. Si une clé Ed25519 est embarquée (`OTA_ED25519_PUB`) et `ota_allow_unsigned=0` → `err need_sign` |
| `flashs <len> <sig_hex 128 car>` | **OTA signée** (q-otasign) : `ready`, `<len>` octets (pass 1 : hashés SHA-512 SEULEMENT, **aucune écriture flash**), puis `ok_sig` (→ erase slot B, `ready`, le client **renvoie** `<len>` octets, `ok <crc>`) ou `ko badsig` (**aucune écriture flash, slot B inchangé**). `len` invalide → `ko too_big` ; sig invalide → `err bad_args` ; pas de clé embarquée → `err no_key` |

### OTA signée Ed25519 (chantier q-otasign)

- Clé publique 32 o embarquée dans `config.h` (`OTA_ED25519_PUB`, 64 car. hex ; vide = désactivé,
  `flash` CRC seul redevient disponible). Clé privée côté PC uniquement (`tools/sign_ota.py`).
- `sig = Ed25519_sign(sk, SHA-512(image))` ; le firmware vérifie `ed25519_verify(pub, SHA-512(image), sig)`
  (`src/ed25519.c`, C11 pur, ~6 Ko flash) **avant toute erase/écriture du slot B** : pass 1 hash-only,
  vérification dans la boucle principale (jamais en callback lwIP), puis flow OTA normal (park core1,
  erase secteur par secteur, pass 2, meta, `ok <crc>`).
- `set ota_allow_unsigned 0|1` (persisté, défaut 0, `CFG_VERSION=2`) : autorise `flash` non signé même avec clé définie.
- Outils PC (Python 3.12 **stdlib uniquement**, Ed25519 en pur Python RFC 8032 dans `tools/ed25519_pure.py`) :
  `py -3.12 tools/sign_ota.py rover_fw.bin --key-file tools/ota_dev_key.txt` (affiche la sig hex),
  `py -3.12 ota_flash.py <ip> rover_fw.bin --sign-key-file tools/ota_dev_key.txt` (flash signée, 2 passes).

En fond (boucle principale) : `warn bat_low <V>`, `warn bat_crit <V>`, `warn tilt`,
`warn stall` ; tant que `lockout=1`, `move`/`mot` répondent `err lockout`.

## HTTP (port 8080, `?token=` obligatoire, 403 sinon)

`GET /` (page de pilotage) · `GET /move?vx=&vy=&w=` · `GET /stop` ·
`GET /speed?p=` · `GET /status.json` (`{"ok","bat","imu","ip","ssid","mode","uptime_s","fw"}`) ·
`GET /help`. Réponse toujours `Connection: close`.

## Alertes & surveillance

- Batterie (reg 0x08) toutes les 5 s : `< cfg.bat_warn_v` → `warn bat_low <V>` + LED lent ;
  `< cfg.bat_crit_v` → `warn bat_crit <V>` + stop moteurs + `lockout` + LED rapide.
  Hystérésis : relâchement crit ≥ 6,8 V / warn ≥ 7,0 V (config.h).
- Tilt IMU toutes les 200 ms : `|ax|` ou `|ay|` > `cfg.tilt_threshold_g` (0,5 g ≈ 30°) > 1 s
  → stop + `warn tilt` + `lockout` + LED rapide.
- `status` reflète `tilt` et `lockout`.

## Horloge, black box, macros

- **RTC + SNTP** : `sntp_init()` après WiFi up (re-sync 5 min) ; le RTC est calé via le hook
  `SNTP_SET_SYSTEM_TIME_US` qui ne pose qu'un flag — `rtc_set_datetime()` (busy-wait) est
  différé dans la boucle principale (`clock_poll`). Sans WiFi, `time` retombe sur l'uptime.
- **Black box flash** (ring 0x1E0000..0x1EEFFF = 15 secteurs × 4 Ko) : 64 o toutes les 100 ms
  (ts, c0..c3, enc, imu, vbat, temp) ; écriture par pages 256 o, erase du secteur suivant
  quand plein ; core1 parké en RAM + watchdog nourri pendant erase/program, gel pendant l'OTA.
- **Macros** (RAM : 4 × 256 commandes ; persistance flash optionnelle secteur 0x1EF000,
  auto-load au boot) : `rec`/`play`/`macro …` (voir table ci-dessus).

## Basse conso / power-save (chantier q-lowpower — tout est OPT-IN)

> ⚠️ **CALIBRAGE.md 5c** : les power-save du CYW43 ont provoqué des **freezes WiFi connus**
> sur ce rover (fix historique : `PM_NONE`). Tout ci-dessous est donc **opt-in** : le défaut
> reste `powersave off` = `CYW43_NONE_PM` = comportement identique à avant.

- **Détection alimentation** : `vbus=0|1` dans `status`. Sur Pico W, GP24 appartient au CYW43
  (pas au pad VBUS du Pico nu) : VBUS se lit sur une GPIO **du CYW43**
  (`cyw43_gpio_get(CYW43_WL_GPIO_VBUS_PIN=2)`, voir `boards/pico_w.h`). 1 = USB (VBUS présent),
  0 = batterie. Si le driver CYW43 est down, la dernière valeur connue est rapportée.
- **`powersave <off|min|perf>`** → réponse `powersave <mode>`, persisté en flash (cfg, secteur
  0x1F0000, `CFG_VERSION=2`) :
  - `off` = `CYW43_NONE_PM` (défaut, aucun PM — sécurité 5c)
  - `min` = `CYW43_AGGRESSIVE_PM` (PM1, conso mini, débit réduit)
  - `perf` = `CYW43_PERFORMANCE_PM` (PM2 = `CYW43_DEFAULT_PM` du chip, sauve quand idle)
  - SDK 2.1.1 : `CYW43_NO_PM`/`CYW43_MIN_PM` n'existent pas ; les constantes réelles sont
    `CYW43_NONE_PM`/`CYW43_AGGRESSIVE_PM`/`CYW43_PERFORMANCE_PM` (`lib/cyw43-driver/src/cyw43.h`).
  - Le PM est appliqué par `power_poll()` dans la boucle principale (1 Hz) — **jamais d'ioctl
    SDIO (`cyw43_wifi_pm`) dans un callback lwIP** ; il est ré-assert 1×/s (répare un hard
    recover WiFi qui retombe à NONE_PM).
- **Mode auto** : `set powersave_auto 1` (défaut 0, persisté). Si `vbus=0` (batterie) ET aucun
  client TCP/TLS/BLE connecté ET aucune commande depuis > 30 s (`POWERSAVE_IDLE_S`) ET consignes
  moteurs nulles ET pas de go/turn/OTA en cours → PM `perf` (affiché `pm=perf(auto)` dans
  `status`) ; dès qu'une commande arrive ou qu'un client se connecte → retour au mode cfg.
  Machine à états dans `power.c` (`ps_auto_engage`/`ps_select_mode`, fonctions pures testées
  en host), pilotée par `power_poll()` toutes les 1 s depuis `serveur_tcp()` — **jamais dans
  un callback lwIP**.
- **`sleep <s>`** (1..3600 s, opt-in, désactivé par défaut) → `sleep <s>` puis `wake` :
  **sleep logiciel** (pas de dormant XOSC). Pourquoi pas de vrai dormant : le SDK 2.1.1 n'a
  plus `sleep_goto_dormant_until_*` ; un dormant réel = `xosc_dormant()` + reconfiguration
  manuelle des horloges + `watchdog_disable()` + **power-cycle du CYW43 (WL_REG_ON)** —
  or le power-cycle/PM du CYW43 est justement la source des freezes connus (5c, et B7/B9
  du RAPPORT_BUGS), et un dormant non testé sur matériel risquerait un rover injoignable.
  Le sleep logiciel fait : moteurs stop + **core1 parké EN RAM** (aucun mouvement possible,
  même si une commande `move` arrive pendant le sleep) + PM max (`AGGRESSIVE_PM`) + CPU
  ralenti à 48 MHz (`POWER_SLEEP_CPU_KHZ`) + LED off, avec **watchdog 8 s nourri et
  `cyw43_arch_poll()` pompé en permanence** (le réseau reste vivant). Réveil sur timer,
  commande reçue, connexion client, BOOTSEL, ou front VBUS. Au réveil : horloge 125 MHz
  restaurée, core1 réveillé, moteurs remis à 0, PM cfg ré-appliqué.
- `status` gagne `vbus=0|1` et `pm=off|min|perf|perf(auto)`.
- Tests host : `test_host/run_power_tests.py` (mocks horloge/CYW43/net/moteurs) — machine à
  états `powersave_auto` complète (vbus, clients, consignes, timers, wrap 32 bits) + sleep
  (réveils timer/commande/client/BOOTSEL/VBUS + restauration).

## Config persistée (secteur flash 0x1F0000)

`cfg_boot()` au boot (avant `wifi_init`) : magic+crc OK → valeurs flash, sinon défauts de
`config.h` (`CFG_VERSION=2` = ajout `powersave` + `powersave_auto` (q-lowpower) et
`ota_allow_unsigned` (q-otasign) ; une image v1 est **rejetée** → défauts, jamais de crash).
Modifiable à chaud par `settoken` / `wifi add|del` / `set` (dont `powersave`,
`powersave_auto`, `ota_allow_unsigned`) / `conf save|reset`
(écriture atomique : park core1 en RAM + erase + program + vérif, watchdog nourri).

## Layout flash 2 Mo (FINAL)

| Offset | Taille | Contenu |
|---|---|---|
| 0x000000 | 512 Ko | slot A = firmware actif |
| 0x080000 | 512 Ko | slot BK = backup anti-brick |
| 0x100000 | 508 Ko (`SLOT_B_MAX` 0x7F000) | slot B = nouveau firmware OTA |
| 0x1E0000..0x1EEFFF | 60 Ko | black box : ring 15 secteurs |
| 0x1EF000 | 4 Ko | macros persistées |
| 0x1F0000 | 4 Ko | config persistée (cfgstore) |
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
disparaître = flash consommé par le bootrom). **Ne jamais régénérer un .uf2 autrement**
que `make_uf2.py --from-bin` (endMagic 0x0AB16F30 obligatoire).

Tests host (gcc hôte, `-DHOST_TEST`) : `tests/` (simulateur + protocole),
`firmware_c/tests/`, `tests_host/`, `firmware_c/test_host/`.
