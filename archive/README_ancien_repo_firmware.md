# Projet Rover â€” Firmware C (Raspberry Pi Pico W, pico-sdk 2.1.1)

> La base active est dÃ©sormais le **firmware C** dans `firmware_c/` (voir
> ci-dessous). L'ancienne base MicroPython (dÃ©crite plus bas) est archivÃ©e
> dans l'historique.

## Firmware C (`firmware_c/`) â€” version intÃ©grÃ©e + vague 2 (**integration2**)

> Fusion des 3 chantiers de la vague 2 dans `_work/integration2` (voir
> `RAPPORT_INTEGRATION2.md`) :
> - **q-lowpower** â€” basse conso : dÃ©tection alimentation VBUS (`vbus=` dans
>   `status`, lu sur GPIO du CYW43 car GP24 est pris par le WiFi sur Pico W),
>   power-save CYW43 **opt-in** (`powersave off|min|perf`, `set powersave_auto 0|1`,
>   dÃ©faut = off/NONE_PM Ã  cause des freezes connus CALIBRAGE 5c), `sleep <s>` en
>   **sleep logiciel** (PM max + CPU 48 MHz + core1 parkÃ© RAM, watchdog nourri,
>   rÃ©veil timer/commande/client/BOOTSEL/VBUS). CFG_VERSION 1â†’2 (`powersave`,
>   `powersave_auto` persistÃ©s). DÃ©tail : `firmware_c/README.md`, `firmware_c/src/power.c`.
> - **q-otasign** â€” OTA signÃ©e Ed25519 : `flashs <len> <sig_hex>` (pass 1 = hash
>   SHA-512 seul, **aucune Ã©criture flash** avant vÃ©rification), `flash` brut â†’
>   `err need_sign` si clÃ© embarquÃ©e et `ota_allow_unsigned=0` (persistÃ©, CFG_VERSION 2).
>   ClÃ© publique `OTA_ED25519_PUB` (config.h), outils PC `tools/sign_ota.py` +
>   `ota_flash.py --sign-key-file`. Layout flash OTA inchangÃ©.
> - **q-tls** â€” canal chiffrÃ© optionnel **port 4243** (`-DROVER_TLS=ON`, OFF par
>   dÃ©faut) : altcp_tls + mbedTLS, mÃªme protocole + auth que 4242, cert auto-signÃ©
>   embarquÃ© (`tls_cert.h`), client `client_pc.py --tls [--cacert â€¦]`. 4áµ‰ source
>   `SRC_TLS`, rate-limit/lockout partagÃ©s sur tous les canaux distants.
>   Build livrable avec TLS : `-DROVER_TLS=ON -DROVER_BLE=OFF` (taille < SLOT_B_MAX).
>   Voir `RAPPORT_TLS.md`.

Firmware principal (voir `firmware_c/README.md` pour le protocole complet) :
WiFi STA (fallback AP `RoverAP`/`***REMOVED***`), **serveur TCP brut lwIP port 4242**
+ **TLS 4243 optionnel** + **BLE NUS** + **console USB CDC** (mÃªmes commandes texte,
auth sur TCP/TLS/BLE),
**mini HTTP port 8080** (`?token=`), **mDNS** `astra-rover.local`, odomÃ©trie
encodeurs (`go`/`turn`/`odo`), alertes batterie/tilt (`status`), black box flash +
macros + RTC/SNTP, config persistÃ©e flash (token/WiFi/seuils/powersave/ota_allow_unsigned),
dual-core (core1 = boucle moteurs 100 Hz, park RAM pendant les Ã©critures flash),
watchdog 8 s, dead-man 3 s, anti-collision ultrason, client inactif 60 s â†’ stop.

- `client_pc.py` â€” client TCP (`--cmd`, `--script`, `--plot`, `--csv`, `--duration`)
  + **`--tls`** : canal chiffrÃ© port 4243 (option `ROVER_TLS=ON` du firmware,
  altcp_tls + mbedTLS) avec `--cacert firmware_c/tools/astra-rover-cert.pem`
  (vÃ©rification) ou sans (cert auto-signÃ©, warning MITM)
- `client_ble.py` â€” client BLE de secours (bleak)
- `ota_flash.py` â€” OTA : `flash <len>` (CRC) ou **`--sign`/`--sign-key-file`**
  (`flashs <len> <sig>`, 2 passes, vÃ©rif Ed25519 avant toute Ã©criture du slot B)
- `tools/` â€” `sign_ota.py` + `ed25519_pure.py` (Ed25519 RFC 8032 pur, stdlib),
  `gen_consts.py`, `gen_cert.py`, `ota_dev_key.txt` (clÃ© de DEV â€” Ã  remplacer en prod)
- `RAPPORT_TLS.md` â€” chantier q-tls : option CMake `ROVER_TLS` (OFF par dÃ©faut),
  port 4243 en TLS Ã  cÃ´tÃ© du 4242 plain, cert/clÃ© auto-signÃ©s embarquÃ©s
  (`firmware_c/src/tls_cert.h`, gÃ©nÃ©rÃ©s par `firmware_c/tools/gen_cert.py`),
  matrice de builds + tailles mesurÃ©es + recommandation de dÃ©ploiement
  (TLS au niveau du relais VPS vs TLS embarquÃ© `-DROVER_TLS=ON -DROVER_BLE=OFF`)
- `make_uf2.py` â€” gÃ©nÃ©rateur/validateur UF2 **avec endMagic 0x0AB16F30**
  (`--from-bin`, `--check`, `--fix`). Toujours l'utiliser, ne jamais rÃ©gÃ©nÃ©rer
  un .uf2 autrement (l'absence d'endMagic = bootrom qui rejette tout
  silencieusement).
- `build/` â€” build Ninja + `rover_fw.uf2` prÃªt Ã  flasher.
- `diag/` â€” **outil de diagnostic du bring-up CYW43** (`diag.c` + CMakeLists) :
  watchdog armÃ© avant tout, stades stockÃ©s en `scratch[0]`, heartbeat 1 s,
  isole `cyw43_arch_init()` vs `enable_ap_mode()`. Voir `diag/README.md`.

### Build + flash rapide

```powershell
# build (toolchain portable C:\tools, voir C:\Users\hugop\AppData\Local\Temp\build3.ps1)
# puis flash : BOOTSEL + replug -> copier build\rover_fw.uf2 sur RPI-RP2 (D:\)
# le fichier doit DISPARaitRE du lecteur = flash consommÃ© par le bootrom
```

### Matrice de builds (integration2, voir RAPPORT_INTEGRATION2.md)

```powershell
cd _work\integration2\firmware_c
# A) dÃ©faut            : BLE ON,  TLS OFF -> build OTA de rÃ©fÃ©rence (< SLOT_B_MAX 520192 o)
cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=C:/pico-sdk/cmake/preload/toolchains/pico_arm_cortex_m0plus_gcc.cmake -DPICO_BOARD=pico_w -DCMAKE_C_COMPILER=C:/tools/armgcc/bin/arm-none-eabi-gcc.exe -DCMAKE_MAKE_PROGRAM=C:/tools/ninja/ninja.exe
# B) -DROVER_BLE=OFF   (build-noble)      C) -DROVER_TLS=ON -DROVER_BLE=OFF (build-tls-noble)
# D) -DROVER_TLS=ON -DROVER_BLE=ON (build-tls) : compile, mais > SLOT_B_MAX -> NON dÃ©ployable par OTA
cmake --build build
python make_uf2.py --from-bin build/rover_fw.bin + --check
```

---

# Ancienne base MicroPython (archive)

# Ancienne base MicroPython (archive)

Projet IPSA Lyon. Base de code MicroPython pour le rover : pilotage des 4
moteurs via la carte STM32/IPSA (I2C) et l'Ã©tage L298N, cinÃ©matique Mecanum,
tÃ©lÃ©mÃ©trie ultrason SRF05, servomoteur SG90 et centrale inertielle (IMU).

## Architecture matÃ©rielle

```
Pico W (MicroPython)  --I2C0 (GP0=SDA, GP1=SCL)-->  Carte STM32/IPSA
Carte STM32/IPSA      --PWM IN1..IN4, ENA/ENB-->    L298N (puissance)
L298N                 --4 ponts en H-->            4 moteurs TT + encodeurs
```

Autres pÃ©riphÃ©riques :

| Composant | RÃ´le | Broches |
|---|---|---|
| Capteur ultrason SRF05 | dÃ©tection d'obstacles | Trig GP16, Echo GP17 |
| Servomoteur SG90 | orientation du capteur | GP22 |
| IMU (centrale inertielle) | attitude (semestre 2) | bus I2C0 partagÃ© |
| RÃ©gulateur 78M05 | 5 V embarquÃ© | sur la carte |

## CÃ¢blage de rÃ©fÃ©rence

SDA = GP0, SCL = GP1 (driver MCC + IMU), servo = GP22, ultrason = GP16/GP17,
alimentation sur VSYS / 3V3 / GND. Voir le schÃ©ma de cÃ¢blage et les photos du
rover montÃ© (carte support IPSA/LS2A, L298N, rÃ©gulateur 78M05).

## DÃ©marrage

1. Installer MicroPython sur la Pico W (firmware UF2, puis Thonny).
2. Copier `main.py` Ã  la racine de la Pico W (il s'exÃ©cute au dÃ©marrage).
3. PremiÃ¨re mise sous tension : lire la console (115200 bauds).
   - le scan I2C affiche les adresses prÃ©sentes sur le bus ;
   - l'auto-test vÃ©rifie IMU, servo, capteur, puis 2 s d'avancement lent ;
   - la boucle d'Ã©vitement d'obstacles dÃ©marre ensuite.

## Structure du code

- Configuration : toutes les broches et adresses en tÃªte de fichier.
- `PiloteMCC` : trame I2C des 4 consignes vers la carte STM32.
- `Moteur` : poignÃ©e d'une roue (sens, inversion, zone morte).
- `Encodeur` : comptage par interruption, conversion en distance.
- `Rover` : cinÃ©matique Mecanum (avancer, translater, tourner sur place).
- `CapteurSRF05` : mesure avec timeout anti-blocage.
- `ServoSG90` : PWM 50 Hz, angles sÃ©curisÃ©s.
- `IMU` : dÃ©tection sur le bus, prÃªte pour le semestre 2.

## Ã€ confirmer en sÃ©ance

1. Adresse I2C rÃ©elle de la carte STM32 (`ADRESSE_DRIVER`, hypothÃ¨se 0x08) :
   le scan au dÃ©marrage la donne.
2. Format de trame du firmware STM32 (`PiloteMCC.envoyer`, seul endroit Ã 
   modifier si la doc IPSA diffÃ¨re).
3. Broches des encodeurs (`BROCHES_ENCODEURS`, absentes du schÃ©ma).
4. Sens de montage des roues (`inversion` par moteur).


---

## âš ï¸ DÃ©pÃ´t PRIVÃ‰ â€” ne jamais rendre public

Ce dÃ©pÃ´t contient la source complÃ¨te du firmware Rover Astra (Pico W, build 1415).
**Les secrets ont Ã©tÃ© remplacÃ©s par `***REMOVED***`** (mots de passe WiFi, token,
clÃ© de signature OTA exclue). Pour build localement : remettre les vrais secrets
depuis le backup privÃ© (`C:\temp\backup-int2-...`), jamais dans git.

Build : `firmware_c\build.ps1` (cmake + ninja + armgcc, SDK C:/pico-sdk).
