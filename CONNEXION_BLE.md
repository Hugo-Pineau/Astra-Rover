# ÃƒÂ°Ã…Â¸Ã¢â‚¬Å“Ã‚Â¡ CONNEXION_BLE.md ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â lien BLE : PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Tailscale ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **BLE NUS** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover

> Variante **sans cÃƒÆ’Ã‚Â¢ble** du pont `CONNEXION_CABLE.md` : le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone embarquÃƒÆ’Ã‚Â© parle au
> rover en **Bluetooth Low Energy** (Nordic UART Service) au lieu de l'USB CDC. Le PC
> reste joint par Tailscale, la vidÃƒÆ’Ã‚Â©o MJPEG reste sur le hotspot WiFi Ãƒâ€šÃ‚Â« RoverPC Ãƒâ€šÃ‚Â».
> C'est le **canal de secours / sans-fil court** du projet : utile quand le cÃƒÆ’Ã‚Â¢ble USB
> gÃƒÆ’Ã‚Âªne mÃƒÆ’Ã‚Â©caniquement, pour le dÃƒÆ’Ã‚Â©ploiement rapide, ou comme redondance du cÃƒÆ’Ã‚Â¢ble.
>
> **Aucun fichier existant n'a ÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© modifiÃƒÆ’Ã‚Â©** : les trois fichiers ci-dessous sont les
> seuls ajouts (firmware, webapp, mockup, `app/` existante, `_hors_phase1` existant
> intacts ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â seul `BleRelay.kt` est un NOUVEAU fichier du dossier Android).

| Fichier | RÃƒÆ’Ã‚Â´le | ÃƒÆ’Ã¢â‚¬Â°tat |
|---|---|---|
| `app/rover_ble_relay.py` | **nouveau** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â relais PC : ÃƒÆ’Ã‚Â©coute `127.0.0.1:14243`, forward vers `tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone:19091` (Tailscale). Reconnexion auto, `stop` prioritaire, file hors ligne non-motion, `--simulate`. **TestÃƒÆ’Ã‚Â© 48/48** (Ãƒâ€šÃ‚Â§7.1). | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ testÃƒÆ’Ã‚Â© |
| `_hors_phase1/android/app/src/main/java/com/astrarover/app/BleRelay.kt` | **nouveau** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â service Android `dataSync` : scan BLE Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â», GATT, `requestMtu(247)`, auth token, fragmentation 244 o, `ServerSocket` 19091, multi-clients (1 actif / N lecture seule), reconnexion backoff, watchdog. **Aucune dÃƒÆ’Ã‚Â©pendance Gradle** (API framework uniquement). | ÃƒÂ¢Ã‚ÂÃ‚Â³ ÃƒÆ’Ã‚Â  compiler (3-4 lignes de manifeste, voir Ãƒâ€šÃ‚Â§5.2) |
| `CONNEXION_BLE.md` | ce document | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â |

---

## 1. Pourquoi, et ce que ÃƒÆ’Ã‚Â§a change

### 1.1 Le chemin

```
        ÃƒÂ¢Ã¢â‚¬ÂÃ…â€™ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ vidÃƒÆ’Ã‚Â©o (inchangÃƒÆ’Ã‚Â©e) ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‚Â
        ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡                                                                       ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡
   PC ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‚Â¼ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬WiFi/TailscaleÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬â€œÃ‚Âº tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone :8081 (MjpegServer, pull/push)           ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡
        ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡                                                                       ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡
        ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ commandes (nouveau) ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‹Å“

   app PC                  relais PC                    tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone embarquÃƒÆ’Ã‚Â©          rover
 ÃƒÂ¢Ã¢â‚¬ÂÃ…â€™ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‚Â   TCP     ÃƒÂ¢Ã¢â‚¬ÂÃ…â€™ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‚Â  Tailscale   ÃƒÂ¢Ã¢â‚¬ÂÃ…â€™ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‚Â  BLE    ÃƒÂ¢Ã¢â‚¬ÂÃ…â€™ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‚Â
 ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡rover_appÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬â€œÃ‚ÂºÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡rover_ble_relayÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬â€œÃ‚ÂºÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ BleRelay (serviceÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬NUSÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬â€œÃ‚ÂºÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ Pico W ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡
 ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ client  ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡127.0.0.1  ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡  :14243       ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ 100.x:19091  ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡  dataSync)       ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ MTU247 ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ (CYW43)ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡
 ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ _pc.py  ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ÃƒÂ¢Ã¢â‚¬â€Ã¢â‚¬Å¾ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡               ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ÃƒÂ¢Ã¢â‚¬â€Ã¢â‚¬Å¾ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡  ServerSocket    ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡ÃƒÂ¢Ã¢â‚¬â€Ã¢â‚¬Å¾ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡  NUS   ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬Å¡
 ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‹Å“  lignes   ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‹Å“   lignes     ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‹Å“ notify ÃƒÂ¢Ã¢â‚¬ÂÃ¢â‚¬ÂÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ÃƒÂ¢Ã¢â‚¬ÂÃ‹Å“
                                                          ÃƒÂ¢Ã¢â‚¬â€œÃ‚Â²
                                              BLE, ~10 m, auth token obligatoire
```

Trois sauts, comme le cÃƒÆ’Ã‚Â¢ble, mais le dernier est **radio** :

1. **Tailscale PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone** : TCP keep-alive WireGuard, 10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40 ms direct
   (60ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“150 ms si DERP) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â inchangÃƒÆ’Ã‚Â©.
2. **BLE tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover** : Nordic UART Service du firmware (`ble.c`,
   `ROVER_BLE=1`), MTU nÃƒÆ’Ã‚Â©gociÃƒÆ’Ã‚Â© **247** (244 o utiles par trame), latence
   d'un aller-retour GATT ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  **1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“3 intervalle de connexion (7,5ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“15 ms) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“30 ms**.
3. **Le WiFi ne porte plus que la vidÃƒÆ’Ã‚Â©o** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ plus de contention commandes/vidÃƒÆ’Ã‚Â©o.

Le rover cumule les canaux : TCP 4242 (WiFi), USB CDC (cÃƒÆ’Ã‚Â¢ble), **BLE NUS (sans fil)**.
Le parser est le mÃƒÆ’Ã‚Âªme (`cmd_handle_line`, `SRC_BLE`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â toutes les commandes du GUIDE.md
fonctionnent ÃƒÆ’Ã‚Â  l'identique.

### 1.2 DÃƒÆ’Ã‚Â©bits : est-ce que ÃƒÆ’Ã‚Â§a passe ?

| Flux | DÃƒÆ’Ã‚Â©bit mesurable |
|---|---|
| Commandes joystick (20 `move`/s ÃƒÆ’Ã¢â‚¬â€ ~12 o + `\n`) | ~0,25 Ko/s |
| TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie (`tl ...` 10/s, `pt`, `status`, ÃƒÆ’Ã‚Â©chos console) | ~3ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“5 Ko/s |
| **Total commandes + tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie** | **ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  5,5 Ko/s** |
| **CapacitÃƒÆ’Ã‚Â© BLE MTU 247** (244 o/trame, 1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“2 trames par intervalle de connexion 7,5ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“15 ms) | **ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“25 Ko/s** (jusqu'ÃƒÆ’Ã‚Â  ~60 Ko/s si le contrÃƒÆ’Ã‚Â´leur accepte plusieurs PDU par intervalle) |

**Marge ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  ÃƒÆ’Ã¢â‚¬â€3 ÃƒÆ’Ã‚Â  ÃƒÆ’Ã¢â‚¬â€5** : la commande et la tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie passent confortablement. En
revanche le BLE ne remplacera **jamais** la vidÃƒÆ’Ã‚Â©o (0,8ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“1,2 Mo/s) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â elle reste sur WiFi,
c'est le principe de la sÃƒÆ’Ã‚Â©paration des flux. Le buffer TX du firmware est le mÃƒÆ’Ã‚Âªme que
le TCP (fifo 8 ÃƒÆ’Ã¢â‚¬â€ 160 o, `ble.c`) : au-delÃƒÆ’Ã‚Â , les lignes sont silencieusement perdues ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â
la garde du relais PC (file 32, refus hors ligne) ÃƒÆ’Ã‚Â©vite d'atteindre cette limite.

Latence attendue bout-en-bout (`move` PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ moteurs) :
**ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  20ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“60 ms** (Tailscale 10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“40 ms + BLE 10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“30 ms), ÃƒÆ’Ã‚Â  comparer aux **2ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“3 s** du chemin
WiFi partagÃƒÆ’Ã‚Â© et aux **10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“20 ms** du cÃƒÆ’Ã‚Â¢ble (Ãƒâ€šÃ‚Â§9).

---

## 2. Trois flux, trois ports

| Flux | Sens | Transport | Port | Auth |
|---|---|---|---|---|
| Commandes (nouveau) | PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel | Tailscale TCP | **19091** | aucune (tailnet = frontiÃƒÆ’Ã‚Â¨re de confiance) ; `--token` dispo cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© PC |
| Commandes (local PC) | app PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ relais | TCP loopback | **14243** | banniÃƒÆ’Ã‚Â¨re `hello` puis `auth` relayÃƒÆ’Ã‚Â©e |
| **Commandes (tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover)** | tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover | **BLE NUS, MTU 247** | ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â | **`auth <token>` OBLIGATOIRE** (SRC_BLE, `ble.c`) |
| VidÃƒÆ’Ã‚Â©o (inchangÃƒÆ’Ã‚Â©e) | tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | WiFi/Tailscale | 8081 (pull) / 9090 (push) | aucune |

Pourquoi **19091** : le cÃƒÆ’Ã‚Â¢ble (`UsbRelay.kt`) occupe **19090** ; les deux services peuvent
coexister sur le mÃƒÆ’Ã‚Âªme tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone (un seul lien pilotera le rover ÃƒÆ’Ã‚Â  la fois ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â le firmware
rÃƒÆ’Ã‚Â©pond sur les deux canaux, mais les `stop` de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© des deux ponts se croisent :
**ne lancez qu'un des deux ponts ÃƒÆ’Ã‚Â  la fois**). 19091 est hors des plages dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  prises
(4242 TCP/TLS, 4243, 8080, 8081, 9090, 19090). Le port local **14243** suit la mÃƒÆ’Ã‚Âªme
logique (14242 = cÃƒÆ’Ã‚Â¢ble), et n'entre pas en conflit avec le faux rover des tests.

### 2.1 UUID et trames BLE (firmware `ble.c` / `ble_nus.gatt`)

| ÃƒÆ’Ã¢â‚¬Â°lÃƒÆ’Ã‚Â©ment | Valeur |
|---|---|
| Nom annoncÃƒÆ’Ã‚Â© | `AstraRover` (adv : flags + nom complet, **pas d'UUID dans l'advert**) |
| Service NUS | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| RX (write, tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover) | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` |
| TX (notify, rover ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` |
| MTU | **247** demandÃƒÆ’Ã‚Â© (`requestMtu(247)`) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ trames de **244 o** (MTU ÃƒÂ¢Ã‹â€ Ã¢â‚¬â„¢ 3 o d'en-tÃƒÆ’Ã‚Âªte ATT) |
| Appairage | Just Works (`IO_CAPABILITY_NO_INPUT_NO_OUTPUT`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â l'auth rÃƒÆ’Ã‚Â©elle est le **token applicatif** |
| Fragmentation | lignes `\n` ; tranches de 244 o cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone, le firmware reconstitue (buffer RX 256 o) |

SÃƒÆ’Ã‚Â©quence GATT du service : scan (filtre nom) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `connectGatt(TRANSPORT_LE)` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢
`requestMtu(247)` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `discoverServices` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ CCCD TX `ENABLE_NOTIFICATION` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢
`auth <token>` (SharedPreferences) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `ok auth` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **`stop` de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `@ble up`.

---

## 3. Protocole du lien PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬Â tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone

Lignes texte terminÃƒÆ’Ã‚Â©es par `\n`, comme le cÃƒÆ’Ã‚Â¢ble. **Le prÃƒÆ’Ã‚Â©fixe `@` est rÃƒÆ’Ã‚Â©servÃƒÆ’Ã‚Â©** : il
n'est jamais ÃƒÆ’Ã‚Â©crit sur le NUS et le firmware n'en produit jamais.

| Sens | Ligne | Signification |
|---|---|---|
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `@ready proto=1 ble=up` | service prÃƒÆ’Ã‚Âªt, GATT connectÃƒÆ’Ã‚Â© **et authentifiÃƒÆ’Ã‚Â©** |
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `@ready proto=1 ble=none` | service prÃƒÆ’Ã‚Âªt, rover BLE **absent/en auth** |
| PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel | `@ping` | keepalive (toutes les 3 s par dÃƒÆ’Ã‚Â©faut) |
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `@pong` | rÃƒÆ’Ã‚Â©ponse immÃƒÆ’Ã‚Â©diate (le service TCP est vivant) |
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `@ble up` / `@ble down` | le lien GATT vient de s'ÃƒÆ’Ã‚Â©tablir / de tomber |
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `@readonly` | ce client n'a pas le droit d'ÃƒÆ’Ã‚Â©crire |
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `@err ble_down` / `@err auth_pending` / `@err rate_limit` / `@err unknown_control` | erreurs cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone |
| PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel | `@reset` | force une reconnexion BLE complÃƒÆ’Ã‚Â¨te (scan ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ GATT ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ auth) |
| PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel | `<ligne rover>` | ÃƒÆ’Ã‚Â©crite telle quelle sur RX NUS (`stop`, `move 30 0 0`ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦) |
| tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ PC | `<ligne TX>` | diffusÃƒÆ’Ã‚Â©e telle quelle (`hello`, `ok auth`, `pong`, `status ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦`, `tl ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦`) |

Nuance **auth_pending** : le firmware exige l'auth en 1re ligne du canal BLE. Pendant
la poignÃƒÆ’Ã‚Â©e de main (ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“2 s aprÃƒÆ’Ã‚Â¨s la connexion GATT), toute commande non-`auth` reÃƒÆ’Ã‚Â§ue
du PC est rÃƒÆ’Ã‚Â©pondu `@err auth_pending` (elle n'est **pas** ÃƒÆ’Ã‚Â©crite sur le NUS, sinon le
firmware rÃƒÆ’Ã‚Â©pondrait `err auth` et **dÃƒÆ’Ã‚Â©connecterait**). Le `stop` de reconnexion du
relais PC peut donc tomber pendant cette fenÃƒÆ’Ã‚Âªtre : c'est sans risque, le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone
envoie **lui-mÃƒÆ’Ã‚Âªme** un `stop` de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© dÃƒÆ’Ã‚Â¨s que `ok auth` arrive (Ãƒâ€šÃ‚Â§4).

CÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© client local (l'app PC), le relais **se fait passer pour le rover** : banniÃƒÆ’Ã‚Â¨re
`hello ble-relay proto=1`, puis les lignes. `app/rover_app.py` et `app/client_pc.py`
fonctionnent **sans modification** en pointant sur `127.0.0.1:14243` (Ãƒâ€šÃ‚Â§6).

### 3.1 Politique de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© Ãƒâ€šÃ‚Â« stop Ãƒâ€šÃ‚Â» (identique ÃƒÆ’Ã‚Â  `conn_watchdog.py` et au cÃƒÆ’Ã‚Â¢ble)

| Situation | Comportement |
|---|---|
| (Re)connexion du lien tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone (PC) | `stop` envoyÃƒÆ’Ã‚Â© **en premier**, **avant** la file |
| Auth BLE rÃƒÆ’Ã‚Â©ussie (tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone) | `stop` envoyÃƒÆ’Ã‚Â© **avant** d'annoncer `@ble up` |
| Consigne moteur (`move`, `mot`, `go`, `turn`, `play`) hors ligne | **refusÃƒÆ’Ã‚Â©e** (`err offline_motion`), jamais mise en file, jamais rejouÃƒÆ’Ã‚Â©e |
| Commande non-motion hors ligne (`status`, `help`ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦) | mise en file (32 max), rejouÃƒÆ’Ã‚Â©e aprÃƒÆ’Ã‚Â¨s le `stop` de reconnexion |
| `stop` soumis par un client | ÃƒÆ’Ã‚Â©crit **immÃƒÆ’Ã‚Â©diatement**, jamais mis en file ; cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone il **saute la file d'ÃƒÆ’Ã‚Â©criture GATT** (sauf en plein milieu d'une ligne fragmentÃƒÆ’Ã‚Â©e ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â jamais de trame corrompue) |
| Le client local actif disparaÃƒÆ’Ã‚Â®t (app fermÃƒÆ’Ã‚Â©e, crash) | `stop` envoyÃƒÆ’Ã‚Â© (PC **et** tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone) |
| Perte du lien BLE (portÃƒÆ’Ã‚Â©e, interfÃƒÆ’Ã‚Â©rence) | le **firmware coupe lui-mÃƒÆ’Ã‚Âªme les moteurs** ÃƒÆ’Ã‚Â  la dÃƒÆ’Ã‚Â©connexion BLE s'il ne reste aucun client (`ble.c` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `moteurs_stop()`) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â double filet |
| Muet > 20 s (TCP) / > 5+5 s (watchdog BLE) | client fermÃƒÆ’Ã‚Â© / lien GATT cassÃƒÆ’Ã‚Â© ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ reconnexion |

RÃƒÆ’Ã‚Â¨gle projet rappelÃƒÆ’Ã‚Â©e par GUIDE.md Ãƒâ€šÃ‚Â§8 : **on ne rejoue jamais une consigne moteur aprÃƒÆ’Ã‚Â¨s
une reconnexion**. Les deux implÃƒÆ’Ã‚Â©mentations (PC et tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone) l'appliquent.

---

## 4. PrÃƒÆ’Ã‚Â©requis

### 4.1 MatÃƒÆ’Ã‚Â©riel

- **Pas de cÃƒÆ’Ã‚Â¢ble** : le rover (Pico W) est alimentÃƒÆ’Ã‚Â© par sa batterie/onduleur du rover ;
  le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone communique par BLE dans un rayon **ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  10 m** (moins ÃƒÆ’Ã‚Â  travers les
  coques mÃƒÆ’Ã‚Â©talliques et le corps du rover ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â viser < 5 m en pratique).
- Le CYW43 du Pico W fait **WiFi + BT simultanÃƒÆ’Ã‚Â©ment** (`pico_btstack_cyw43`) : c'est
  le cas du firmware (`ble_init()` aprÃƒÆ’Ã‚Â¨s `wifi_init()`), pas de sacrifice WiFi.

### 4.2 Logiciel

| OÃƒÆ’Ã‚Â¹ | PrÃƒÆ’Ã‚Â©requis |
|---|---|
| Pico W | firmware avec **`ROVER_BLE=1`** (dÃƒÆ’Ã‚Â©faut ON, option CMake) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ NUS Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â» (`ble.c`). VÃƒÆ’Ã‚Â©rif : `status` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ le rover rÃƒÆ’Ã‚Â©pond ; `ble` visible avec `nRF Connect` (Android). ÃƒÂ¢Ã…Â¡Ã‚Â ÃƒÂ¯Ã‚Â¸Ã‚Â Le **firmware BLE en prÃƒÆ’Ã‚Â©paration MTU 247** : le service actuel annonce avec MTU par dÃƒÆ’Ã‚Â©faut (23 ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ 20 o utiles) ; `BleRelay.kt` demande 247 et s'adapte (`tailleTranche() = mtuÃƒÂ¢Ã‹â€ Ã¢â‚¬â„¢3`). |
| TÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone | Android ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â¥ 7 (minSdk 24 ; BLE depuis 4.3), appli AstraRover avec `BleRelay.kt` (Ãƒâ€šÃ‚Â§5.2), **Tailscale** connectÃƒÆ’Ã‚Â© (IP `100.x`), Bluetooth activÃƒÆ’Ã‚Â©, permissions API 31+ accordÃƒÆ’Ã‚Â©es (Ãƒâ€šÃ‚Â§5.2). |
| PC | Python 3.12, Tailscale au mÃƒÆ’Ã‚Âªme tailnet, `adb` pour le dÃƒÆ’Ã‚Â©ploiement. |
| Tailscale | ACL autorisant `PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone:19091`. Ne pas toucher ÃƒÆ’Ã‚Â  Ãƒâ€šÃ‚Â« Bloquer les connexions hors VPN Ãƒâ€šÃ‚Â» (hotspot). |

### 4.3 Ce qu'il **ne faut pas** toucher

- Ne **pas** exposer le port 19091 sur Internet (Ãƒâ€šÃ‚Â§8) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â mÃƒÆ’Ã‚Âªme si le BLE a un token,
  le pont TCP cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone n'en a pas.
- Ne **pas** activer l'appairage Ãƒâ€šÃ‚Â« sÃƒÆ’Ã‚Â©cure Ãƒâ€šÃ‚Â» du cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© rover : le firmware est en
  Just Works (l'auth est le token applicatif).

---

## 5. Mise en service pas ÃƒÆ’Ã‚Â  pas

```
1. flasher le firmware BLE (ROVER_BLE=1)      ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§5.1
2. ajouter BleRelay.kt + lignes de manifeste   ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§5.2
3. compiler/installer l'APK, dÃƒÆ’Ã‚Â©marrer le service ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§5.3
4. accorder les permissions Bluetooth          ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§5.3
5. lancer le relais PC                         ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§5.4
6. configurer l'app PC (127.0.0.1:14243)       ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§6
7. tester (ping/status/move/stop, RTT)         ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢  Ãƒâ€šÃ‚Â§7
```

### 5.1 Flasher le firmware BLE

Le NUS fait partie de `github/firmware_c` (`src/ble.c`, `src/ble_nus.gatt`,
`-DROVER_BLE=ON` par dÃƒÆ’Ã‚Â©faut) : flasher le build courant suffit. VÃƒÆ’Ã‚Â©rifications :

```powershell
# sur le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone : nRF Connect (Play Store) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Scanner ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â» doit apparaÃƒÆ’Ã‚Â®tre
# se connecter : service 6E400001-ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ ; RX 0002 (Write), TX 0003 (Notify)
adb shell am start-foreground-service -n com.astrarover.app/.BleRelay
adb logcat -s BleRelay     # doit montrer : rover trouvÃƒÆ’Ã‚Â© -> GATT connectÃƒÆ’Ã‚Â© -> MTU -> auth
```

### 5.2 Compiler l'APK avec le service `BleRelay`

`BleRelay.kt` est livrÃƒÆ’Ã‚Â© **seul** (aucun fichier existant modifiÃƒÆ’Ã‚Â©). Ajouts dans
`_hors_phase1/android/` :

**a) `android/app/src/main/AndroidManifest.xml` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â permissions (API 31+ et legacy) :**

```xml
<manifest xmlns:android="http://schemas.android.com/apk/res/android">
    <!-- AJOUT ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â BLE (le scan sert ÃƒÆ’Ã‚Â  trouver Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â», le connect ÃƒÆ’Ã‚Â  parler) -->
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN"
        android:usesPermissionFlags="neverForLocation" />
    <uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />
    <uses-permission android:name="android.permission.BLUETOOTH"
        android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.BLUETOOTH_ADMIN"
        android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION"
        android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.FOREGROUND_SERVICE_DATA_SYNC" />

    <application ...>
        <!-- ... activity + CamService + UsbRelay existants ... -->
        <service
            android:name=".BleRelay"
            android:exported="false"
            android:foregroundServiceType="dataSync" />
    </application>
</manifest>
```

**b) AUCUNE dÃƒÆ’Ã‚Â©pendance Gradle** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â contrairement au cÃƒÆ’Ã‚Â¢ble (`usb-serial-for-android`),
tout est dans le framework : `build.gradle` et `settings.gradle` restent inchangÃƒÆ’Ã‚Â©s.

**c) Permissions runtime (API 31+)** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â  demander dans `MainActivity` avant le
premier dÃƒÆ’Ã‚Â©marrage (snippet complet dans l'en-tÃƒÆ’Ã‚Âªte de `BleRelay.kt`) :

```kotlin
if (Build.VERSION.SDK_INT >= 31 && (
    checkSelfPermission(android.Manifest.permission.BLUETOOTH_SCAN)
        != android.content.pm.PackageManager.PERMISSION_GRANTED ||
    checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT)
        != android.content.pm.PackageManager.PERMISSION_GRANTED)) {
    requestPermissions(arrayOf(
        android.Manifest.permission.BLUETOOTH_SCAN,
        android.Manifest.permission.BLUETOOTH_CONNECT), 7)
}
BleRelay.demarrer(this)          // ou : am start-foreground-service (Ãƒâ€šÃ‚Â§5.3)
BleRelay.arreter(this)
// ÃƒÆ’Ã‚Â©tat visible : BleRelay.gattConnecte, BleRelay.authentifie, BleRelay.mtuNegocie,
//                BleRelay.clientsConnectes, BleRelay.dernierErreur
```

### 5.3 Installer, dÃƒÆ’Ã‚Â©marrer le service

```powershell
$adb = "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe"

& $adb install -r _hors_phase1\android\app\build\outputs\apk\debug\app-debug.apk
& $adb shell am start-foreground-service -n com.astrarover.app/.BleRelay

# vÃƒÆ’Ã‚Â©rifier l'ÃƒÆ’Ã‚Â©coute (19091 = 0x4A93) et le lien BLE
& $adb logcat -s BleRelay                     # Ãƒâ€šÃ‚Â« ÃƒÆ’Ã‚Â©coute TCP 19091 Ãƒâ€šÃ‚Â», Ãƒâ€šÃ‚Â« MTU nÃƒÆ’Ã‚Â©gociÃƒÆ’Ã‚Â© : 247 Ãƒâ€šÃ‚Â»
& $adb shell "cat /proc/net/tcp | grep 4A93"  # ligne ÃƒÆ’Ã‚Â©tat 0A (LISTEN)
```

Le service scanne tout seul : rover allumÃƒÆ’Ã‚Â© ÃƒÆ’Ã‚Â  < 10 m ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `rover trouvÃƒÆ’Ã‚Â© ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ -> connexion
GATT` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `authentifiÃƒÆ’Ã‚Â© (mtu=247) -> stop de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©`. La notification foreground
affiche Ãƒâ€šÃ‚Â« rover BLE connectÃƒÆ’Ã‚Â© (mtu=247) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©coute 19091 Ãƒâ€šÃ‚Â».

### 5.4 Lancer le relais PC

```powershell
cd "C:\ALL\Cours\AERO 2\Rover\Documents Mistral\Astra-Rover"

py app\rover_ble_relay.py --phone <IP-TEL-TAILSCALE> --verbose
#   -> [12:00:00] relais ÃƒÆ’Ã‚Â  l'ÃƒÆ’Ã‚Â©coute sur 127.0.0.1:14243 -> tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone <IP-TEL-TAILSCALE>:19091
#   -> [12:00:01] tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone prÃƒÆ’Ã‚Âªt (@ready proto=1 ble=up)
#   -> [12:00:01] connectÃƒÆ’Ã‚Â© ÃƒÆ’Ã‚Â  <IP-TEL-TAILSCALE>:19091 (ble=True)
#   -> [12:00:01] stop de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© envoyÃƒÆ’Ã‚Â© ÃƒÆ’Ã‚Â  la (re)connexion
#   -> profil PC ÃƒÆ’Ã‚Â  utiliser : 127.0.0.1:14243 (lien BLE NUS)

# dÃƒÆ’Ã‚Â©mo sans matÃƒÆ’Ã‚Â©riel (faux tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone local, Ãƒâ€šÃ‚Â§7.1) :
py app\rover_ble_relay.py --simulate --cmd ping --cmd status --json
```

Options identiques au relais cÃƒÆ’Ã‚Â¢ble (`--phone`, `--local-port`, `--token`,
`--heartbeat`, `--e2e`, `--simulate`, `--sim-drop`, `--sim-latency`, `--json`ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦,
voir `py app\rover_ble_relay.py --help`). Le port local 14243 est **exclusif**
(`SO_EXCLUSIVEADDRUSE`) : un deuxiÃƒÆ’Ã‚Â¨me relais ÃƒÆ’Ã‚Â©choue proprement.

---

## 6. Profil PC ÃƒÆ’Ã‚Â  utiliser : `127.0.0.1:14243`

Le relais **ÃƒÆ’Ã‚Â©mule le rover** cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© client : l'app PC ne sait pas qu'elle parle en BLE.

```powershell
$env:ROVER_PORT = '14243'
$env:ROVER_HOST = '127.0.0.1'
py app\rover_app.py                                   # app graphique
py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd ping --cmd status
py infra\pc\relay_check.py --host 127.0.0.1 --port 14243 --pings 20
```

L'app affiche la banniÃƒÆ’Ã‚Â¨re `hello ble-relay proto=1` puis `ok auth` (l'`auth` du
client est relayÃƒÆ’Ã‚Â©e ; le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone s'est dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  authentifiÃƒÆ’Ã‚Â© avec le mÃƒÆ’Ã‚Âªme token, le
firmware rÃƒÆ’Ã‚Â©-acquitte sans rien refaire). IntÃƒÆ’Ã‚Â©gration future d'un profil nommÃƒÆ’Ã‚Â©
`ble` dans `app/rover_conn.py` : voir Ãƒâ€šÃ‚Â§11.

---

## 7. Tests

### 7.1 Tests locaux du relais PC (sans matÃƒÆ’Ã‚Â©riel) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ 48/48

Script : `%TEMP%\astra_rover\test_rover_ble_relay.py` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â faux tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone **indÃƒÆ’Ã‚Â©pendant**
(rÃƒÆ’Ã‚Â©-implÃƒÆ’Ã‚Â©mentÃƒÆ’Ã‚Â© dans le script, pas celui du module) + client TCP local.

```powershell
py -3.12 %TEMP%\astra_rover\test_rover_ble_relay.py
```

| # | Test | RÃƒÆ’Ã‚Â©sultat mesurÃƒÆ’Ã‚Â© |
|---|---|---|
| 1 | banniÃƒÆ’Ã‚Â¨re `hello ble-relay proto=1` + `auth` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `ok auth`, `status`, `move`, `stop`, 20 ping/pong, API `request()` | **RTT local min 0,11 / moy 0,31ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“0,37 / max 0,92 ms** |
| 2 | panne : `move`/`go` refusÃƒÆ’Ã‚Â©s (`offline_motion`), `status`/`help` en file, reconnexion ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **`stop` en 1re ligne** puis `status`,`help` dans l'ordre, **aucune consigne moteur transmise** | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 3 | 3 pannes successives : 4 connexions servies, **1 `stop` en 1re ligne de chaque connexion**, backoff bornÃƒÆ’Ã‚Â©, **jamais d'abandon** | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 4 | rover BLE absent (`@ready ble=none`) : `move` refusÃƒÆ’Ã‚Â© (`err offline_motion` cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© client), prÃƒÆ’Ã‚Â©fixe `@` refusÃƒÆ’Ã‚Â© (`err reserved`), `status` en file | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 5 | 2e client local = **lecture seule** (`err readonly`), flux rover diffusÃƒÆ’Ã‚Â© aux deux (miroir) | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 6 | port local dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  pris ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ `OSError` (pas de 2e relais) | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 7 | CLI `--simulate --cmd ping/status/stop --json` : rc=0, JSON valide, `last_rtt_ms` rempli | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 8 | latence injectÃƒÆ’Ã‚Â©e 20 ms ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ RTT mesurÃƒÆ’Ã‚Â© **20,6ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“21,5 ms**, sonde e2e auto `last_rtt_ms` ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  21 | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |
| 9 | le client actif disparaÃƒÆ’Ã‚Â®t (crash app) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **`stop` reÃƒÆ’Ã‚Â§u en derniÃƒÆ’Ã‚Â¨re ligne** par le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone, `stops_client_perdu=1` | ÃƒÂ¢Ã…â€œÃ¢â‚¬Â¦ |

**48/48 vÃƒÆ’Ã‚Â©rifications OK en ~8 s.** Compilation : `py -3.12 -m py_compile app\rover_ble_relay.py` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ OK.

### 7.2 Sur matÃƒÆ’Ã‚Â©riel ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â sÃƒÆ’Ã‚Â©quence recommandÃƒÆ’Ã‚Â©e

| ÃƒÆ’Ã¢â‚¬Â°tape | Commande (PC) | Attendu | Si ÃƒÆ’Ã‚Â©chec |
|---|---|---|---|
| 1. tailnet | `tailscale ping <IP-TEL-TAILSCALE>` | `pong` direct (< 40 ms) | Ãƒâ€šÃ‚Â§10 Ãƒâ€šÃ‚Â« DERP Ãƒâ€šÃ‚Â» |
| 2. service | `adb shell "cat /proc/net/tcp \| grep 4A93"` | une ligne `0A` (LISTEN) | Ãƒâ€šÃ‚Â§10 |
| 3. scan + GATT | `adb logcat -s BleRelay` | `rover trouvÃƒÆ’Ã‚Â©`, `GATT connectÃƒÆ’Ã‚Â©`, `MTU nÃƒÆ’Ã‚Â©gociÃƒÆ’Ã‚Â© : 247` | Ãƒâ€šÃ‚Â§10 Ãƒâ€šÃ‚Â« rover introuvable Ãƒâ€šÃ‚Â» |
| 4. auth | `adb logcat -s BleRelay` | `authentifiÃƒÆ’Ã‚Â© (mtu=247) -> stop de sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©` | Ãƒâ€šÃ‚Â§10 Ãƒâ€šÃ‚Â« err auth Ãƒâ€šÃ‚Â» |
| 5. relais | `py app\rover_ble_relay.py --phone <IP-TEL-TAILSCALE> --verbose` | `connectÃƒÆ’Ã‚Â© ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ (ble=True)` | Ãƒâ€šÃ‚Â§10 |
| 6. `ping` | `py infra\pc\relay_check.py --host 127.0.0.1 --port 14243 --pings 20` | 20/20, RTT OK | |
| 7. `status` | `py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd status` | `status uptime_s=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ bat=ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ lockout=0 ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦` | |
| 8. `move` | `ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦ --cmd "move 20 0 0"` puis `--cmd stop` | `ok move` puis arrÃƒÆ’Ã‚Âªt **immÃƒÆ’Ã‚Â©diat** | |
| 9. RTT | relais `--verbose --json` | `last_rtt_ms` ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  **20ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“60 ms** direct (100ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“180 en DERP) | Ãƒâ€šÃ‚Â§10 |

RepÃƒÆ’Ã‚Â¨res : `relay_check.py` juge `< 60 ms` bon, `< 150 ms` acceptable. Le BLE ajoute
10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“30 ms au saut Tailscale.

### 7.3 Ce qui n'a pas pu ÃƒÆ’Ã‚Âªtre testÃƒÆ’Ã‚Â© ici

- **`BleRelay.kt` non compilÃƒÆ’Ã‚Â©** (pas de Gradle ni SDK Android dans cet environnement).
  VÃƒÆ’Ã‚Â©rifications faites : ÃƒÆ’Ã‚Â©quilibrage des blocs (`{}`/`()`/`[]` OK, 959 lignes), API
  double-signature API 33+ (`writeCharacteristic`/`writeDescriptor`/
  `onCharacteristicChanged`), `requestMtu` avant `discoverServices`, sÃƒÆ’Ã‚Â©rialisation
  des ÃƒÆ’Ã‚Â©critures GATT (une seule en vol, `onCharacteristicWrite` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ pompage), pas
  d'affectation de `val` capturÃƒÆ’Ã‚Â©e. **Le premier build doit ÃƒÆ’Ã‚Âªtre fait dans Android
  Studio.**
- Les mesures de latence BLE (10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“30 ms) et de dÃƒÆ’Ã‚Â©bit (15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“25 Ko/s) sont des
  **attentes** (thÃƒÆ’Ã‚Â©orie GATT + retours NUS usuels) ; seuls les 48 tests locaux du
  relais PC et la latence cÃƒÆ’Ã‚Â¢ble de `CONNEXION_CABLE.md` sont mesurÃƒÆ’Ã‚Â©s.

---

## 8. SÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©

### 8.1 BLE ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â  USB : le mÃƒÆ’Ã‚Â©dium est radio

| PropriÃƒÆ’Ã‚Â©tÃƒÆ’Ã‚Â© | ConsÃƒÆ’Ã‚Â©quence |
|---|---|
| PortÃƒÆ’Ã‚Â©e ÃƒÂ¢Ã¢â‚¬Â°Ã‹â€  10 m (moins dans une coque) | n'importe qui ÃƒÆ’Ã‚Â  proximitÃƒÆ’Ã‚Â© **ÃƒÆ’Ã‚Â©coute** (sniff) et peut **se connecter** |
| Appairage Just Works (firmware) | aucune protection cryptographique du lien |
| **Auth token applicative** (`ble.c`) | `auth <token>` **obligatoire** en 1re ligne sur `SRC_BLE` ; sans elle le firmware rÃƒÆ’Ã‚Â©pond `err auth` et **dÃƒÆ’Ã‚Â©connecte** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â c'est LA barriÃƒÆ’Ã‚Â¨re |
| Rate-limit 20 cmd/s sur SRC_BLE (net.c) | un attaquant ne peut pas noyer le rover ; `stop` reste exempt |
| Moteurs coupÃƒÆ’Ã‚Â©s ÃƒÆ’Ã‚Â  la perte BLE (`ble.c`) | un rover qui sort de portÃƒÆ’Ã‚Â©e **s'arrÃƒÆ’Ã‚Âªte seul** (si aucun autre client) |

### 8.2 Mesures appliquÃƒÆ’Ã‚Â©es (pont)

| Risque | Mesure |
|---|---|
| Sniff ÃƒÆ’Ã‚Â  proximitÃƒÆ’Ã‚Â© | token jamais en clair dans les logs (`logcat` : `auth ***`) ; **changer le token par dÃƒÆ’Ã‚Â©faut** (`ASTRA-SET-PROD-TOKEN-HERE`) dans l'UI Android |
| Client BLE non autorisÃƒÆ’Ã‚Â© | le rover n'exÃƒÆ’Ã‚Â©cute rien sans `auth` ; le pont du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone **exige aussi** son propre client TCP actif unique |
| Exposition Internet du pont | **ne jamais exposer 19091 hors du tailnet** (pas de port-forward, pas de Funnel) ; ACL Tailscale limitÃƒÆ’Ã‚Â©e au PC |
| Processus local PC | bind `127.0.0.1` ; `--token` local (5 essais) ; port 14243 exclusif |
| Injection de lignes `@` | prÃƒÆ’Ã‚Â©fixe rÃƒÆ’Ã‚Â©servÃƒÆ’Ã‚Â©, refusÃƒÆ’Ã‚Â© (`err reserved`/`@err unknown_control`), jamais ÃƒÆ’Ã‚Â©crit sur le NUS |
| Emballement | 200 lignes/s cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone (`@err rate_limit`) + 20 cmd/s firmware |
| Consigne moteur fantÃƒÆ’Ã‚Â´me | jamais de rejeu moteur ; `stop` ÃƒÆ’Ã‚Â  chaque (re)connexion/auth, perte de client, watchdog cassÃƒÆ’Ã‚Â© |
| Token erronÃƒÆ’Ã‚Â© | boucle de reconnexion visible (`err auth` en boucle) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â le rover reste immobile (aucune commande exÃƒÆ’Ã‚Â©cutÃƒÆ’Ã‚Â©e) |

### 8.3 ÃƒÆ’Ã¢â€šÂ¬ faire cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© firmware (plus tard)

1. **Rotation/rÃƒÆ’Ã‚Â©vocabilitÃƒÆ’Ã‚Â© du token** (aujourd'hui : un token unique dans `cfgstore`).
2. ÃƒÆ’Ã¢â‚¬Â°ventuel *allowlist* d'adresses BLE cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© firmware (le CYW43 sait filtrer
   l'advertising par adresse) pour ÃƒÆ’Ã‚Â©viter que le rover rÃƒÆ’Ã‚Â©ponde ÃƒÆ’Ã‚Â  n'importe quel central.
3. DÃƒÆ’Ã‚Â©cision ÃƒÆ’Ã‚Â  documenter : faut-il exiger le **bonding/pairing** (LE Secure
   Connections) au lieu de Just Works ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â plus fort contre le sniff, mais plus fragile
   ÃƒÆ’Ã‚Â  la mise en service.

---

## 9. Comparaison des trois liens de commandes

| CritÃƒÆ’Ã‚Â¨re | WiFi (variante A) | **CÃƒÆ’Ã‚Â¢ble USB** (C) | **BLE** (D, ce document) |
|---|---|---|---|
| Chemin | PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ WiFi ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover:4242 | PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **USB CDC** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover | PC ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **BLE NUS MTU247** ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ rover |
| Latence typique `move` | **2ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“3 s** en charge (partage vidÃƒÆ’Ã‚Â©o) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â sinon 60ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“150 ms | **10ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“20 ms** (direct) / 60ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“150 ms (DERP) | **20ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“60 ms** (direct) / 100ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“180 ms (DERP) |
| Gigue | forte (file vidÃƒÆ’Ã‚Â©o) | trÃƒÆ’Ã‚Â¨s faible | faible (intervalles de connexion rÃƒÆ’Ã‚Â©guliers) |
| DÃƒÆ’Ã‚Â©bit utile | ~1 Mo/s ( partagÃƒÆ’Ã‚Â©) | ~115 Ko/s (sÃƒÆ’Ã‚Â©rie) | **15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“25 Ko/s** (5,5 Ko/s nÃƒÆ’Ã‚Â©cessaires ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ OK) |
| PortÃƒÆ’Ã‚Â©e | celle du hotspot (~30 m) | 0 m (cÃƒÆ’Ã‚Â¢ble) | **~10 m** (radio) |
| Contrainte mÃƒÆ’Ã‚Â©canique | aucune | **cÃƒÆ’Ã‚Â¢ble tel ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬Â rover** (gÃƒÆ’Ã‚Âªne le chÃƒÆ’Ã‚Â¢ssis, l'autonomie : le Pico consomme sur le tel) | **aucune** |
| Auth | token TCP (4242) | **aucune** (console USB de confiance) | **token BLE obligatoire** |
| SÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© physique | WPA2 hotspot | possession du cÃƒÆ’Ã‚Â¢ble | sniffable ÃƒÆ’Ã‚Â  ~10 m ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ token |
| Redondance | canal historique | secours cÃƒÆ’Ã‚Â¢blÃƒÆ’Ã‚Â© | secours radio |
| MatÃƒÆ’Ã‚Â©riel requis | rien | cÃƒÆ’Ã‚Â¢ble OTG donnÃƒÆ’Ã‚Â©es | rien (BT du Pico W) |

**Choix conseillÃƒÆ’Ã‚Â©** : cÃƒÆ’Ã‚Â¢ble pour les tests de prÃƒÆ’Ã‚Â©cision et le bench (latence minimale),
BLE pour le dÃƒÆ’Ã‚Â©ploiement sans contrainte mÃƒÆ’Ã‚Â©canique et comme secours du cÃƒÆ’Ã‚Â¢ble, WiFi
seulement si ni cÃƒÆ’Ã‚Â¢ble ni BLE ne sont disponibles.

---

## 10. DÃƒÆ’Ã‚Â©pannage

| SymptÃƒÆ’Ã‚Â´me | Cause probable | RemÃƒÆ’Ã‚Â¨de |
|---|---|---|
| `rover Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â» introuvable` en boucle (logcat) | rover ÃƒÆ’Ã‚Â©teint, hors de portÃƒÆ’Ã‚Â©e, ou Bluetooth du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone coupÃƒÆ’Ã‚Â© | allumer le rover ; rapprocher le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone (< 5 m) ; activer le BT ; vÃƒÆ’Ã‚Â©rifier avec `nRF Connect` |
| `permission BLE manquante` (logcat) | permissions runtime API 31+ non accordÃƒÆ’Ã‚Â©es | snippet Ãƒâ€šÃ‚Â§5.2c dans `MainActivity`, ou ParamÃƒÆ’Ã‚Â¨tres ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Applications ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ AstraRover ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ Permissions |
| `service NUS incomplet (RX/TX absents)` | firmware **sans** `ROVER_BLE=1`, ou autre pÃƒÆ’Ã‚Â©riphÃƒÆ’Ã‚Â©rique nommÃƒÆ’Ã‚Â© pareil | reflasher le firmware (Ãƒâ€šÃ‚Â§5.1) ; vÃƒÆ’Ã‚Â©rifier les UUID dans `nRF Connect` |
| `err auth` en boucle / `auth refusÃƒÆ’Ã‚Â©e par le rover` | token du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ÃƒÂ¢Ã¢â‚¬Â°Ã‚Â  `ROVER_TOKEN` du firmware | corriger le token dans l'UI Android (SharedPreferences `rover`/`token`) puis relancer le service |
| `MTU nÃƒÆ’Ã‚Â©gociÃƒÆ’Ã‚Â© : 23` (logcat) | tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ou rover ne supporte pas 247 | fonctionnel (tranches de 20 o) mais lent ; le firmware MTU 247 en prÃƒÆ’Ã‚Â©paration doit corriger |
| Commandes en escalier, `@ble down` frÃƒÆ’Ã‚Â©quents | liaison BLE limite (portÃƒÆ’Ã‚Â©e, interfÃƒÆ’Ã‚Â©rences 2,4 GHz du WiFi/hotspot !) | rapprocher ; **le hotspot WiFi du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone brouille son propre BLE** ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ÃƒÆ’Ã‚Â©loigner le rover du tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ou baisser le trafic vidÃƒÆ’Ã‚Â©o ; rÃƒÆ’Ã‚Â©duire la qualitÃƒÆ’Ã‚Â© MJPEG |
| `@err auth_pending` cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© PC au dÃƒÆ’Ã‚Â©marrage | le `stop` de reconnexion du relais PC arrive pendant la poignÃƒÆ’Ã‚Â©e de main BLE | **normal et sans risque** (le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone envoie son propre `stop` aprÃƒÆ’Ã‚Â¨s `ok auth`) ; disparaÃƒÆ’Ã‚Â®t dÃƒÆ’Ã‚Â¨s l'auth faite |
| Le rover s'arrÃƒÆ’Ã‚Âªte tout seul en roulant | sortie de portÃƒÆ’Ã‚Â©e BLE ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ le firmware coupe les moteurs (sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â©) OU `@ble down` ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ relais PC hors ligne | comportement **voulu** ; rÃƒÆ’Ã‚Â©duire la distance ; le cÃƒÆ’Ã‚Â¢ble ou le WiFi prennent le relais |
| `tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone injoignable` (relais PC) | Tailscale coupÃƒÆ’Ã‚Â©, ACL, service non dÃƒÆ’Ã‚Â©marrÃƒÆ’Ã‚Â© | `tailscale status` des deux cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â©s ; `adb shell am start-foreground-service ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦` |
| `ÃƒÆ’Ã‚Â©coute 19091 impossible` | service dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  lancÃƒÆ’Ã‚Â© ou port pris | `adb shell "cat /proc/net/tcp \| grep 4A93"` ; fermer l'autre instance |
| RTT correct mais pings watchdog parasites dans la console | watchdog (5 s de silence) + sonde e2e PC (5 s) | comportement attendu (les `pong` sont diffusÃƒÆ’Ã‚Â©s) ; rÃƒÆ’Ã‚Â©duire avec `--e2e 0` cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© PC si gÃƒÆ’Ã‚Âªnant |
| Les deux ponts (19090 cÃƒÆ’Ã‚Â¢ble + 19091 BLE) lancÃƒÆ’Ã‚Â©s ensemble | deux sources ÃƒÆ’Ã‚Â©crivent sur le rover, les `stop` se croisent | **ne lancer qu'un pont ÃƒÆ’Ã‚Â  la fois** (l'un OU l'autre) |

---

## 11. IntÃƒÆ’Ã‚Â©gration future dans GUIDE.md Ãƒâ€šÃ‚Â§8 (texte ÃƒÆ’Ã‚Â  recopier)

> **Section ÃƒÆ’Ã‚Â  ajouter dans GUIDE.md Ãƒâ€šÃ‚Â§8**, aprÃƒÆ’Ã‚Â¨s la variante C (cÃƒÆ’Ã‚Â¢ble). Aucune
> modification faite ici (contrainte de livraison) ; ce bloc est prÃƒÆ’Ã‚Âªt ÃƒÆ’Ã‚Â  coller.

```markdown
| **D ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â BLE NUS** (nouveau) | PC ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬TailscaleÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ tel ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬**BLE MTU247**ÃƒÂ¢Ã¢â‚¬ÂÃ¢â€šÂ¬ rover | 20ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“60 ms direct (100ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“180 si DERP), stable | `app/rover_ble_relay.py`, `android/.../BleRelay.kt`, `CONNEXION_BLE.md` |

**Variante D ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â BLE (sans cÃƒÆ’Ã‚Â¢ble).** Le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone reste la passerelle, mais le dernier
saut est radio : `BleRelay.kt` (service `dataSync`) scanne le NUS Ãƒâ€šÃ‚Â« AstraRover Ãƒâ€šÃ‚Â»
(service `6E400001-ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦`, RX `0002` write, TX `0003` notify), nÃƒÆ’Ã‚Â©gocie `requestMtu(247)`,
s'authentifie avec le token (SharedPreferences, masquÃƒÆ’Ã‚Â© dans logcat) et sert un TCP
**19091** ; le PC lance `py app\rover_ble_relay.py --phone <IP-TEL-TAILSCALE>`, qui ÃƒÆ’Ã‚Â©coute
`127.0.0.1:14243` et relaie. L'app PC se connecte sur `ROVER_HOST=127.0.0.1` +
`ROVER_PORT=14243` (banniÃƒÆ’Ã‚Â¨re `hello ble-relay`). La vidÃƒÆ’Ã‚Â©o MJPEG reste sur le hotspot.
MÃƒÆ’Ã‚Âªme politique `stop` que le cÃƒÆ’Ã‚Â¢ble (`stop` ÃƒÆ’Ã‚Â  chaque reconnexion/auth, jamais de rejeu
moteur, file non-motion) + **token obligatoire sur le canal BLE** (SRC_BLE, `ble.c`),
le firmware coupant seul les moteurs ÃƒÆ’Ã‚Â  la perte BLE. DÃƒÆ’Ã‚Â©bit utile 15ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“25 Ko/s pour
~5,5 Ko/s de commandes+tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie ; portÃƒÆ’Ã‚Â©e ~10 m. ÃƒÂ¢Ã…Â¡Ã‚Â ÃƒÂ¯Ã‚Â¸Ã‚Â Ne jamais exposer 19091 hors du
tailnet. DÃƒÆ’Ã‚Â©tails, tests et dÃƒÆ’Ã‚Â©pannage : `CONNEXION_BLE.md`.
```

Autres retouches cohÃƒÆ’Ã‚Â©rentes (mÃƒÆ’Ã‚Âªme passage que le cÃƒÆ’Ã‚Â¢ble, Ãƒâ€šÃ‚Â§12 de `CONNEXION_CABLE.md`) :

| Fichier / section | Ajout proposÃƒÆ’Ã‚Â© |
|---|---|
| GUIDE.md Ãƒâ€šÃ‚Â§2 (arborescence) | `app/rover_ble_relay.py` + `CONNEXION_BLE.md` |
| GUIDE.md Ãƒâ€šÃ‚Â§6.1 (canaux) | ligne `BLE NUS via Tailscale (19091) \| rover_ble_relay.py + BleRelay.kt \| token BLE obligatoire` |
| GUIDE.md Ãƒâ€šÃ‚Â§7.9 / Ãƒâ€šÃ‚Â§11 (Android) | fichier `BleRelay.kt` (service `dataSync`, scan + GATT + auth, TCP 19091, **aucune dÃƒÆ’Ã‚Â©pendance Gradle**) |
| GUIDE.md Ãƒâ€šÃ‚Â§13 (tests) | Ãƒâ€šÃ‚Â« 48/48 vÃƒÆ’Ã‚Â©rifications relais BLE (`%TEMP%\astra_rover\test_rover_ble_relay.py`) Ãƒâ€šÃ‚Â» |
| ROADMAP.md | case Ãƒâ€šÃ‚Â« variante D BLE Ãƒâ€šÃ‚Â» + reste : build APK, mesures RTT rÃƒÆ’Ã‚Â©elles, firmware MTU 247 |
| `app/rover_conn.py` | profil `ble` (`host=127.0.0.1`, `port=14243`) aux cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â©s du profil `cable` |

---

## 12. Risques et limites connus

| Risque | Impact | Mitigation / statut |
|---|---|---|
| `BleRelay.kt` non compilÃƒÆ’Ã‚Â© ici | premier build possiblement ÃƒÆ’Ã‚Â  corriger | Ãƒâ€šÃ‚Â§7.3, code revu API par API ; build Studio ÃƒÆ’Ã‚Â  faire |
| Coexistence WiFi (hotspot vidÃƒÆ’Ã‚Â©o) + BLE dans le mÃƒÆ’Ã‚Âªme 2,4 GHz | interfÃƒÆ’Ã‚Â©rences, `@ble down` intermittents | ÃƒÆ’Ã‚Â©loigner rover/tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ; rÃƒÆ’Ã‚Â©duire MJPEG ; watchdog + reconnexion auto (1ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢15 s) |
| Firmware actuel : MTU par dÃƒÆ’Ã‚Â©faut 23 | trames de 20 o, dÃƒÆ’Ã‚Â©bit ~1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“3 Ko/s ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ **sous** les 5,5 Ko/s de pointe | **le firmware MTU 247 en prÃƒÆ’Ã‚Â©paration est requis** pour la pleine utilisation ; `BleRelay.kt` est dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  prÃƒÆ’Ã‚Âªt (demande 247, s'adapte sinon) |
| PortÃƒÆ’Ã‚Â©e ~10 m en champ libre, moins dans la coque | coupures si le rover s'ÃƒÆ’Ã‚Â©loigne | le rover s'arrÃƒÆ’Ã‚Âªte seul (sÃƒÆ’Ã‚Â©curitÃƒÆ’Ã‚Â© firmware) ; watchdog tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone ; relais PC reconnexion + file non-motion |
| `auth_pending` pendant la poignÃƒÆ’Ã‚Â©e de main (1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“2 s) | le `stop`/`status` du PC pendant l'auth est refusÃƒÆ’Ã‚Â© | sans risque (moteurs dÃƒÆ’Ã‚Â©jÃƒÆ’Ã‚Â  coupÃƒÆ’Ã‚Â©s) ; le tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone envoie son propre `stop` aprÃƒÆ’Ã‚Â¨s `ok auth` |
| Les deux ponts (cÃƒÆ’Ã‚Â¢ble + BLE) actifs en mÃƒÆ’Ã‚Âªme temps | commandes croisÃƒÆ’Ã‚Â©es, `stop` en rafale | ne lancer qu'un pont ÃƒÆ’Ã‚Â  la fois (documentÃƒÆ’Ã‚Â© Ãƒâ€šÃ‚Â§2) |
| Token par dÃƒÆ’Ã‚Â©faut jamais changÃƒÆ’Ã‚Â© | quiconque lit le dÃƒÆ’Ã‚Â©pÃƒÆ’Ã‚Â´t pilote le rover ÃƒÆ’Ã‚Â  10 m | **changer le token** dans l'UI (Ãƒâ€šÃ‚Â§8.2) |
| Fifo TX firmware 8 ÃƒÆ’Ã¢â‚¬â€ 160 o | pertes silencieuses si dÃƒÆ’Ã‚Â©bit > capacitÃƒÆ’Ã‚Â© | garde-fous : file 32 relais PC, rate-limit tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone, refus hors ligne |

---

## 13. Prochaines ÃƒÆ’Ã‚Â©tapes (ordre conseillÃƒÆ’Ã‚Â©)

1. **Builder l'APK** (3-4 lignes de manifeste, Ãƒâ€šÃ‚Â§5.2 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â aucune dÃƒÆ’Ã‚Â©pendance Gradle) ;
   corriger les ÃƒÆ’Ã‚Â©ventuelles erreurs de compilation (code non compilÃƒÆ’Ã‚Â© ici).
2. **Finaliser le firmware MTU 247** (en prÃƒÆ’Ã‚Â©paration) et reflasher ; vÃƒÆ’Ã‚Â©rifier
   `MTU nÃƒÆ’Ã‚Â©gociÃƒÆ’Ã‚Â© : 247` dans logcat.
3. **Valider sur le rover** : Ãƒâ€šÃ‚Â§7.2 ÃƒÆ’Ã‚Â©tapes 1ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢9, noter `last_rtt_ms` rÃƒÆ’Ã‚Â©el (direct vs
   DERP), mesurer le dÃƒÆ’Ã‚Â©bit rÃƒÆ’Ã‚Â©el en tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©mÃƒÆ’Ã‚Â©trie maximale, et l'effet de la coexistence
   hotspot WiFi + BLE.
4. **Profil `ble`** dans `app/rover_conn.py` (avec le profil `cable`) ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ bouton dans
   l'UI, plus de variables d'environnement.
5. **Supervision** : exposer `BleRelay.gattConnecte`/`authentifie`/`mtuNegocie`/
   `dernierErreur` dans l'UI Android (pastille Ãƒâ€šÃ‚Â« BLE OK Ãƒâ€šÃ‚Â»), et les `stats` du relais
   PC dans l'onglet Console.
6. **Choix d'exploitation** : documenter quand utiliser cÃƒÆ’Ã‚Â¢ble vs BLE (Ãƒâ€šÃ‚Â§9) et brancher
   le basculement automatique ÃƒÆ’Ã‚Â©ventuel (cÃƒÆ’Ã‚Â¢ble ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ BLE) dans `conn_watchdog.py` ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â projet
   futur, hors pÃƒÆ’Ã‚Â©rimÃƒÆ’Ã‚Â¨tre de cette livraison.

---

## 14. MÃƒÆ’Ã‚Â©mo des commandes

```powershell
# --- tÃƒÆ’Ã‚Â©lÃƒÆ’Ã‚Â©phone
& $adb shell am start-foreground-service -n com.astrarover.app/.BleRelay
& $adb logcat -s BleRelay
& $adb shell "cat /proc/net/tcp | grep 4A93"          # 19091 en ÃƒÆ’Ã‚Â©coute

# --- PC : relais BLE
py app\rover_ble_relay.py --phone <IP-TEL-TAILSCALE> --verbose
py app\rover_ble_relay.py --simulate --cmd ping --cmd status   # dÃƒÆ’Ã‚Â©mo sans matÃƒÆ’Ã‚Â©riel

# --- PC : client ÃƒÆ’Ã‚Â  travers le BLE
$env:ROVER_PORT='14243'; $env:ROVER_HOST='127.0.0.1'; py app\rover_app.py
py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd ping --cmd status --cmd "move 20 0 0" --cmd stop
py infra\pc\relay_check.py --host 127.0.0.1 --port 14243 --pings 30

# --- tests locaux du relais (sans matÃƒÆ’Ã‚Â©riel)
<<<<<<< Updated upstream
=======
py -3.12 %TEMP%\astra_rover\test_rover_ble_relay.py          # 48/48
py -3.12 -m py_compile app\rover_ble_relay.py
```
>>>>>>> Stashed changes
