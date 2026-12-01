# Projet Rover — Firmware C (Raspberry Pi Pico W, pico-sdk 2.1.1)

> La base active est désormais le **firmware C** dans `firmware_c/` (voir
> ci-dessous). L'ancienne base MicroPython (décrite plus bas) est archivée
> dans l'historique.

## Firmware C (`firmware_c/`) — version intégrée + vague 2 (**integration2**)

> Fusion des 3 chantiers de la vague 2 dans `_work/integration2` (voir
> `RAPPORT_INTEGRATION2.md`) :
> - **q-lowpower** — basse conso : détection alimentation VBUS (`vbus=` dans
>   `status`, lu sur GPIO du CYW43 car GP24 est pris par le WiFi sur Pico W),
>   power-save CYW43 **opt-in** (`powersave off|min|perf`, `set powersave_auto 0|1`,
>   défaut = off/NONE_PM à cause des freezes connus CALIBRAGE 5c), `sleep <s>` en
>   **sleep logiciel** (PM max + CPU 48 MHz + core1 parké RAM, watchdog nourri,
>   réveil timer/commande/client/BOOTSEL/VBUS). CFG_VERSION 1→2 (`powersave`,
>   `powersave_auto` persistés). Détail : `firmware_c/README.md`, `firmware_c/src/power.c`.
> - **q-otasign** — OTA signée Ed25519 : `flashs <len> <sig_hex>` (pass 1 = hash
>   SHA-512 seul, **aucune écriture flash** avant vérification), `flash` brut →
>   `err need_sign` si clé embarquée et `ota_allow_unsigned=0` (persisté, CFG_VERSION 2).
>   Clé publique `OTA_ED25519_PUB` (config.h), outils PC `tools/sign_ota.py` +
>   `ota_flash.py --sign-key-file`. Layout flash OTA inchangé.
> - **q-tls** — canal chiffré optionnel **port 4243** (`-DROVER_TLS=ON`, OFF par
>   défaut) : altcp_tls + mbedTLS, même protocole + auth que 4242, cert auto-signé
>   embarqué (`tls_cert.h`), client `client_pc.py --tls [--cacert …]`. 4ᵉ source
>   `SRC_TLS`, rate-limit/lockout partagés sur tous les canaux distants.
>   Build livrable avec TLS : `-DROVER_TLS=ON -DROVER_BLE=OFF` (taille < SLOT_B_MAX).
>   Voir `RAPPORT_TLS.md`.

Firmware principal (voir `firmware_c/README.md` pour le protocole complet) :
WiFi STA (fallback AP `RoverAP`/`***REMOVED***`), **serveur TCP brut lwIP port 4242**
+ **TLS 4243 optionnel** + **BLE NUS** + **console USB CDC** (mêmes commandes texte,
auth sur TCP/TLS/BLE),
**mini HTTP port 8080** (`?token=`), **mDNS** `astra-rover.local`, odométrie
encodeurs (`go`/`turn`/`odo`), alertes batterie/tilt (`status`), black box flash +
macros + RTC/SNTP, config persistée flash (token/WiFi/seuils/powersave/ota_allow_unsigned),
dual-core (core1 = boucle moteurs 100 Hz, park RAM pendant les écritures flash),
watchdog 8 s, dead-man 3 s, anti-collision ultrason, client inactif 60 s → stop.

- `client_pc.py` — client TCP (`--cmd`, `--script`, `--plot`, `--csv`, `--duration`)
  + **`--tls`** : canal chiffré port 4243 (option `ROVER_TLS=ON` du firmware,
  altcp_tls + mbedTLS) avec `--cacert firmware_c/tools/astra-rover-cert.pem`
  (vérification) ou sans (cert auto-signé, warning MITM)
- `client_ble.py` — client BLE de secours (bleak)
- `ota_flash.py` — OTA : `flash <len>` (CRC) ou **`--sign`/`--sign-key-file`**
  (`flashs <len> <sig>`, 2 passes, vérif Ed25519 avant toute écriture du slot B)
- `tools/` — `sign_ota.py` + `ed25519_pure.py` (Ed25519 RFC 8032 pur, stdlib),
  `gen_consts.py`, `gen_cert.py`, `ota_dev_key.txt` (clé de DEV — à remplacer en prod)
- `RAPPORT_TLS.md` — chantier q-tls : option CMake `ROVER_TLS` (OFF par défaut),
  port 4243 en TLS à côté du 4242 plain, cert/clé auto-signés embarqués
  (`firmware_c/src/tls_cert.h`, générés par `firmware_c/tools/gen_cert.py`),
  matrice de builds + tailles mesurées + recommandation de déploiement
  (TLS au niveau du relais VPS vs TLS embarqué `-DROVER_TLS=ON -DROVER_BLE=OFF`)
- `make_uf2.py` — générateur/validateur UF2 **avec endMagic 0x0AB16F30**
  (`--from-bin`, `--check`, `--fix`). Toujours l'utiliser, ne jamais régénérer
  un .uf2 autrement (l'absence d'endMagic = bootrom qui rejette tout
  silencieusement).
- `build/` — build Ninja + `rover_fw.uf2` prêt à flasher.
- `diag/` — **outil de diagnostic du bring-up CYW43** (`diag.c` + CMakeLists) :
  watchdog armé avant tout, stades stockés en `scratch[0]`, heartbeat 1 s,
  isole `cyw43_arch_init()` vs `enable_ap_mode()`. Voir `diag/README.md`.

### Build + flash rapide

```powershell
# build (toolchain portable C:\tools, voir C:\Users\hugop\AppData\Local\Temp\build3.ps1)
# puis flash : BOOTSEL + replug -> copier build\rover_fw.uf2 sur RPI-RP2 (D:\)
# le fichier doit DISPARaitRE du lecteur = flash consommé par le bootrom
```

### Matrice de builds (integration2, voir RAPPORT_INTEGRATION2.md)

```powershell
cd _work\integration2\firmware_c
# A) défaut            : BLE ON,  TLS OFF -> build OTA de référence (< SLOT_B_MAX 520192 o)
cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=C:/pico-sdk/cmake/preload/toolchains/pico_arm_cortex_m0plus_gcc.cmake -DPICO_BOARD=pico_w -DCMAKE_C_COMPILER=C:/tools/armgcc/bin/arm-none-eabi-gcc.exe -DCMAKE_MAKE_PROGRAM=C:/tools/ninja/ninja.exe
# B) -DROVER_BLE=OFF   (build-noble)      C) -DROVER_TLS=ON -DROVER_BLE=OFF (build-tls-noble)
# D) -DROVER_TLS=ON -DROVER_BLE=ON (build-tls) : compile, mais > SLOT_B_MAX -> NON déployable par OTA
cmake --build build
python make_uf2.py --from-bin build/rover_fw.bin + --check
```

---

# Ancienne base MicroPython (archive)

# Ancienne base MicroPython (archive)

Projet IPSA Lyon. Base de code MicroPython pour le rover : pilotage des 4
moteurs via la carte STM32/IPSA (I2C) et l'étage L298N, cinématique Mecanum,
télémétrie ultrason SRF05, servomoteur SG90 et centrale inertielle (IMU).

## Architecture matérielle

```
Pico W (MicroPython)  --I2C0 (GP0=SDA, GP1=SCL)-->  Carte STM32/IPSA
Carte STM32/IPSA      --PWM IN1..IN4, ENA/ENB-->    L298N (puissance)
L298N                 --4 ponts en H-->            4 moteurs TT + encodeurs
```

Autres périphériques :

| Composant | Rôle | Broches |
|---|---|---|
| Capteur ultrason SRF05 | détection d'obstacles | Trig GP16, Echo GP17 |
| Servomoteur SG90 | orientation du capteur | GP22 |
| IMU (centrale inertielle) | attitude (semestre 2) | bus I2C0 partagé |
| Régulateur 78M05 | 5 V embarqué | sur la carte |

## Câblage de référence

SDA = GP0, SCL = GP1 (driver MCC + IMU), servo = GP22, ultrason = GP16/GP17,
alimentation sur VSYS / 3V3 / GND. Voir le schéma de câblage et les photos du
rover monté (carte support IPSA/LS2A, L298N, régulateur 78M05).

## Démarrage

1. Installer MicroPython sur la Pico W (firmware UF2, puis Thonny).
2. Copier `main.py` à la racine de la Pico W (il s'exécute au démarrage).
3. Première mise sous tension : lire la console (115200 bauds).
   - le scan I2C affiche les adresses présentes sur le bus ;
   - l'auto-test vérifie IMU, servo, capteur, puis 2 s d'avancement lent ;
   - la boucle d'évitement d'obstacles démarre ensuite.

## Structure du code

- Configuration : toutes les broches et adresses en tête de fichier.
- `PiloteMCC` : trame I2C des 4 consignes vers la carte STM32.
- `Moteur` : poignée d'une roue (sens, inversion, zone morte).
- `Encodeur` : comptage par interruption, conversion en distance.
- `Rover` : cinématique Mecanum (avancer, translater, tourner sur place).
- `CapteurSRF05` : mesure avec timeout anti-blocage.
- `ServoSG90` : PWM 50 Hz, angles sécurisés.
- `IMU` : détection sur le bus, prête pour le semestre 2.

## À confirmer en séance

1. Adresse I2C réelle de la carte STM32 (`ADRESSE_DRIVER`, hypothèse 0x08) :
   le scan au démarrage la donne.
2. Format de trame du firmware STM32 (`PiloteMCC.envoyer`, seul endroit à
   modifier si la doc IPSA diffère).
3. Broches des encodeurs (`BROCHES_ENCODEURS`, absentes du schéma).
4. Sens de montage des roues (`inversion` par moteur).


---

## ⚠️ Dépôt PRIVÉ — ne jamais rendre public

Ce dépôt contient la source complète du firmware Rover Astra (Pico W, build 1415).
**Les secrets ont été remplacés par `***REMOVED***`** (mots de passe WiFi, token,
clé de signature OTA exclue). Pour build localement : remettre les vrais secrets
depuis le backup privé (`C:\temp\backup-int2-...`), jamais dans git.

Build : `firmware_c\build.ps1` (cmake + ninja + armgcc, SDK C:/pico-sdk).
