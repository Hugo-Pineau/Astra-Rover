# Ã°Å¸Â¤â€“ Astra-Rover

Rover autonome sur **Raspberry Pi Pico W** : roues mecanum 4Ãƒâ€” (driver Yahboom Quad-MD, I2C 0x26), IMU MPU-6050, capteur ultrason SRF05 sur servo SG90, pilotage multi-canal (TCP 4242 / HTTP 8080 / BLE NUS / console USB), connexion distante via Tailscale, applications PC (tkinter) / web / Android, vidÃƒÂ©o MJPEG, OTA signÃƒÂ©e Ed25519.

## Ã°Å¸â€œÅ¡ Documentation

- [**GUIDE.md**](GUIDE.md) Ã¢â‚¬â€ documentation technique complÃƒÂ¨te (hardware, brochage, firmware build 1415+, protocole texte, applications, sÃƒÂ©curitÃƒÂ©, procÃƒÂ©dures flash/OTA)
- [**ROADMAP.md**](ROADMAP.md) Ã¢â‚¬â€ roadmap par phases (Phase 1 fondations Ã¢Å“â€¦ Ã¢â€ â€™ Phase 2 UI Ã¢â€ â€™ Phase 3 autonomie/jumeau 3D Ã¢Â­Â Ã¢â€ â€™ Phase 4 dÃƒÂ©ploiement)
- [**SCHEMA_INTERFACE.md**](SCHEMA_INTERFACE.md) + [**mockup_interface.html**](mockup_interface.html) Ã¢â‚¬â€ conception from-scratch de l'interface finale Ã‚Â« Command Deck Ã‚Â» (maquette ouvrable dans un navigateur)
- [PHASE1_RAPPORT.md](PHASE1_RAPPORT.md) / [PHASE1_4G_RAPPORT.md](PHASE1_4G_RAPPORT.md) Ã¢â‚¬â€ bilan de la Phase 1 (connexion, sÃƒÂ©curitÃƒÂ©, bug N1, tests 7/7)

## Ã°Å¸â€œÂ Arborescence

```
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ app/               Application PC (tkinter) + client CLI + profils de connexion
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ firmware_c/        Firmware C du Pico W (src/, diag/, tools/, CMakeLists, build.ps1)
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ tools/             Outils OTA : signature Ed25519, certificats, vecteurs de test
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ client_pc.py       Client CLI TCP/TLS (--cmd, --script, --plot, --csv)
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ client_ble.py      Client BLE NUS
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ ota_flash.py       OTA signÃƒÂ©e vers le rover
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ tests_robustesse/  Tests rÃƒÂ©seau (mode simulation + rÃƒÂ©el --host)
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ infra/             Connexion distante : Tailscale (gateway, termux) + watchdog PC
Ã¢â€Å“Ã¢â€â‚¬Ã¢â€â‚¬ index.html         Webapp de pilotage (GitHub Pages, servie depuis la racine)
Ã¢â€â€Ã¢â€â‚¬Ã¢â€â‚¬ .nojekyll          GitHub Pages
```

## Ã°Å¸Å¡â‚¬ DÃƒÂ©marrage rapide

```bash
# App PC (Python 3.12 + tkinter)
py app\rover_app.py

# Client CLI
py client_pc.py --host <IP-ROVER-LOCAL> --token <TOKEN> --cmd status

# Build firmware (toolchain C:\tools + C:\pico-sdk)
$env:PICO_SDK_PATH='C:\pico-sdk'
cd firmware_c && .\build.ps1 && py make_uf2.py --from-bin build\rover_fw.bin

# Tests robustesse (simulation, sans matÃƒÂ©riel)
py tests_robustesse\test_robustesse.py
```

## Ã°Å¸â€â€™ SÃƒÂ©curitÃƒÂ©

Aucun secret dans ce repo : mots de passe WiFi = `***REMOVED***`, token = placeholder `ASTRA-SET-PROD-TOKEN-HERE`. Ne **jamais** y pousser de clÃƒÂ©s (`*.pem`, `ota_dev_key.txt`), de firmwares binaires (`*.uf2`), de backups (`*.bak`) ou de `__pycache__` Ã¢â‚¬â€ voir `.gitignore`.
