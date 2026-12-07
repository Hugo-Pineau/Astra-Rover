# 🤖 Astra-Rover

Rover autonome sur Raspberry Pi Pico W : roues mecanum, IMU MPU-6050, capteur ultrason SRF05 sur servo,
pilotage multi-canal (TCP 4242 / HTTP 8080 / BLE / USB), connexion distante via Tailscale,
applications PC (tkinter) / web / Android, vidéo MJPEG, OTA signée Ed25519.

## 📚 Documentation
- [**GUIDE.md**](GUIDE.md) — documentation technique complète (hardware, firmware build 1415, protocole, applis, sécurité)
- [**ROADMAP.md**](ROADMAP.md) — roadmap par phases (Phase 1 fondations → Phase 4 déploiement)
- [**SCHEMA_INTERFACE.md**](SCHEMA_INTERFACE.md) + [mockup_interface.html](mockup_interface.html) — conception de l'interface finale
- [PHASE1_RAPPORT.md](PHASE1_RAPPORT.md) / [PHASE1_4G_RAPPORT.md](PHASE1_4G_RAPPORT.md) — bilan Phase 1

## 📁 Arborescence
- `app/` — application PC (tkinter) + client CLI
- `firmware_c/` — firmware C du Pico W (build 1415+, voir GUIDE.md §6)
- `tools/` — outils OTA (signature Ed25519, certificats)
- `tests_robustesse/` — tests réseau (simulation + réel)
- `infra/` — connexion distante (Tailscale) et watchdog
- `index.html` — webapp de pilotage (GitHub Pages)

⚠️ Aucun secret dans ce repo (tokens/mots de passe = `***REMOVED***`). Ne jamais y pousser de clés, UF2, ou secrets.
