# RAPPORT TLS â€” `_work/q-tls/` (canal de contrÃ´le chiffrÃ© optionnel, port 4243)

Projet : Rover Astra, firmware C, Pico W (RP2040 + CYW43), pico-sdk 2.1.1 (`C:/pico-sdk`),
build Ninja, MinSizeRel par dÃ©faut (`ROVER_BUILD_TYPE`). Copie isolÃ©e de `integration/`
(build 1411) : `projet-rover/`, `integration/` et les autres `_work/q-*` n'ont PAS Ã©tÃ© touchÃ©s.
Rien n'a Ã©tÃ© flashÃ©.

Objectif : le token transite en clair sur le relais VPS public (frp tcp 4242) â†’ canal TLS
optionnel **Ã  cÃ´tÃ©** de 4242 (4242 plain jamais remplacÃ© : compat OTA frp + appli).

---

## 1. Fichiers modifiÃ©s / ajoutÃ©s

| Fichier | Quoi |
|---|---|
| `firmware_c/CMakeLists.txt` | **option `ROVER_TLS` (OFF par dÃ©faut)** ; si ON : `src/tls.c` + liens `pico_lwip_mbedtls pico_mbedtls` + `-DROVER_TLS=1`, et `PICO_MBEDTLS_CONFIG_FILE` pointÃ© sur `src/mbedtls_config.h` (posÃ© avant `pico_sdk_init()`) |
| `firmware_c/src/config.h` | ajout de `#define TLS_PORT 4243` + commentaire (seul diff vs integration, vÃ©rifiÃ© par fc) |
| `firmware_c/src/lwipopts.h` | bloc `#if ROVER_TLS` : `LWIP_ALTCP=1`, `LWIP_ALTCP_TLS=1`, `LWIP_ALTCP_TLS_MBEDTLS=1` (altcp core dÃ©jÃ  compilÃ© via `pico_lwip_core`) |
| `firmware_c/src/mbedtls_config.h` | **NOUVEAU** : config mbedTLS 2.28.8 minimale â€” TLS 1.2 serveur, ECDHE-ECDSA-AES128-GCM-SHA256, ECP P-256, X509/PK parse DER, AES+GCM, SHA256, entropy hardware alt (`mbedtls_hardware_poll` = pico_rand), buffers SSL 2Ã—2048 o, `MBEDTLS_SSL_CLI_C`+`MBEDTLS_HAVE_TIME` (requis par altcp_tls_mbedtls.c), `<limits.h>` inclu depuis la config |
| `firmware_c/src/tls.h` / `tls.c` | **NOUVEAU** : serveur TLS 4243 (altcp_tls) â€” listener `altcp_tls_new`/`altcp_bind`/`altcp_listen_with_backlog_and_err`, accept/recv/err callbacks, fifo TX 8Ã—160 (jamais d'`altcp_write` en callback), `tls_poll()` (boucle principale : flush, drop auth, zombie 60 s, staging OTA), `tls_send_line`/`tls_is_connected` |
| `firmware_c/src/tls_cert.h` | **NOUVEAU, GÃ‰NÃ‰RÃ‰** par `tools/gen_cert.py` : `tls_cert_der[]` (412 o) + `tls_key_der[]` (121 o), cert auto-signÃ© CN=astra-rover, ECDSA P-256, sha256WithECDSAEncryption, 10 ans, **DER embarquÃ©** (pas de PEM/base64 â†’ flash Ã©conomisÃ©e) |
| `firmware_c/src/net.h` | `SRC_TLS=3` (+`NB_SRC=4`), dÃ©clarations `net_handle_line_remote`, `net_req_ota_pending`, `net_tls_reset/consume_drop/accepted` |
| `firmware_c/src/net.c` | `auth_ok[]/req_drop[]` â†’ `[NB_SRC]` ; ring rate-limit `[3]` (idx TCP/BLE/TLS) ; `net_handle_line_remote()` (rate-limit + `cmd_handle_line`) utilisÃ© par `handle_line_tcp` **et** tls.c â†’ **rate-limit/lockout partagÃ©s** ; branches `SRC_TLS` dans `send_line`/`send_line_all`/`net_any_client` (toutes `#if ROVER_TLS`) ; `tls_poll()` appelÃ© dans `serveur_tcp()` Ã  cÃ´tÃ© de `ble_poll()` ; `host_test_reset_state` â†’ `NB_SRC` ; 1 ligne `help` mise Ã  jour |
| `firmware_c/src/main.c` | `#include "tls.h"` + `tls_srv_init()` aprÃ¨s `ble_init()` (guard `#if ROVER_TLS`) |
| `firmware_c/tools/gen_cert.py` | **NOUVEAU** : gÃ©nÃ¨re `src/tls_cert.h` (DER) + `astra-rover-cert.pem`/`astra-rover-key.pem`. Moteur **openssl.exe** si trouvÃ© (PATH/anaconda, avec `OPENSSL_CONF` corrigÃ©), sinon **Python pur** (stdlib) : ECDSA P-256 maison (RFC6979) + encodage DER/X.509 maison. `--force-pure-python` pour tester le moteur pur |
| `firmware_c/tools/selftest_gen_cert.py` | **NOUVEAU** : valide les 2 moteurs (serveur ssl local + vÃ©rification chaÃ®ne avec le cert comme cacert) |
| `client_pc.py` | **`--tls`** (port 4243 par dÃ©faut) + **`--cacert FICHIER`** : `ssl.wrap_socket` stdlib ; avec `--cacert` â†’ `CERT_REQUIRED` sur la chaÃ®ne (check_hostname off, CN=astra-rover, connexion par IP) ; sans â†’ `CERT_NONE` + **warning clair MITM** ; `minimum_version=TLSv1_2` |
| `tests/test_tls_local.py` | **NOUVEAU** : serveur TLS python local (TLS 1.2 only, comme le firmware) + `client_pc.py --tls` en subprocess |
| `tests_host/test_tls_host.c`, `tests_host/wifi_stubs.c` | **NOUVEAU** : test host du vrai `net.c` compilÃ© `-DHOST_TEST -DROVER_TLS=1` (stubs tls.c) |
| `firmware_c/README.md` | doc canal TLS 4243 + options de build |
| `firmware_c/src/sensors.c`, `sensors.h` | **INCHANGÃ‰S** (voir Â§6) |

Layout flash OTA inchangÃ© (XIPB, SLOT_*, META_*, OTA_MAGIC, SLOT_B_MAX) ; secteurs data
inchangÃ©s. Le module ultrason (SRF05/servo/pinscan/scan*/anti-collision) n'a pas Ã©tÃ© touchÃ©.

---

## 2. Protocole sur 4243 (identique Ã  4242)

Lignes texte `\n`, banniÃ¨re `hello`, **1re ligne `auth <token>` obligatoire** â†’ `ok auth`
sinon `err auth` + drop (5 Ã©checs â†’ `err lockout <s>` 60 s, **partagÃ© TCP/TLS/BLE**, survit
aux dÃ©connexions), rate-limit 20 cmd/s **par canal** (`err rate`), toutes les commandes
(`ping/stop/speed/move/mot/telemetry/imu/dist/scan*/odo/go/turn/log*/rec/play/macro*/
set/get/conf/wifi/settoken/diag/status/time/stall/flash/reboot/bootloader`) passent par le
mÃªme `handle_line` (`cmd_handle_line(line, SRC_TLS)`) : rÃ©ponses routÃ©es vers la fifo TLS
(`send_line` sticky), tÃ©lÃ©mÃ©trie `tl` en fan-out si TLS connectÃ©+auth (`send_line_all`),
OTA binaire supportÃ© (staging `ota_pre` cÃ´tÃ© tls.c + `ota_mode`/`ota_feed`). Client :
`python client_pc.py --host H --tls [--cacert firmware_c/tools/astra-rover-cert.pem] --cmd "ping"`.

Handshake mbedTLS en NO_SYS=1, mÃªme pattern que lwIP : `mbedtls_ssl_handshake()` est appelÃ©
par altcp_tls dans le callback recv (paquets pompÃ©s par `cyw43_arch_poll()`), plus
`altcp_poll(conn, NULL, 4)` enregistre le poll lower (flush sortie SSL toutes les 2 s via
`sys_check_timeouts`). Aucun busy-wait bloquant dans un callback (fifo TX + `tls_poll()`
dans la boucle principale, comme 4242).

---

## 3. Builds et tailles mesurÃ©es (matrice)

Build : `cmake -B <dir> -G Ninja -DCMAKE_TOOLCHAIN_FILE=C:/pico-sdk/cmake/preload/toolchains/pico_arm_cortex_m0plus_gcc.cmake -DPICO_BOARD=pico_w -DCMAKE_C_COMPILER=C:/tools/armgcc/bin/arm-none-eabi-gcc.exe -DCMAKE_MAKE_PROGRAM=C:/tools/ninja/ninja.exe [options]` puis `cmake --build <dir>` ; `arm-none-eabi-objcopy -O binary` + `python make_uf2.py --from-bin` + `--check`.
`SLOT_B_MAX = 0x7F000 = 520 192 o`.

| Build (dossier) | ROVER_BLE | ROVER_TLS | `rover_fw.bin` | vs SLOT_B_MAX | UF2 | warnings |
|---|---|---|---|---|---|---|
| `build` (dÃ©faut) | ON | **OFF** | **484 000 o** | âœ… marge 36 192 o | 1891 blocs VALIDE | 7, tous prÃ©-existants (3 sensors.c, 3 motors.c:133-135, 1 btstack hci.c) |
| `build-noble` | OFF | OFF | 424 872 o | âœ… marge 95 320 o | 1660 blocs VALIDE | 6 prÃ©-existants |
| `build-tls` | ON | ON | **543 216 o** | âŒ **dÃ©passe de 23 024 o** | 2122 blocs VALIDE | +6 SDK (altcp_tls_mbedtls.c) |
| `build-tls-noble` | OFF | **ON** | **484 088 o** | âœ… **marge 36 104 o** | 1891 blocs VALIDE | 12 = 6 prÃ©-existants + 6 SDK altcp_tls_mbedtls.c ; **0 dans tls.c/net.c/main.c** |

- **CoÃ»t TLS mesurÃ© : +59 216 o (~58 Ko)** (543 216âˆ’484 000 = 484 088âˆ’424 872), bien sous
  l'estimation 150-250 Ko grÃ¢ce Ã  la config mbedTLS minimale (ECDSA P-256, pas de RSA/TLS1.3/
  PEM, buffers 2Ã—2 Ko, `-Os` + `--gc-sections`). altcp_tls_mbedtls.c + mbedTLS compilent sans
  erreur ; `nm` : aucun symbole TLS/mbedtls dans le build par dÃ©faut (ROVER_TLS=OFF = 0 Ko).
- **Conclusion taille (attendue, confirmÃ©e)** : TLS ne tient PAS dans le slot OTA avec BLE ON
  (543 216 > 520 192 â†’ `flash <len>` refuserait toute image et le slot A dÃ©borderait).
  **Le seul build TLS livrable OTA est `-DROVER_TLS=ON -DROVER_BLE=OFF` (484 088 o âœ…)**.
  `-DROVER_TLS=ON` compile dans tous les cas (y compris BLE ON) mais n'est pas dÃ©ployable.
- RAM (bss) : 144 696 o en build-tls-noble vs 137 708 en dÃ©faut (+6 988 o) ; handshake
  transient ~10-15 Ko sur le tas newlib (mbedTLS hors heap lwIP, `MEM_SIZE` inchangÃ© 6000).
  Fonctions flash critiques toujours en RAM (nm build-tls-noble) : `core1_spin` 0x200000e0,
  `flash_range_erase` 0x20000514, `flash_range_program` 0x2000058c, `ota_apply_run` 0x20000194.

---

## 4. Tests effectuÃ©s (chiffres)

1. `python firmware_c/tools/selftest_gen_cert.py` â†’ **OK** : les 2 moteurs gÃ©nÃ¨rent un cert
   acceptÃ© par `ssl` python (serveur local TLS + client vÃ©rifiant la chaÃ®ne avec le cert
   comme cacert). openssl : cert DER **412 o**, clÃ© **121 o** ; python pur : cert **363 o**.
2. `python tests/test_tls_local.py` â†’ **OK** : `client_pc.py --host 127.0.0.1 --tls --cacert â€¦
   --cmd ping` contre un serveur TLS python **TLS 1.2 only** (comme le firmware) :
   `TLS etabli : TLSv1.2 / ECDHE-ECDSA-AES256-GCM-SHA384`, `ok auth`, `pong` ; sans `--cacert`
   â†’ warning MITM + connexion OK (CERT_NONE) ; client **plain** sur le port TLS â†’ refusÃ© ;
   idem avec le cert du moteur python pur. (Le firmware nÃ©gocie AES128-GCM-SHA256, le
   serveur python de test a choisi la variante SHA384 â€” les deux sont ECDHE-ECDSA.)
3. `tests_host/test_tls_host.exe` (vrai `net.c` compilÃ© `-DHOST_TEST -DROVER_TLS=1`, stubs tls.c)
   â†’ **21 checks, 0 Ã©chec** : routage `SRC_TLS` (fifo TLS, pas TCP), 5 Ã©checs â†’ `err lockout 60`
   + `req_drop[SRC_TLS]`, **lockout partagÃ©** (bon token TCP refusÃ© pendant le lockout TLS),
   `ok auth` puis `pong` en TLS, rate-limit 20/s avec ring sÃ©parÃ© (25 ping â†’ 19 pong + 6
   `err rate`, levÃ© aprÃ¨s 1,1 s ; ring TCP intact), `send_line_all` â†’ fifo TLS si auth,
   `net_any_client()` voit TLS, `net_req_ota_pending()` aprÃ¨s `flash <len>` sur TLS.
4. RÃ©gression : suite existante `_work/tests-host/suites/secu/test_secu_real.c` recompilÃ©e
   contre **mon** `net.c` (ROVER_TLS=0) â†’ **37 checks, 0 Ã©chec** (1 bug documentÃ©, prÃ©-existant).
5. Builds 4/4 OK (rc=0), UF2 `--check` VALIDE Ã—4, tailles ci-dessus (`size`/`nm`/fichier .bin).

---

## 5. Recommandation de dÃ©ploiement

Le token transite aujourd'hui en clair PCâ†’VPS (frp tcp 4242). Deux options :

- **Option A â€” recommandÃ©e (0 Ko sur le rover, TLS de bout en bout Internet)** : chiffrer
  **au niveau du relais VPS** : frp `xtcp` avec `encryption=true, compression=true` entre
  frps et frpc (le flux est chiffrÃ© sur Internet), **ou** terminaison TLS sur le VPS
  (stunnel/nginx en frontal de frps:4242, cert Let's Encrypt). Le token reste en clair
  uniquement sur le dernier hop frpcâ†’tÃ©lÃ©phoneâ†’rover, en WiFi WPA2 local. Aucun changement
  firmware, build 1411 (484 000 o) dÃ©ployable tel quel, BLE conservÃ©.
- **Option B â€” TLS embarquÃ© sur le rover** : build `-DROVER_TLS=ON -DROVER_BLE=OFF`
  (484 088 o, marge 36 104 o), frps expose aussi le 4243, client
  `client_pc.py --tls --cacert firmware_c/tools/astra-rover-cert.pem`. Compromis : on perd
  le canal de secours BLE, et le cert est **auto-signÃ© avec la clÃ© privÃ©e embarquÃ©e dans le
  firmware** (extrayable du binaire) â†’ MITM possible si le client n'utilise pas `--cacert`.
  Pour durcir : signer le cert rover par une CA privÃ©e et donner `--cacert <CA publique>`.

**Ne jamais dÃ©ployer** `-DROVER_TLS=ON` avec BLE ON (543 216 o > SLOT_B_MAX â†’ OTA cassÃ©).

## 6. Risques / limites / reste Ã  tester sur matÃ©riel

- `sensors.c` SHA256 `a2b36875981e0d3e139d4c0e180f201eec42d963554f26511453e23a0bacec43`,
  `sensors.h` `be8ba9d3ea04ee576faecc3bdb97ac59849184c87bab36c2688d96d8947bf7cc` â€” **identiques**
  Ã  `integration/` (fc /b : aucune diffÃ©rence). `config.h` : seul ajout = `TLS_PORT`.
  Layout OTA et secteur data inchangÃ©s.
- Handshake ECDHE-ECDSA P-256 sur Cortex-M0+ : quelques centaines de ms, exÃ©cutÃ© dans les
  callbacks recv pompÃ©s par `cyw43_arch_poll()` (watchdog 8 s OK) ; **une seule connexion
  TLS Ã  la fois** (une nouvelle remplace l'ancienne, comme 4242).
- TLS 1.2 only (pas 1.3) â€” suffisant pour un canal de contrÃ´le ; buffers SSL 2Ã—2 Ko.
- Cert auto-signÃ© + clÃ© embarquÃ©e : voir Â§5 (CA privÃ©e recommandÃ©e en prod).
- **Non testÃ© sur matÃ©riel** : handshake rÃ©el CYW43/WiFi, dÃ©bit soutenu en TLS, comportement
  sous charge (relances `ERR_MEM` gÃ©rÃ©es par la fifo + re-essai au tour suivant), OTA over
  TLS (`flash` sur 4243), reconnexion aprÃ¨s zombie 60 s / drop auth.
- Le port 4242 plain reste ouvert mÃªme en build TLS (compat) â†’ le token peut toujours
  fuiter en clair si un client l'utilise : en prod, ne forwarder que 4243 (ou Option A).

Rien n'a Ã©tÃ© flashÃ© sur la carte.
