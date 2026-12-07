# 🤖 Astra-Rover

Rover autonome sur **Raspberry Pi Pico W** : roues mecanum 4× (driver Yahboom Quad-MD, I2C 0x26), IMU MPU-6050, capteur ultrason SRF05 sur servo SG90, pilotage multi-canal (TCP 4242 / HTTP 8080 / BLE NUS / console USB), connexion distante via Tailscale, applications PC (tkinter) / web / Android, vidéo MJPEG, OTA signée Ed25519.

## 📚 Documentation

- [**GUIDE.md**](GUIDE.md) — documentation technique complète (hardware, brochage, firmware build 1415+, protocole texte, applications, sécurité, procédures flash/OTA)
- [**ROADMAP.md**](ROADMAP.md) — roadmap par phases (Phase 1 fondations ✅ → Phase 2 UI → Phase 3 autonomie/jumeau 3D ⭐ → Phase 4 déploiement)
- [**SCHEMA_INTERFACE.md**](SCHEMA_INTERFACE.md) + [**mockup_interface.html**](mockup_interface.html) — conception from-scratch de l'interface finale « Command Deck » (maquette ouvrable dans un navigateur)
- [PHASE1_RAPPORT.md](PHASE1_RAPPORT.md) / [PHASE1_4G_RAPPORT.md](PHASE1_4G_RAPPORT.md) — bilan de la Phase 1 (connexion, sécurité, bug N1, tests 7/7)

## 📁 Arborescence

```
├── app/               Application PC (tkinter) + client CLI + profils de connexion
├── firmware_c/        Firmware C du Pico W (src/, diag/, tools/, CMakeLists, build.ps1)
├── tools/             Outils OTA : signature Ed25519, certificats, vecteurs de test
├── client_pc.py       Client CLI TCP/TLS (--cmd, --script, --plot, --csv)
├── client_ble.py      Client BLE NUS
├── ota_flash.py       OTA signée vers le rover
├── tests_robustesse/  Tests réseau (mode simulation + réel --host)
├── infra/             Connexion distante : Tailscale (gateway, termux) + watchdog PC
├── index.html         Webapp de pilotage (GitHub Pages, servie depuis la racine)
└── .nojekyll          GitHub Pages
```

## 🚀 Démarrage rapide

```bash
# App PC (Python 3.12 + tkinter)
py app\rover_app.py

# Client CLI
py client_pc.py --host 10.194.178.52 --token <TOKEN> --cmd status

# Build firmware (toolchain C:\tools + C:\pico-sdk)
$env:PICO_SDK_PATH='C:\pico-sdk'
cd firmware_c && .\build.ps1 && py make_uf2.py --from-bin build\rover_fw.bin

# Tests robustesse (simulation, sans matériel)
py tests_robustesse\test_robustesse.py
```

## 🔒 Sécurité

Aucun secret dans ce repo : mots de passe WiFi = `***REMOVED***`, token = placeholder `ASTRA-SET-PROD-TOKEN-HERE`. Ne **jamais** y pousser de clés (`*.pem`, `ota_dev_key.txt`), de firmwares binaires (`*.uf2`), de backups (`*.bak`) ou de `__pycache__` — voir `.gitignore`.
