<<<<<<< HEAD
# PHASE1 [1.1] â€” Rapport comparatif : connexion Â« infinie Â» du rover

**Date** : sprint Phase 1 Â· **Base** : build 1415 (GUIDE.md Â§4, Â§8) Â· **PÃ©rimÃ¨tre** : tÃ¢che 1.1 de la ROADMAP.

Contexte : le Pico W n'a **pas de modem cellulaire**. La chaÃ®ne actuelle est
`PC â”€â”€WireGuard(Tailscale)â”€â”€â–º tÃ©lÃ©phone â”€â”€hotspot RoverPC 10.194.178.0/24â”€â”€â–º rover 10.194.178.52`
(plan B : `PC â”€â”€VPS:4242â”€â”€â–º frps â•â• frpc (tÃ©lÃ©phone) â”€â”€â–º rover`). Le tÃ©lÃ©phone est en CGNAT 4G :
l'entrÃ©e PCâ†’tÃ©lÃ©phone est filtrÃ©e, d'oÃ¹ la vidÃ©o en PUSH et le relais obligatoire pour l'entrÃ©e de commande.

Deux options Ã©valuÃ©es :

---

## Option A â€” module 4G dÃ©diÃ© sur le Pico W (SIM7600 / A7670)

### CÃ¢blage (UART obligatoire)
Le RP2040 est **USB device uniquement** : il ne peut PAS hÃ©berger le modem en USB.
Le modem se branche en **UART TTL** (le port USB du modem ne sert qu'au debug depuis un PC).

| Signal modem | Pico W | Commentaire |
|---|---|---|
| VBAT (3,7â€“4,4 V, typ 4,0 V) | **buck dÃ©diÃ© 4,0 V / 3 A** alimentÃ© par la 2S (6,4â€“8,4 V) | la LiPo 2S est TROP haute pour VBAT directement ; condo 1000 ÂµF au plus prÃ¨s des broches VBAT |
| GND | GND | masse commune indispensable |
| TXD (modem) | **GP1** (UART0 RX) | |
| RXD (modem) | **GP0** (UART0 TX) | libre car `PICO_STDIO_USB=ON` (stdio USB, pas UART) |
| PWRKEY | GPIO (ex. GP14) | pulse 1 s pour power on/off ; Ã©vite les statoches |
| STATUS / PSM | GPIO ou LED | optionnel |
| Antenne | connecteur u.FL/IPEX | antenne 4G multibande obligatoire |

Alternative : UART1 sur GP8/GP9 si GP0/GP1 deviennent nÃ©cessaires. A7670E : mÃªme cÃ¢blage
(LTE-M/NB-IoT + GNSS en option, footprint compatible famille A7).

### Consommation (batterie 2S du rover)
| Mode | SIM7600E-H | A7670E |
|---|---|---|
| veille PSM/eDRX | ~0,8â€“3 mA | ~0,5â€“1 mA |
| idle connectÃ© | ~10â€“20 mA | ~5â€“10 mA |
| TX donnÃ©es | 150â€“400 mA | 100â€“300 mA |
| **pic burst** | **~2 A** | ~0,5â€“1 A |

â†’ alim modem **3 A min recommandÃ©** (SIM7600) + 1000 ÂµF ; sur la 2S du rover, l'autonomie
en 4G actif est divisÃ©e par ~3 Ã  5. Le A7670 est nettement plus sobre.

### IntÃ©gration logicielle (le vrai coÃ»t)
Deux voies :

1. **Pile TCP interne du modem** (`AT+NETOPEN` / `AT+CIPOPEN` / `AT+CIPSEND`) :
   - âœ… pas de lwIP PPP, flash prÃ©servÃ©e, modem gÃ¨re le CGNAT/routeur.
   - âŒ le protocole binaire OTA (`flashs <len> <sig>`), TLS 4243, et l'uniformitÃ©
     TCP 4242/BLE/HTTP sont Ã  rÃ©implÃ©menter sur ce canal ; mbedTLS/Ed25519 dÃ©jÃ  embarquÃ©s
     restent utilisables cÃ´tÃ© Pico si le modem ne fait que transporter.
2. **PPP vers lwIP** (`AT+CGDCONT` + `CGPADDR`, lwIP `pppapi`) :
   - âœ… pile rÃ©seau unique, tout le protocole (auth, OTA signÃ©e, HTTP) inchangÃ©.
   - âŒ lwIP PPP + driver â‰ˆ **+30â€“60 Ko de flash** : build actuel 493 704 o pour une limite
     `SLOT_B_MAX` = 520 192 o â†’ **marge ~26 Ko, INSUFFISANTE** en build A (BLE ON).
     En build B (`ROVER_BLE=OFF`, 434 224 o) la marge passe Ã  ~86 Ko â†’ faisable.

### CGNAT 4G
En 4G "classique", l'IP est privÃ©e opÃ©rateur : **les connexions entrantes sont bloquÃ©es**.
â†’ Il faut QUAND MÃŠME un relais (client frp en C sur le modem, ou WireGuard minimal ;
Tailscale est impossible sur Pico â€” c'est un binaire Linux), **sauf** avec une
**SIM Ã  IP publique** (option opÃ©rateur, coÃ»t rÃ©current ~5â€“20 â‚¬/mois selon le FAI).

### CoÃ»t total A
Module 15â€“40 â‚¬ + antenne + buck 3 A + SIM data 2â€“10 â‚¬/mois (+ IP publique si on veut
se passer du relais) + dÃ©veloppement/tests (UART, PPP ou AT-TCP, alim, robustesse).

### Risques A
- Flash `SLOT_B_MAX` (voie PPP impossible en build BLE) Â· pins UART Â· alim (pics 2 A =
  brownout si buck sous-dimensionnÃ©) Â· nouveau point de panne matÃ©riel (PWRKEY, connectique,
  antenne) Â· CGNAT non rÃ©solu sans option coÃ»teuse Â· tests matÃ©riels longs.

---

## Option B â€” fiabiliser le relais actuel (Tailscale / frp) âœ… RECOMMANDÃ‰E

### Ce qui existe dÃ©jÃ  (build 1415)
- CÃ´tÃ© **rover** : reconnexion WiFi auto avec scan/join BSSID, fallback AP `RoverAP`,
  hard reset CYW43 (pulse WL_REG_ON) sans reboot, reboot si 60 s sans lien, stop Ã  la perte
  du client, un seul client TCP, watchdog 8 s (`wifi.c`, `net.c`).
- CÃ´tÃ© **PC/app** : reconnexion auto 1â†’5 s, keepalive ping 10 s, **aucune consigne moteur
  rejouÃ©e aprÃ¨s reconnexion** (rÃ¨gle volontaire), profils `local`/`tailnet`/`relais`.
- Double relais : Tailscale (10â€“40 ms direct, 60â€“150 ms via DERP) + frp VPS (35â€“70 ms,
  dÃ©terministe, plan B).

### Ce que la Phase 1 ajoute (le Â« infinie Â» manquant)
- **Watchdog PC** `infra/pc/conn_watchdog.py` (PoC livrÃ©) : heartbeat `ping` toutes les
  10 s, dÃ©claration de lien mort au-delÃ  d'un timeout, **reconnexion agressive** backoff
  1 s â†’ 30 s, infini (`--max-retry 0`), **file d'attente de commandes offline** (les
  commandes non dangereuses sont rejouÃ©es proprement Ã  la reco ; les consignes moteur
  `move/mot/go/turn/play` sont **refusÃ©es** hors ligne et un `stop` est Ã©mis Ã  chaque
  reconnexion â€” jamais de consigne rejouÃ©e), stats de dispo (uptime %).
- **Suite de tests** `tests_robustesse/test_robustesse.py` : perte WiFi, reconnexion auto,
  commandes pendant la perte (file ou Ã©chec propre), CGNAT/latence, mauvais token
  (pas de bruteforce), 3 cycles de perte, lockout batterie â€” 7/7 OK en simulation.
- Durcissements firmware de la mÃªme phase : bug N1 (garde `cyw43_up`), `bat_crit_v=6.4`,
  token par dÃ©faut placeholder.

### Points faibles B et mitigations
| Point faible | Mitigation |
|---|---|
| DÃ©pendance au tÃ©lÃ©phone embarquÃ© (batterie, hotspot) | tÃ©lÃ©phone en charge USB sur le rover ; frp VPS si tÃ©lÃ©phone HS ; watchdog PC + reco auto rover |
| DERP (relais Tailscale) si pair-Ã -pair Ã©choue | latence 60â€“150 ms, toujours fonctionnel ; frp en plan B |
| Coupure WiFi rover | reco auto + hard reset CYW43 + reboot 60 s (dÃ©jÃ  en firmware) |

### CoÃ»t B : 0 â‚¬ matÃ©riel (VPS frp dÃ©jÃ  en place, ~3â€“5 â‚¬/mois).

---

## Tableau comparatif

| CritÃ¨re | A â€” 4G SIM7600/A7670 | B â€” relais fiabilisÃ© (recommandÃ©) |
|---|---|---|
| CoÃ»t matÃ©riel | 15â€“40 â‚¬ + alim 3 A + antenne | 0 â‚¬ |
| CoÃ»t rÃ©current | 2â€“10 â‚¬/mois (+ IP publique si on veut supprimer le relais) | VPS frp existant |
| Latence | 30â€“80 ms (4G) | 10â€“40 ms direct, 60â€“150 ms DERP, 35â€“70 ms frp |
| CGNAT / entrÃ©e bloquÃ©e | âŒ rÃ©solu seulement avec SIM IP publique (payant) | âœ… rÃ©solu par le relais (Tailscale/frp) |
| DisponibilitÃ© visÃ©e | bonne, mais nouveau point de panne HW | > 99 %/h avec watchdog + double relais + reco auto |
| Conso batterie rover | Ã·3 Ã  Ã·5 en 4G actif | inchangÃ©e |
| Risque build (flash) | âŒ PPP +30â€“60 Ko > marge SLOT_B_MAX (build BLE) | âœ… aucun (493 704 o < 520 192 o) |
| DÃ©lai | semaines (hard + soft + tests) | jours (dÃ©jÃ  livrÃ© dans cette phase) |
| ComplexitÃ© | haute (UART, alim, PPP/AT, relais quand mÃªme) | faible (logiciel PC existant) |

## âœ… Recommandation

**Option B maintenant (Phase 1).** Elle atteint le critÃ¨re de sortie Â« rover joignable H24
sans intervention manuelle Â» avec 0 â‚¬ de matÃ©riel et **zÃ©ro risque sur le build** (marge flash
conservÃ©e), grÃ¢ce au watchdog PC (heartbeat + reconnexion agressive + file offline sÃ»re),
Ã  la double voie Tailscale/frp, et aux durcissements firmware de la phase (N1, batterie, token).

**Option A en piste Phase 4+**, uniquement si le tÃ©lÃ©phone-relais devient le maillon faible :
- prÃ©fÃ©rer une **SIM Ã  IP publique** (supprime le relais, pas de client VPN embarquÃ©), ou
- Ã  dÃ©faut, modem en **voie AT-TCP** (pas PPP) pour rester sous `SLOT_B_MAX`, ou build
  `ROVER_BLE=OFF` pour gagner ~86 Ko et tenter PPP.
Ã€ chiffrer (conso 2 A, coÃ»t SIM) avant toute dÃ©cision matÃ©rielle.

## PoC livrÃ©
- `infra/pc/conn_watchdog.py` â€” dÃ©mo hors ligne : `py infra\pc\conn_watchdog.py --simulate --sim-drop 2:5 --cmd "status" --cmd-delay 4 --cmd "move 30 0 0" --cmd-delay 5 --duration 20`
- `tests_robustesse/test_robustesse.py` â€” 7/7 tests OK en simulation (voir PHASE1_RAPPORT.md).
=======
# PHASE1 [1.1] â€” Rapport comparatif : connexion Â« infinie Â» du rover

**Date** : sprint Phase 1 Â· **Base** : build 1415 (GUIDE.md Â§4, Â§8) Â· **PÃ©rimÃ¨tre** : tÃ¢che 1.1 de la ROADMAP.

Contexte : le Pico W n'a **pas de modem cellulaire**. La chaÃ®ne actuelle est
`PC â”€â”€WireGuard(Tailscale)â”€â”€â–º tÃ©lÃ©phone â”€â”€hotspot RoverPC 10.194.178.0/24â”€â”€â–º rover 10.194.178.52`
(plan B : `PC â”€â”€VPS:4242â”€â”€â–º frps â•â• frpc (tÃ©lÃ©phone) â”€â”€â–º rover`). Le tÃ©lÃ©phone est en CGNAT 4G :
l'entrÃ©e PCâ†’tÃ©lÃ©phone est filtrÃ©e, d'oÃ¹ la vidÃ©o en PUSH et le relais obligatoire pour l'entrÃ©e de commande.

Deux options Ã©valuÃ©es :

---

## Option A â€” module 4G dÃ©diÃ© sur le Pico W (SIM7600 / A7670)

### CÃ¢blage (UART obligatoire)
Le RP2040 est **USB device uniquement** : il ne peut PAS hÃ©berger le modem en USB.
Le modem se branche en **UART TTL** (le port USB du modem ne sert qu'au debug depuis un PC).

| Signal modem | Pico W | Commentaire |
|---|---|---|
| VBAT (3,7â€“4,4 V, typ 4,0 V) | **buck dÃ©diÃ© 4,0 V / 3 A** alimentÃ© par la 2S (6,4â€“8,4 V) | la LiPo 2S est TROP haute pour VBAT directement ; condo 1000 ÂµF au plus prÃ¨s des broches VBAT |
| GND | GND | masse commune indispensable |
| TXD (modem) | **GP1** (UART0 RX) | |
| RXD (modem) | **GP0** (UART0 TX) | libre car `PICO_STDIO_USB=ON` (stdio USB, pas UART) |
| PWRKEY | GPIO (ex. GP14) | pulse 1 s pour power on/off ; Ã©vite les statoches |
| STATUS / PSM | GPIO ou LED | optionnel |
| Antenne | connecteur u.FL/IPEX | antenne 4G multibande obligatoire |

Alternative : UART1 sur GP8/GP9 si GP0/GP1 deviennent nÃ©cessaires. A7670E : mÃªme cÃ¢blage
(LTE-M/NB-IoT + GNSS en option, footprint compatible famille A7).

### Consommation (batterie 2S du rover)
| Mode | SIM7600E-H | A7670E |
|---|---|---|
| veille PSM/eDRX | ~0,8â€“3 mA | ~0,5â€“1 mA |
| idle connectÃ© | ~10â€“20 mA | ~5â€“10 mA |
| TX donnÃ©es | 150â€“400 mA | 100â€“300 mA |
| **pic burst** | **~2 A** | ~0,5â€“1 A |

â†’ alim modem **3 A min recommandÃ©** (SIM7600) + 1000 ÂµF ; sur la 2S du rover, l'autonomie
en 4G actif est divisÃ©e par ~3 Ã  5. Le A7670 est nettement plus sobre.

### IntÃ©gration logicielle (le vrai coÃ»t)
Deux voies :

1. **Pile TCP interne du modem** (`AT+NETOPEN` / `AT+CIPOPEN` / `AT+CIPSEND`) :
   - âœ… pas de lwIP PPP, flash prÃ©servÃ©e, modem gÃ¨re le CGNAT/routeur.
   - âŒ le protocole binaire OTA (`flashs <len> <sig>`), TLS 4243, et l'uniformitÃ©
     TCP 4242/BLE/HTTP sont Ã  rÃ©implÃ©menter sur ce canal ; mbedTLS/Ed25519 dÃ©jÃ  embarquÃ©s
     restent utilisables cÃ´tÃ© Pico si le modem ne fait que transporter.
2. **PPP vers lwIP** (`AT+CGDCONT` + `CGPADDR`, lwIP `pppapi`) :
   - âœ… pile rÃ©seau unique, tout le protocole (auth, OTA signÃ©e, HTTP) inchangÃ©.
   - âŒ lwIP PPP + driver â‰ˆ **+30â€“60 Ko de flash** : build actuel 493 704 o pour une limite
     `SLOT_B_MAX` = 520 192 o â†’ **marge ~26 Ko, INSUFFISANTE** en build A (BLE ON).
     En build B (`ROVER_BLE=OFF`, 434 224 o) la marge passe Ã  ~86 Ko â†’ faisable.

### CGNAT 4G
En 4G "classique", l'IP est privÃ©e opÃ©rateur : **les connexions entrantes sont bloquÃ©es**.
â†’ Il faut QUAND MÃŠME un relais (client frp en C sur le modem, ou WireGuard minimal ;
Tailscale est impossible sur Pico â€” c'est un binaire Linux), **sauf** avec une
**SIM Ã  IP publique** (option opÃ©rateur, coÃ»t rÃ©current ~5â€“20 â‚¬/mois selon le FAI).

### CoÃ»t total A
Module 15â€“40 â‚¬ + antenne + buck 3 A + SIM data 2â€“10 â‚¬/mois (+ IP publique si on veut
se passer du relais) + dÃ©veloppement/tests (UART, PPP ou AT-TCP, alim, robustesse).

### Risques A
- Flash `SLOT_B_MAX` (voie PPP impossible en build BLE) Â· pins UART Â· alim (pics 2 A =
  brownout si buck sous-dimensionnÃ©) Â· nouveau point de panne matÃ©riel (PWRKEY, connectique,
  antenne) Â· CGNAT non rÃ©solu sans option coÃ»teuse Â· tests matÃ©riels longs.

---

## Option B â€” fiabiliser le relais actuel (Tailscale / frp) âœ… RECOMMANDÃ‰E

### Ce qui existe dÃ©jÃ  (build 1415)
- CÃ´tÃ© **rover** : reconnexion WiFi auto avec scan/join BSSID, fallback AP `RoverAP`,
  hard reset CYW43 (pulse WL_REG_ON) sans reboot, reboot si 60 s sans lien, stop Ã  la perte
  du client, un seul client TCP, watchdog 8 s (`wifi.c`, `net.c`).
- CÃ´tÃ© **PC/app** : reconnexion auto 1â†’5 s, keepalive ping 10 s, **aucune consigne moteur
  rejouÃ©e aprÃ¨s reconnexion** (rÃ¨gle volontaire), profils `local`/`tailnet`/`relais`.
- Double relais : Tailscale (10â€“40 ms direct, 60â€“150 ms via DERP) + frp VPS (35â€“70 ms,
  dÃ©terministe, plan B).

### Ce que la Phase 1 ajoute (le Â« infinie Â» manquant)
- **Watchdog PC** `infra/pc/conn_watchdog.py` (PoC livrÃ©) : heartbeat `ping` toutes les
  10 s, dÃ©claration de lien mort au-delÃ  d'un timeout, **reconnexion agressive** backoff
  1 s â†’ 30 s, infini (`--max-retry 0`), **file d'attente de commandes offline** (les
  commandes non dangereuses sont rejouÃ©es proprement Ã  la reco ; les consignes moteur
  `move/mot/go/turn/play` sont **refusÃ©es** hors ligne et un `stop` est Ã©mis Ã  chaque
  reconnexion â€” jamais de consigne rejouÃ©e), stats de dispo (uptime %).
- **Suite de tests** `tests_robustesse/test_robustesse.py` : perte WiFi, reconnexion auto,
  commandes pendant la perte (file ou Ã©chec propre), CGNAT/latence, mauvais token
  (pas de bruteforce), 3 cycles de perte, lockout batterie â€” 7/7 OK en simulation.
- Durcissements firmware de la mÃªme phase : bug N1 (garde `cyw43_up`), `bat_crit_v=6.4`,
  token par dÃ©faut placeholder.

### Points faibles B et mitigations
| Point faible | Mitigation |
|---|---|
| DÃ©pendance au tÃ©lÃ©phone embarquÃ© (batterie, hotspot) | tÃ©lÃ©phone en charge USB sur le rover ; frp VPS si tÃ©lÃ©phone HS ; watchdog PC + reco auto rover |
| DERP (relais Tailscale) si pair-Ã -pair Ã©choue | latence 60â€“150 ms, toujours fonctionnel ; frp en plan B |
| Coupure WiFi rover | reco auto + hard reset CYW43 + reboot 60 s (dÃ©jÃ  en firmware) |

### CoÃ»t B : 0 â‚¬ matÃ©riel (VPS frp dÃ©jÃ  en place, ~3â€“5 â‚¬/mois).

---

## Tableau comparatif

| CritÃ¨re | A â€” 4G SIM7600/A7670 | B â€” relais fiabilisÃ© (recommandÃ©) |
|---|---|---|
| CoÃ»t matÃ©riel | 15â€“40 â‚¬ + alim 3 A + antenne | 0 â‚¬ |
| CoÃ»t rÃ©current | 2â€“10 â‚¬/mois (+ IP publique si on veut supprimer le relais) | VPS frp existant |
| Latence | 30â€“80 ms (4G) | 10â€“40 ms direct, 60â€“150 ms DERP, 35â€“70 ms frp |
| CGNAT / entrÃ©e bloquÃ©e | âŒ rÃ©solu seulement avec SIM IP publique (payant) | âœ… rÃ©solu par le relais (Tailscale/frp) |
| DisponibilitÃ© visÃ©e | bonne, mais nouveau point de panne HW | > 99 %/h avec watchdog + double relais + reco auto |
| Conso batterie rover | Ã·3 Ã  Ã·5 en 4G actif | inchangÃ©e |
| Risque build (flash) | âŒ PPP +30â€“60 Ko > marge SLOT_B_MAX (build BLE) | âœ… aucun (493 704 o < 520 192 o) |
| DÃ©lai | semaines (hard + soft + tests) | jours (dÃ©jÃ  livrÃ© dans cette phase) |
| ComplexitÃ© | haute (UART, alim, PPP/AT, relais quand mÃªme) | faible (logiciel PC existant) |

## âœ… Recommandation

**Option B maintenant (Phase 1).** Elle atteint le critÃ¨re de sortie Â« rover joignable H24
sans intervention manuelle Â» avec 0 â‚¬ de matÃ©riel et **zÃ©ro risque sur le build** (marge flash
conservÃ©e), grÃ¢ce au watchdog PC (heartbeat + reconnexion agressive + file offline sÃ»re),
Ã  la double voie Tailscale/frp, et aux durcissements firmware de la phase (N1, batterie, token).

**Option A en piste Phase 4+**, uniquement si le tÃ©lÃ©phone-relais devient le maillon faible :
- prÃ©fÃ©rer une **SIM Ã  IP publique** (supprime le relais, pas de client VPN embarquÃ©), ou
- Ã  dÃ©faut, modem en **voie AT-TCP** (pas PPP) pour rester sous `SLOT_B_MAX`, ou build
  `ROVER_BLE=OFF` pour gagner ~86 Ko et tenter PPP.
Ã€ chiffrer (conso 2 A, coÃ»t SIM) avant toute dÃ©cision matÃ©rielle.

## PoC livrÃ©
- `infra/pc/conn_watchdog.py` â€” dÃ©mo hors ligne : `py infra\pc\conn_watchdog.py --simulate --sim-drop 2:5 --cmd "status" --cmd-delay 4 --cmd "move 30 0 0" --cmd-delay 5 --duration 20`
- `tests_robustesse/test_robustesse.py` â€” 7/7 tests OK en simulation (voir PHASE1_RAPPORT.md).
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
