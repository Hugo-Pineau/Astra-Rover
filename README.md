# ðŸ¤– Astra-Rover

<<<<<<< HEAD
Rover autonome sur **Raspberry Pi Pico W** : roues mecanum 4Ã— (driver Yahboom Quad-MD, I2C 0x26), IMU MPU-6050, capteur ultrason SRF05 sur servo SG90, pilotage multi-canal (TCP 4242 / HTTP 8080 / BLE NUS / console USB), connexion distante via Tailscale, applications PC (tkinter) / web / Android, vidÃ©o MJPEG, OTA signÃ©e Ed25519.

## ðŸ“š Documentation

- [**GUIDE.md**](GUIDE.md) â€” documentation technique complÃ¨te (hardware, brochage, firmware build 1415+, protocole texte, applications, sÃ©curitÃ©, procÃ©dures flash/OTA)
- [**ROADMAP.md**](ROADMAP.md) â€” roadmap par phases (Phase 1 fondations âœ… â†’ Phase 2 UI â†’ Phase 3 autonomie/jumeau 3D â­ â†’ Phase 4 dÃ©ploiement)
- [**SCHEMA_INTERFACE.md**](SCHEMA_INTERFACE.md) + [**mockup_interface.html**](mockup_interface.html) â€” conception from-scratch de l'interface finale Â« Command Deck Â» (maquette ouvrable dans un navigateur)
- [PHASE1_RAPPORT.md](PHASE1_RAPPORT.md) / [PHASE1_4G_RAPPORT.md](PHASE1_4G_RAPPORT.md) â€” bilan de la Phase 1 (connexion, sÃ©curitÃ©, bug N1, tests 7/7)

## ðŸ“ Arborescence

```
â”œâ”€â”€ app/               Application PC (tkinter) + client CLI + profils de connexion
â”œâ”€â”€ firmware_c/        Firmware C du Pico W (src/, diag/, tools/, CMakeLists, build.ps1)
â”œâ”€â”€ tools/             Outils OTA : signature Ed25519, certificats, vecteurs de test
â”œâ”€â”€ client_pc.py       Client CLI TCP/TLS (--cmd, --script, --plot, --csv)
â”œâ”€â”€ client_ble.py      Client BLE NUS
â”œâ”€â”€ ota_flash.py       OTA signÃ©e vers le rover
â”œâ”€â”€ tests_robustesse/  Tests rÃ©seau (mode simulation + rÃ©el --host)
â”œâ”€â”€ infra/             Connexion distante : Tailscale (gateway, termux) + watchdog PC
â”œâ”€â”€ index.html         Webapp de pilotage (GitHub Pages, servie depuis la racine)
â””â”€â”€ .nojekyll          GitHub Pages
```

## ðŸš€ DÃ©marrage rapide

```bash
# App PC (Python 3.12 + tkinter)
py app\rover_app.py

# Client CLI
py client_pc.py --host 10.194.178.52 --token <TOKEN> --cmd status

# Build firmware (toolchain C:\tools + C:\pico-sdk)
$env:PICO_SDK_PATH='C:\pico-sdk'
cd firmware_c && .\build.ps1 && py make_uf2.py --from-bin build\rover_fw.bin

# Tests robustesse (simulation, sans matÃ©riel)
py tests_robustesse\test_robustesse.py
```

## ðŸ”’ SÃ©curitÃ©

Aucun secret dans ce repo : mots de passe WiFi = `***REMOVED***`, token = placeholder `ASTRA-SET-PROD-TOKEN-HERE`. Ne **jamais** y pousser de clÃ©s (`*.pem`, `ota_dev_key.txt`), de firmwares binaires (`*.uf2`), de backups (`*.bak`) ou de `__pycache__` â€” voir `.gitignore`.
=======
Rover autonome sur Raspberry Pi Pico W : roues mecanum, IMU MPU-6050, capteur ultrason SRF05 sur servo,
pilotage multi-canal (TCP 4242 / HTTP 8080 / BLE / USB), connexion distante via Tailscale,
applications PC (tkinter) / web / Android, vidÃ©o MJPEG, OTA signÃ©e Ed25519.

## ðŸ“š Documentation
- [**GUIDE.md**](GUIDE.md) â€” documentation technique complÃ¨te (hardware, firmware build 1415, protocole, applis, sÃ©curitÃ©)
- [**ROADMAP.md**](ROADMAP.md) â€” roadmap par phases (Phase 1 fondations â†’ Phase 4 dÃ©ploiement)
- [**SCHEMA_INTERFACE.md**](SCHEMA_INTERFACE.md) + [mockup_interface.html](mockup_interface.html) â€” conception de l'interface finale
- [PHASE1_RAPPORT.md](PHASE1_RAPPORT.md) / [PHASE1_4G_RAPPORT.md](PHASE1_4G_RAPPORT.md) â€” bilan Phase 1

## ðŸ“ Arborescence
- `app/` â€” application PC (tkinter) + client CLI
- `firmware_c/` â€” firmware C du Pico W (build 1415+, voir GUIDE.md Â§6)
- `tools/` â€” outils OTA (signature Ed25519, certificats)
- `tests_robustesse/` â€” tests rÃ©seau (simulation + rÃ©el)
- `infra/` â€” connexion distante (Tailscale) et watchdog
- `index.html` â€” webapp de pilotage (GitHub Pages)

âš ï¸ Aucun secret dans ce repo (tokens/mots de passe = `***REMOVED***`). Ne jamais y pousser de clÃ©s, UF2, ou secrets.
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
