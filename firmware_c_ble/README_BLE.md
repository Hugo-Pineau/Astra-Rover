# firmware_c_ble â€” variante BLE (ATT MTU 247) d'Astra-Rover

Copie de `../firmware_c` (firmware de rÃ©fÃ©rence, fix latence inclus) optimisÃ©e pour le
lien **BLE** :

```
PC  â”€â”€Tailscaleâ”€â”€â–º  tÃ©lÃ©phone (relais)  â”€â”€BLE (NUS)â”€â”€â–º  Rover (Pico W, CYW43439)
        TCP 4242                              GATT      src/ble.c
```

`../firmware_c` **n'est pas modifiÃ©** : cette variante est un dossier autonome
(build, tests, README propres). Le protocole texte (`auth`, `move`, `stop`, `tl ...`)
est **identique** : seule la couche de transport BLE change.

---

## 1. Ce qui change par rapport Ã  `firmware_c`

| Fichier | Changement | Pourquoi |
|---|---|---|
| `src/btstack_config.h` | `#define ATT_REQUEST_BUFFER_SIZE 247` | plafonne l'ATT MTU nÃ©gociÃ© Ã  247 (244 o utiles/notification) |
| `src/ble.c` | `l2cap_set_max_le_mtu(247)` au `ble_init()` + handler `ATT_EVENT_MTU_EXCHANGE_COMPLETE` + log du MTU | le PDU ATT de 247 o n'est pas tronquÃ© par L2CAP ; le MTU effectif est visible sur la console |
| `src/ble.c` | `ble_tx_pump()` fragmente via `ble_frag_chunk(MTU)` | 244 o/notification Ã  MTU 247 (20 o avant), reprise exacte aprÃ¨s `ERR_MEM` |
| `src/ble.c` | `gap_update_connection_parameters(6, 12, 0, 400)` Ã  la connexion + `gap_set_connection_parameter_range()` | demande un connection interval **7,5â€“15 ms** au master et accepte un intervalle court en esclave |
| `src/ble.c` | file TX `8 Ã— 256 o` (au lieu de `8 Ã— 160`) | une ligne longue (`status`, `scan`, `log`) tient dans **une** notification de 244 o |
| `src/ble.c` | lignes RX â†’ `net_handle_line_remote(line, SRC_BLE)` (au lieu de `cmd_handle_line`) | **rate-limit BLE** : mÃªme porte d'entrÃ©e que TCP/TLS (40 cmd/s, ring BLE dÃ©diÃ©) |
| `src/ble.c` | garde-fous de compilation `#if ATT_REQUEST_BUFFER_SIZE < BLE_ATT_MTU_MAX` / `ATT_DEFAULT_MTU != 23` | un MTU mal configurÃ© casse le build, pas le dÃ©bit sur le terrain |
| `src/ble_frag.c` / `src/ble_frag.h` | **nouveaux** : fragmentation pure (sans btstack, testable en host) | une seule vÃ©ritÃ© pour le dÃ©coupage TX, vÃ©rifiÃ©e par les tests |
| `src/net.c` | `send_line_all()` : porte **10 Hz** sur le BLE (`TL_PERIOD_BLE_US`), 20 Hz conservÃ© sur TCP/TLS/HTTP | le BLE est le seul canal bornÃ© en dÃ©bit |
| `src/net.c` | gÃ©nÃ©rateur `tl` extrait en `net_tl_tick()` (+ dÃ©claration dans `net.h`) | testable en host, comportement cible inchangÃ© (20 Hz) |
| `src/net.c` | commande `tlble [hz]` (1..20) + ligne `help` | ajuster la cadence BLE Ã  chaud sans recompiler |
| `src/net.c` | `flash`/`flashs` refusÃ©s sur BLE (`err no_ota_bt`) | l'OTA (~480 Ko) n'a rien Ã  faire sur un lien relayÃ© par tÃ©lÃ©phone |
| `src/net.c` | compteurs host `host_tl_*` | preuve 20 Hz TCP vs 10 Hz BLE dans les tests |
| `src/config.h` | section Â« canal BLE NUS Â» : `BLE_ATT_MTU_MAX`, `BLE_CONN_INTERVAL_*`, `BLE_TX_*`, `TL_PERIOD_US/BLE_US` | tous les rÃ©glages BLE au mÃªme endroit |
| `src/ble.h` | `ble_mtu()` + doc | diagnostic (`BLE: MTU negocie = 247`) |
| `src/ble_nus.gatt` | commentaire : le MTU ne se dÃ©clare pas dans un `.gatt` | Ã©vite la fausse piste Â« MTU dans le GATT Â» |
| `CMakeLists.txt` | `src/ble_frag.c` ajoutÃ© aux sources | â€” |
| `tests/` | `test_ble_frag.c`, `test_ble_channel.c`, stubs BLE dans `mock_stubs.c`, `run_tests.ps1` Ã©tendu | MTU 247, rate-limit BLE, 10 Hz BLE, OTA refusÃ©e |
| `build_ble.ps1` | **nouveau** : mÃªmes flags que `../firmware_c/build.ps1`, sortie dans `build_ble/` + contrÃ´le `< SLOT_B_MAX` | â€” |

**InchangÃ©** (exigences de sÃ©curitÃ© conservÃ©es) : auth token obligatoire sur BLE
(`auth <token>`), lockout anti-bruteforce partagÃ© TCP+BLE, `stop` **exemptÃ©** du
rate-limit, dead-man 500 ms, anti-rafale post-stop 150 ms, OTA rÃ©servÃ©e Ã  TCP/TLS.

---

## 2. ATT MTU 247 : comment c'est obtenu (btstack 1.6.2 du pico-sdk)

Le MTU n'est **pas** un paramÃ¨tre du `.gatt` (c'est de l'ATT/L2CAP). Dans la version de
btstack du SDK (`C:/pico-sdk/lib/btstack`, v1.6.2) :

- `ATT_DEFAULT_MTU` est un `#define ... 23` **en dur** dans `bluetooth.h` : le redÃ©finir
  dans `btstack_config.h` est Ã©crasÃ© â†’ fausse piste.
- Le seul levier officiel est `ATT_REQUEST_BUFFER_SIZE` (`hci.h`, `#ifndef`) qui borne
  `att_connection.max_mtu = min(l2cap_max_le_mtu(), ATT_REQUEST_BUFFER_SIZE)`, et la
  rÃ©ponse Ã  `ATT_EXCHANGE_MTU_REQUEST` vaut `min(MTU demandÃ© par le central, max_mtu)`.
- `l2cap_max_le_mtu()` vaut dÃ©jÃ  `HCI_ACL_PAYLOAD_SIZE - 4 = 1021` : aucun besoin de
  l'augmenter, et `ble_init()` pose `l2cap_set_max_le_mtu(247)` pour que le MTU L2CAP
  annoncÃ© corresponde exactement au PDU ATT maximum (247 o).

RÃ©sultat : `ATT_REQUEST_BUFFER_SIZE 247` â‡’ un central qui demande 247 (Android :
`gatt.requestMtu(247)`) **obtient 247** â‡’ **244 octets utiles** par notification
(`MTU - 3` octets d'en-tÃªte ATT). Un central qui reste Ã  23 (iOS qui ne nÃ©gocie pas)
garde 20 o : la fragmentation s'adapte automatiquement (`ble_frag_chunk()`).

VÃ©rification au boot sur la console USB :

```
BLE: NUS init, annonce "AstraRover" (6E400001-...) MTU cible 247
BLE: connecte con=0x0040 (interval demande 6-12 x1.25ms)
BLE: MTU negocie = 247 -> notifications de 244 o utiles
BLE: interval effectif 7.50 ms (latency 0, timeout 40 ms x10)
```

Si le central ne demande pas de MTU, la ligne `MTU negocie` n'apparaÃ®t pas (on reste
Ã  23/20 o) : c'est le premier point Ã  vÃ©rifier en cas de dÃ©bit faible.

---

## 3. DÃ©bit : besoin vs capacitÃ©

Besoin applicatif :

| Flux | Volume |
|---|---|
| commandes `move` 25 Hz (12 o) | ~0,3 Ko/s (ordre de grandeur) |
| ACK `ok move` (9 o) | ~0,2 Ko/s |
| tÃ©lÃ©mÃ©trie `tl` 10 Hz Ã— ~100 o | ~1,0 Ko/s (2,0 Ko/s si `tlble 20`) |
| rÃ©ponse `tl` + `ok` | ~0,5 Ko/s |
| **total** | **~1,5â€“2 Ko/s** |

CapacitÃ© BLE 4.2 (CYW43439, pas de 2M PHY), 1 notification par connection event :

| Connection interval | MTU 23 (20 o) | MTU 247 (244 o) |
|---|---|---|
| 7,5 ms | ~2,7 Ko/s | ~32 Ko/s |
| 15 ms | ~1,3 Ko/s | ~16 Ko/s |
| 30 ms | ~0,7 Ko/s | ~8 Ko/s |

Le contrÃ´leur peut envoyer plusieurs notifications par event (bornÃ© par
`MAX_NR_CONTROLLER_ACL_BUFFERS 3` et par les buffers du tÃ©lÃ©phone) : en pratique on
mesure **15â€“25 Ko/s** Ã  7,5â€“15 ms avec MTU 247, c'est-Ã -dire **Ã—5 Ã  Ã—15 la marge**
nÃ©cessaire. Ã€ MTU 23 (20 o/notification) le lien Ã©tait au bord de la saturation dÃ¨s
`tl` 20 Hz â€” d'oÃ¹ le MTU 247.

Ã€ noter : le CYW43 **partage la radio 2,4 GHz entre WiFi et BLE**. Si le WiFi travaille
en mÃªme temps (gros transfert, OTA), le dÃ©bit BLE baisse ; c'est acceptable pour
`~2 Ko/s` mais Ã  garder en tÃªte pour les mesures.

---

## 4. Connection interval : ce que fait le rover, ce que doit faire le tÃ©lÃ©phone

CÃ´tÃ© **rover (esclave)** :
- `gap_set_connection_parameter_range()` accepte 6..3200 Ã— 1,25 ms (donc 7,5 ms mini) ;
- Ã  chaque connexion, `gap_update_connection_parameters(con, 6, 12, 0, 400)` demande
  **7,5â€“15 ms**, latence 0, supervision timeout 4 s (HCI *LE Connection Update*).
- si le central refuse, le rover **reste** Ã  l'intervalle choisi par le central (log
  `BLE: connection update refuse (status 0x..)`) : rien ne casse.

CÃ´tÃ© **tÃ©lÃ©phone (master / relais)** â€” Ã  faire dans l'appli relais :

| Plateforme | Ã€ faire |
|---|---|
| Android | `gatt.requestMtu(247)` **puis** `gatt.requestConnectionPriority(CONNECTION_PRIORITY_HIGH)` (â‰ˆ11 ms) ; Ã©crire les commandes en **write without response** sur `6E400002-...` (la characteristic est `WRITE \| WRITE_WITHOUT_RESPONSE`), `enableNotifications` sur `6E400003-...` |
| iOS | `maximumWriteValueLength(for: .withoutResponse)` + `peripheral.readMaximumWriteValueLength` ; iOS impose **interval â‰¥ 15 ms** (Accessory Design Guidelines) : la demande 7,5 ms est refusÃ©e. Si le relais est un iPhone, mettre `BLE_CONN_INTERVAL_MIN` Ã  `12` dans `src/config.h` (15 ms) pour Ã©viter le refus. |

Le `hello` envoyÃ© par le rover Ã  la connexion doit Ãªtre suivi de `auth <token>` (mÃªme
rÃ¨gle que TCP : le canal est sniffable Ã  proximitÃ©). 5 Ã©checs â†’ lockout 60 s.

---

## 5. TÃ©lÃ©mÃ©trie et rate-limit

- **GÃ©nÃ©rateur** `tl` : 20 Hz en interne (`TL_PERIOD_US`, 50 ms), inchangÃ©.
- **Fan-out BLE** : sous-Ã©chantillonnÃ© Ã  **10 Hz** (`TL_PERIOD_BLE_US`, 100 ms) dans
  `send_line_all()`. TCP/TLS/HTTP gardent **20 Hz**.
- **Commande** `tlble <1..20>` : cadence BLE Ã  chaud (`tlble` seul affiche la valeur,
  `tlble 20` = plein dÃ©bit si le lien le supporte). RefusÃ©e hors 1..20 (`err bad_args`).
- **Rate-limit BLE** : les lignes RX passent par `net_handle_line_remote(SRC_BLE)` â†’
  `RATE_MAX_PER_S = 40` commandes/s, ring **sÃ©parÃ©** de TCP et TLS. Au-delÃ  :
  `err rate`. `stop` reste **toujours** exÃ©cutÃ© (exemptÃ©, comme sur TCP/TLS).
- **OTA** : `flash`/`flashs` sur BLE â†’ `err no_ota_bt` (le binaire passe par TCP 4242 /
  TLS 4243, protocol inchangÃ©).

---

## 6. Build

```powershell
cd github\firmware_c_ble
powershell -ExecutionPolicy Bypass -File build_ble.ps1
# ou, Ã  la main (mÃªmes flags que ../firmware_c/build.ps1) :
#   cmake -G Ninja -B build_ble -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk ^
#         -DPICO_NO_PICOTOOL=1 -DPICO_STDIO_USB=ON -DPICO_STDIO_UART=OFF ^
#         -DCMAKE_BUILD_TYPE=Release      (-> MinSizeRel effectif, voir CMakeLists.txt)
#   ninja -C build_ble rover_fw.elf
```

> `build.ps1` a Ã©tÃ© copiÃ© **tel quel** depuis `firmware_c` : il pointe encore sur un
> ancien chemin (`_work/p-logbox/firmware_c`) et Ã©crirait dans `build/`. Le point
> d'entrÃ©e de cette variante est **`build_ble.ps1`** (mÃªmes flags, sortie dans
> `build_ble/`, contrÃ´le de taille `< SLOT_B_MAX`).

RÃ©sultat mesurÃ© (2026-12-09, arm-none-eabi 15.2.1, cmake 4.5.1, ninja 1.12.1) :

| Artefact | Taille | Contrainte |
|---|---|---|
| `build_ble/rover_fw.bin` | **495 480 o** | < `SLOT_B_MAX` 0x7F000 = **520 192 o** (marge 24 712 o) |
| `build_ble/rover_fw.uf2` | 991 232 o (1936 blocs) | `make_uf2.py --check` : **VALIDE** |
| `size` | text 495 480 / bss 138 652 | â€” |

> `ROVER_TLS=ON` + `ROVER_BLE=ON` dÃ©passe `SLOT_B_MAX` (dÃ©jÃ  vrai pour `firmware_c`) :
> garder le BLE **ou** le TLS, pas les deux.

## 7. Tests host (Windows, gcc mingw, sans Pico)

```powershell
powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1
```

| Test | VÃ©rifie |
|---|---|
| `test_net_ratelimit` (31 OK) | non-rÃ©gression TCP : `stop` jamais rate-limitÃ©, 25 move/s acceptÃ©s, anti-rafale |
| `test_motors_deadman` (15 OK) | non-rÃ©gression dead-man 500 ms / rampe |
| `test_ble_frag` (33 OK) | **MTU 247 â†’ morceaux de 244 o** (et pas 20), MTU 23 â†’ 20 o, borne Ã  244 mÃªme si le central demande 517, concatÃ©nation sans perte |
| `test_ble_channel` (33 OK) | **rate-limit BLE** 40/s + `stop` exemptÃ© + ring sÃ©parÃ© du TCP, **tÃ©lÃ©mÃ©trie 10 Hz BLE / 20 Hz TCP**, `tlble`, auth BLE, `err no_ota_bt` |

---

## 8. Flasher

1. **USB / UF2 (recommandÃ©)** : maintenir **BOOTSEL**, brancher le Pico W, puis copier
   `build_ble/rover_fw.uf2` sur le disque `RPI-RP2`. Le `.uf2` est dÃ©jÃ  validÃ©
   (`make_uf2.py --check`).
2. **OTA par TCP 4242** : protocole identique Ã  `firmware_c`
   (`flash <len>` ou `flashs <len> <sig>` + binaire + `reboot`) ; outil `../ota_flash.py`.
   L'OTA **n'est pas** disponible par BLE (`err no_ota_bt`).
3. **Retour arriÃ¨re** : re-flasher le `.uf2` de `firmware_c`
   (`../firmware_c/build_fixlat/rover_fw.uf2`) ou le backup
   `_backup_firmware_pre_ble_20261209/`. Le layout flash (config 0x1F0000, TLV BLE
   0x1F1000, black box 0x1E0000, mÃ©ta OTA 0x1FE000/0x1FF000) est **identique**.

Console : `PICO_STDIO_USB` â†’ port COM (`115200` non nÃ©cessaire, CDC). Les lignes
`BLE: ...` sont le premier diagnostic (MTU, interval, dÃ©connexions).

---

## 9. Ce qui n'est PAS dans cette variante

- Pas de 2M PHY (le CYW43439 du Pico W ne le supporte pas) : le dÃ©bit vient du MTU,
  pas de la couche physique.
- Pas de bonding/association obligatoire : `sm_set_io_capabilities(NO_INPUT_NO_OUTPUT)`
  (Just Works) comme avant ; l'authentification applicative reste le token.
- Pas de OTA BLE, pas de canal supplÃ©mentaire : le service NUS d'origine
  (`6E400001-B5A3-F393-E0A9-E50E24DCCA9E`) est conservÃ© Ã  l'identique, donc les clients
  BLE existants (`../client_ble.py`) continuent de fonctionner â€” il leur suffit de
  demander le MTU 247 pour profiter des 244 o/notification.
