# firmware_c_ble — variante BLE (ATT MTU 247) d'Astra-Rover

Copie de `../firmware_c` (firmware de référence, fix latence inclus) optimisée pour le
lien **BLE** :

```
PC  ──Tailscale──►  téléphone (relais)  ──BLE (NUS)──►  Rover (Pico W, CYW43439)
        TCP 4242                              GATT      src/ble.c
```

`../firmware_c` **n'est pas modifié** : cette variante est un dossier autonome
(build, tests, README propres). Le protocole texte (`auth`, `move`, `stop`, `tl ...`)
est **identique** : seule la couche de transport BLE change.

---

## 1. Ce qui change par rapport à `firmware_c`

| Fichier | Changement | Pourquoi |
|---|---|---|
| `src/btstack_config.h` | `#define ATT_REQUEST_BUFFER_SIZE 247` | plafonne l'ATT MTU négocié à 247 (244 o utiles/notification) |
| `src/ble.c` | `l2cap_set_max_le_mtu(247)` au `ble_init()` + handler `ATT_EVENT_MTU_EXCHANGE_COMPLETE` + log du MTU | le PDU ATT de 247 o n'est pas tronqué par L2CAP ; le MTU effectif est visible sur la console |
| `src/ble.c` | `ble_tx_pump()` fragmente via `ble_frag_chunk(MTU)` | 244 o/notification à MTU 247 (20 o avant), reprise exacte après `ERR_MEM` |
| `src/ble.c` | `gap_update_connection_parameters(6, 12, 0, 400)` à la connexion + `gap_set_connection_parameter_range()` | demande un connection interval **7,5–15 ms** au master et accepte un intervalle court en esclave |
| `src/ble.c` | file TX `8 × 256 o` (au lieu de `8 × 160`) | une ligne longue (`status`, `scan`, `log`) tient dans **une** notification de 244 o |
| `src/ble.c` | lignes RX → `net_handle_line_remote(line, SRC_BLE)` (au lieu de `cmd_handle_line`) | **rate-limit BLE** : même porte d'entrée que TCP/TLS (40 cmd/s, ring BLE dédié) |
| `src/ble.c` | garde-fous de compilation `#if ATT_REQUEST_BUFFER_SIZE < BLE_ATT_MTU_MAX` / `ATT_DEFAULT_MTU != 23` | un MTU mal configuré casse le build, pas le débit sur le terrain |
| `src/ble_frag.c` / `src/ble_frag.h` | **nouveaux** : fragmentation pure (sans btstack, testable en host) | une seule vérité pour le découpage TX, vérifiée par les tests |
| `src/net.c` | `send_line_all()` : porte **10 Hz** sur le BLE (`TL_PERIOD_BLE_US`), 20 Hz conservé sur TCP/TLS/HTTP | le BLE est le seul canal borné en débit |
| `src/net.c` | générateur `tl` extrait en `net_tl_tick()` (+ déclaration dans `net.h`) | testable en host, comportement cible inchangé (20 Hz) |
| `src/net.c` | commande `tlble [hz]` (1..20) + ligne `help` | ajuster la cadence BLE à chaud sans recompiler |
| `src/net.c` | `flash`/`flashs` refusés sur BLE (`err no_ota_bt`) | l'OTA (~480 Ko) n'a rien à faire sur un lien relayé par téléphone |
| `src/net.c` | compteurs host `host_tl_*` | preuve 20 Hz TCP vs 10 Hz BLE dans les tests |
| `src/config.h` | section « canal BLE NUS » : `BLE_ATT_MTU_MAX`, `BLE_CONN_INTERVAL_*`, `BLE_TX_*`, `TL_PERIOD_US/BLE_US` | tous les réglages BLE au même endroit |
| `src/ble.h` | `ble_mtu()` + doc | diagnostic (`BLE: MTU negocie = 247`) |
| `src/ble_nus.gatt` | commentaire : le MTU ne se déclare pas dans un `.gatt` | évite la fausse piste « MTU dans le GATT » |
| `CMakeLists.txt` | `src/ble_frag.c` ajouté aux sources | — |
| `tests/` | `test_ble_frag.c`, `test_ble_channel.c`, stubs BLE dans `mock_stubs.c`, `run_tests.ps1` étendu | MTU 247, rate-limit BLE, 10 Hz BLE, OTA refusée |
| `build_ble.ps1` | **nouveau** : mêmes flags que `../firmware_c/build.ps1`, sortie dans `build_ble/` + contrôle `< SLOT_B_MAX` | — |

**Inchangé** (exigences de sécurité conservées) : auth token obligatoire sur BLE
(`auth <token>`), lockout anti-bruteforce partagé TCP+BLE, `stop` **exempté** du
rate-limit, dead-man 500 ms, anti-rafale post-stop 150 ms, OTA réservée à TCP/TLS.

---

## 2. ATT MTU 247 : comment c'est obtenu (btstack 1.6.2 du pico-sdk)

Le MTU n'est **pas** un paramètre du `.gatt` (c'est de l'ATT/L2CAP). Dans la version de
btstack du SDK (`C:/pico-sdk/lib/btstack`, v1.6.2) :

- `ATT_DEFAULT_MTU` est un `#define ... 23` **en dur** dans `bluetooth.h` : le redéfinir
  dans `btstack_config.h` est écrasé → fausse piste.
- Le seul levier officiel est `ATT_REQUEST_BUFFER_SIZE` (`hci.h`, `#ifndef`) qui borne
  `att_connection.max_mtu = min(l2cap_max_le_mtu(), ATT_REQUEST_BUFFER_SIZE)`, et la
  réponse à `ATT_EXCHANGE_MTU_REQUEST` vaut `min(MTU demandé par le central, max_mtu)`.
- `l2cap_max_le_mtu()` vaut déjà `HCI_ACL_PAYLOAD_SIZE - 4 = 1021` : aucun besoin de
  l'augmenter, et `ble_init()` pose `l2cap_set_max_le_mtu(247)` pour que le MTU L2CAP
  annoncé corresponde exactement au PDU ATT maximum (247 o).

Résultat : `ATT_REQUEST_BUFFER_SIZE 247` ⇒ un central qui demande 247 (Android :
`gatt.requestMtu(247)`) **obtient 247** ⇒ **244 octets utiles** par notification
(`MTU - 3` octets d'en-tête ATT). Un central qui reste à 23 (iOS qui ne négocie pas)
garde 20 o : la fragmentation s'adapte automatiquement (`ble_frag_chunk()`).

Vérification au boot sur la console USB :

```
BLE: NUS init, annonce "AstraRover" (6E400001-...) MTU cible 247
BLE: connecte con=0x0040 (interval demande 6-12 x1.25ms)
BLE: MTU negocie = 247 -> notifications de 244 o utiles
BLE: interval effectif 7.50 ms (latency 0, timeout 40 ms x10)
```

Si le central ne demande pas de MTU, la ligne `MTU negocie` n'apparaît pas (on reste
à 23/20 o) : c'est le premier point à vérifier en cas de débit faible.

---

## 3. Débit : besoin vs capacité

Besoin applicatif :

| Flux | Volume |
|---|---|
| commandes `move` 25 Hz (12 o) | ~0,3 Ko/s (ordre de grandeur) |
| ACK `ok move` (9 o) | ~0,2 Ko/s |
| télémétrie `tl` 10 Hz × ~100 o | ~1,0 Ko/s (2,0 Ko/s si `tlble 20`) |
| réponse `tl` + `ok` | ~0,5 Ko/s |
| **total** | **~1,5–2 Ko/s** |

Capacité BLE 4.2 (CYW43439, pas de 2M PHY), 1 notification par connection event :

| Connection interval | MTU 23 (20 o) | MTU 247 (244 o) |
|---|---|---|
| 7,5 ms | ~2,7 Ko/s | ~32 Ko/s |
| 15 ms | ~1,3 Ko/s | ~16 Ko/s |
| 30 ms | ~0,7 Ko/s | ~8 Ko/s |

Le contrôleur peut envoyer plusieurs notifications par event (borné par
`MAX_NR_CONTROLLER_ACL_BUFFERS 3` et par les buffers du téléphone) : en pratique on
mesure **15–25 Ko/s** à 7,5–15 ms avec MTU 247, c'est-à-dire **×5 à ×15 la marge**
nécessaire. À MTU 23 (20 o/notification) le lien était au bord de la saturation dès
`tl` 20 Hz — d'où le MTU 247.

À noter : le CYW43 **partage la radio 2,4 GHz entre WiFi et BLE**. Si le WiFi travaille
en même temps (gros transfert, OTA), le débit BLE baisse ; c'est acceptable pour
`~2 Ko/s` mais à garder en tête pour les mesures.

---

## 4. Connection interval : ce que fait le rover, ce que doit faire le téléphone

Côté **rover (esclave)** :
- `gap_set_connection_parameter_range()` accepte 6..3200 × 1,25 ms (donc 7,5 ms mini) ;
- à chaque connexion, `gap_update_connection_parameters(con, 6, 12, 0, 400)` demande
  **7,5–15 ms**, latence 0, supervision timeout 4 s (HCI *LE Connection Update*).
- si le central refuse, le rover **reste** à l'intervalle choisi par le central (log
  `BLE: connection update refuse (status 0x..)`) : rien ne casse.

Côté **téléphone (master / relais)** — à faire dans l'appli relais :

| Plateforme | À faire |
|---|---|
| Android | `gatt.requestMtu(247)` **puis** `gatt.requestConnectionPriority(CONNECTION_PRIORITY_HIGH)` (≈11 ms) ; écrire les commandes en **write without response** sur `6E400002-...` (la characteristic est `WRITE \| WRITE_WITHOUT_RESPONSE`), `enableNotifications` sur `6E400003-...` |
| iOS | `maximumWriteValueLength(for: .withoutResponse)` + `peripheral.readMaximumWriteValueLength` ; iOS impose **interval ≥ 15 ms** (Accessory Design Guidelines) : la demande 7,5 ms est refusée. Si le relais est un iPhone, mettre `BLE_CONN_INTERVAL_MIN` à `12` dans `src/config.h` (15 ms) pour éviter le refus. |

Le `hello` envoyé par le rover à la connexion doit être suivi de `auth <token>` (même
règle que TCP : le canal est sniffable à proximité). 5 échecs → lockout 60 s.

---

## 5. Télémétrie et rate-limit

- **Générateur** `tl` : 20 Hz en interne (`TL_PERIOD_US`, 50 ms), inchangé.
- **Fan-out BLE** : sous-échantillonné à **10 Hz** (`TL_PERIOD_BLE_US`, 100 ms) dans
  `send_line_all()`. TCP/TLS/HTTP gardent **20 Hz**.
- **Commande** `tlble <1..20>` : cadence BLE à chaud (`tlble` seul affiche la valeur,
  `tlble 20` = plein débit si le lien le supporte). Refusée hors 1..20 (`err bad_args`).
- **Rate-limit BLE** : les lignes RX passent par `net_handle_line_remote(SRC_BLE)` →
  `RATE_MAX_PER_S = 40` commandes/s, ring **séparé** de TCP et TLS. Au-delà :
  `err rate`. `stop` reste **toujours** exécuté (exempté, comme sur TCP/TLS).
- **OTA** : `flash`/`flashs` sur BLE → `err no_ota_bt` (le binaire passe par TCP 4242 /
  TLS 4243, protocol inchangé).

---

## 6. Build

```powershell
cd github\firmware_c_ble
powershell -ExecutionPolicy Bypass -File build_ble.ps1
# ou, à la main (mêmes flags que ../firmware_c/build.ps1) :
#   cmake -G Ninja -B build_ble -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk ^
#         -DPICO_NO_PICOTOOL=1 -DPICO_STDIO_USB=ON -DPICO_STDIO_UART=OFF ^
#         -DCMAKE_BUILD_TYPE=Release      (-> MinSizeRel effectif, voir CMakeLists.txt)
#   ninja -C build_ble rover_fw.elf
```

> `build.ps1` a été copié **tel quel** depuis `firmware_c` : il pointe encore sur un
> ancien chemin (`_work/p-logbox/firmware_c`) et écrirait dans `build/`. Le point
> d'entrée de cette variante est **`build_ble.ps1`** (mêmes flags, sortie dans
> `build_ble/`, contrôle de taille `< SLOT_B_MAX`).

Résultat mesuré (2026-12-09, arm-none-eabi 15.2.1, cmake 4.5.1, ninja 1.12.1) :

| Artefact | Taille | Contrainte |
|---|---|---|
| `build_ble/rover_fw.bin` | **495 480 o** | < `SLOT_B_MAX` 0x7F000 = **520 192 o** (marge 24 712 o) |
| `build_ble/rover_fw.uf2` | 991 232 o (1936 blocs) | `make_uf2.py --check` : **VALIDE** |
| `size` | text 495 480 / bss 138 652 | — |

> `ROVER_TLS=ON` + `ROVER_BLE=ON` dépasse `SLOT_B_MAX` (déjà vrai pour `firmware_c`) :
> garder le BLE **ou** le TLS, pas les deux.

## 7. Tests host (Windows, gcc mingw, sans Pico)

```powershell
powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1
```

| Test | Vérifie |
|---|---|
| `test_net_ratelimit` (31 OK) | non-régression TCP : `stop` jamais rate-limité, 25 move/s acceptés, anti-rafale |
| `test_motors_deadman` (15 OK) | non-régression dead-man 500 ms / rampe |
| `test_ble_frag` (33 OK) | **MTU 247 → morceaux de 244 o** (et pas 20), MTU 23 → 20 o, borne à 244 même si le central demande 517, concaténation sans perte |
| `test_ble_channel` (33 OK) | **rate-limit BLE** 40/s + `stop` exempté + ring séparé du TCP, **télémétrie 10 Hz BLE / 20 Hz TCP**, `tlble`, auth BLE, `err no_ota_bt` |

---

## 8. Flasher

1. **USB / UF2 (recommandé)** : maintenir **BOOTSEL**, brancher le Pico W, puis copier
   `build_ble/rover_fw.uf2` sur le disque `RPI-RP2`. Le `.uf2` est déjà validé
   (`make_uf2.py --check`).
2. **OTA par TCP 4242** : protocole identique à `firmware_c`
   (`flash <len>` ou `flashs <len> <sig>` + binaire + `reboot`) ; outil `../ota_flash.py`.
   L'OTA **n'est pas** disponible par BLE (`err no_ota_bt`).
3. **Retour arrière** : re-flasher le `.uf2` de `firmware_c`
   (`../firmware_c/build_fixlat/rover_fw.uf2`) ou le backup
   `_backup_firmware_pre_ble_20261209/`. Le layout flash (config 0x1F0000, TLV BLE
   0x1F1000, black box 0x1E0000, méta OTA 0x1FE000/0x1FF000) est **identique**.

Console : `PICO_STDIO_USB` → port COM (`115200` non nécessaire, CDC). Les lignes
`BLE: ...` sont le premier diagnostic (MTU, interval, déconnexions).

---

## 9. Ce qui n'est PAS dans cette variante

- Pas de 2M PHY (le CYW43439 du Pico W ne le supporte pas) : le débit vient du MTU,
  pas de la couche physique.
- Pas de bonding/association obligatoire : `sm_set_io_capabilities(NO_INPUT_NO_OUTPUT)`
  (Just Works) comme avant ; l'authentification applicative reste le token.
- Pas de OTA BLE, pas de canal supplémentaire : le service NUS d'origine
  (`6E400001-B5A3-F393-E0A9-E50E24DCCA9E`) est conservé à l'identique, donc les clients
  BLE existants (`../client_ble.py`) continuent de fonctionner — il leur suffit de
  demander le MTU 247 pour profiter des 244 o/notification.
