# Archive — ancien dépôt `Hugo-Pineau/astra-rover-firmware`

Ce dossier est la fusion, le **2026-12-09**, de l'ancien dépôt privé
`astra-rover-firmware` dans ce dépôt public `Astra-Rover`. Rien n'écrase le
contenu à jour : l'ancien firmware est conservé tel quel, en lecture seule,
sous `firmware_c_v0/`.

## Contenu

| Chemin | Contenu |
|---|---|
| `firmware_c_v0/` | Firmware C **v0** de l'ancien dépôt (état au commit de fusion). **Non compilable tel quel** : il manque des fichiers générés et il correspond à une étape intermédiaire du projet. C'est une archive historique, pas une source de build. |
| `firmware_c_v0/src/` | Les 46 sources C/H de la v0, y compris `rover_fw.c.bak` (sauvegarde monolithique d'origine). |
| `firmware_c_v0/diag/` | Outil de diagnostic standalone de la v0. |
| `CALIBRAGE.md` | Procédure de calibration hardware du rover (référencée par le code v0). |
| `RAPPORT_PROBLEMES.md` | Audit du 10/12/2026 : liste des problèmes connus de la v0 (net.c tronqué, registres encodeurs, anti-patinage, `go`/`turn` depuis USB, fifo TX, mDNS, registres gyro…). |
| `RAPPORT_TESTS.md` | Résultats des tests de la v0. |
| `RAPPORT_TLS.md` | Notes sur le canal TLS (mbedTLS, certificat embarqué). |
| `Documentation_Rover_Astra.html` | Documentation HTML d'origine. |
| `README_ancien_repo_firmware.md` | README de l'ancien dépôt. |

## Secrets nettoyés avant publication

Avant la fusion, les secrets de l'ancien dépôt ont été remplacés :

- `firmware_c_v0/src/tls_cert.h` : la **vraie clé privée** (DER hex) a été
  remplacée par un **stub** — aucun certificat ni clé privée n'est publié.
- Jeton d'auth (`ASTRA-CHANGE-ME…`, `rover1234`) → `ASTRA-SET-PROD-TOKEN-HERE` / `***REMOVED***`.
- IP Tailscale (`100.x.x.x`) → `<IP-TAILSCALE>`, noms de machines → `<TEL>` / `<PC>`.
- Fichiers volontairement **non** repris : `.ping`, `.push-probe`,
  `client_pc.py` / `client_ble.py` / `ota_flash.py` (déjà à jour dans ce dépôt),
  `firmware_c/test_host/gen/` (copies générées sans usage).

## Où est le code à jour ?

- Firmware actuel (WiFi/TCP) : [`../firmware_c/`](../firmware_c) — voir aussi
  `_backup_firmware_pre_ble_20261209/` pour le backup avant le pont BLE.
- Variante BLE (MTU 247) : [`../firmware_c_ble/`](../firmware_c_ble).
- Ponts PC↔téléphone↔rover (câble USB / BLE) : [`../app/rover_usb_relay.py`](../app/rover_usb_relay.py),
  [`../app/rover_ble_relay.py`](../app/rover_ble_relay.py), `CONNEXION_CABLE.md`, `CONNEXION_BLE.md`.
