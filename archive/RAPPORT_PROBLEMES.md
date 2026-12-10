# Rapport des problÃ¨mes â€” firmware C du rover Astra

Date : 2026-12-10. Objectif : obtenir un rover qui fonctionne. Les optimisations sont hors sujet.

## En bref

**En l'Ã©tat, le firmware ne peut pas compiler** : `net.c` est coupÃ© au milieu d'une fonction. La rÃ©paration tient en une commande git. Ensuite, deux autres points bloquent la compilation, puis quelques points empÃªchent de se connecter au rover ou de le piloter correctement.

## Comment lire ce rapport

J'ai lu le code, mais je n'ai **rien compilÃ© ni exÃ©cutÃ©** (aucune chaÃ®ne de compilation sur cette machine). Chaque point porte une Ã©tiquette :

- **[SÃ»r]** : visible directement dans le code.
- **[Ã€ vÃ©rifier]** : probable, mais dÃ©pend du matÃ©riel ou d'une documentation que je n'ai pas pu confirmer.

Non relus : `ed25519.c`, `mbedtls_config.h`, `diag/`, `rover_fw.c.bak`, `Documentation_Rover_Astra.html`, `RAPPORT_TLS.md`.

---

## 1. Ce qui empÃªche de compiler et de flasher

### 1.1 `net.c` est tronquÃ© [SÃ»r]

`firmware_c/src/net.c` s'arrÃªte Ã  la ligne 1213, au milieu de `tcp_recv_cb`. Il manque 440 lignes, dont `serveur_tcp()`, c'est-Ã -dire la boucle principale du programme. La perte vient du commit `898a416`. La version du commit `abffcb7` est complÃ¨te et identique pour tout le reste.

```
git checkout abffcb7 -- firmware_c/src/net.c
```

### 1.2 Deux variables qui n'existent nulle part [SÃ»r pour le dÃ©pÃ´t]

La boucle principale (dans la partie restaurÃ©e) et `wifi.c:338` utilisent `cyw43_pio_fatal` et `cyw43_bus_error_count`. Elles sont dÃ©clarÃ©es dans `config.h:188-189` comme venant d'un Â« SDK patchÃ© local Â» qui n'est pas dans le dÃ©pÃ´t. Avec un pico-sdk normal, l'Ã©dition de liens Ã©chouera.

**Correction :** supprimer les deux dÃ©clarations, la ligne `cyw43_pio_fatal = false;`, et dans `serveur_tcp()` ne garder que la condition Â« WiFi coupÃ© depuis plus de 10 s Â» pour appeler `wifi_hard_recover()`.

### 1.3 La procÃ©dure de build ne produit pas de `.uf2` [SÃ»r]

- `CMakeLists.txt` n'appelle pas `pico_add_extra_outputs` : aucun `.bin` n'est gÃ©nÃ©rÃ©, donc la commande `make_uf2.py --from-bin build/rover_fw.bin` du README Ã©choue.
- `build.ps1` pointe vers `C:\ALL\Cours\AERO 2\...\p-logbox`, un dossier d'une autre machine.

**Correction :** ajouter `pico_add_extra_outputs(rover_fw)` Ã  la fin de `CMakeLists.txt` et compiler avec `cmake` directement, sans `build.ps1`.

---

## 2. Ce qui empÃªche de se connecter au rover

### 2.1 Les mots de passe sont des textes de remplacement [SÃ»r]

`config.h` contient `***REMOVED***` pour le token et tous les mots de passe WiFi. Il faut mettre les vrais avant de compiler (sans les commiter).

### 2.2 Le dÃ©lai de connexion WiFi est trÃ¨s court [SÃ»r pour la valeur, Ã  vÃ©rifier pour l'effet]

`wifi.c:182` laisse 2,5 s et `wifi.c:191` laisse 2 s pour s'associer **et** obtenir une adresse IP. Les exemples officiels utilisent 30 s. Le rover risque de basculer en mode point d'accÃ¨s alors que le rÃ©seau est bien lÃ .

**Correction :** passer Ã  7000 ms. Ne pas dÃ©passer : le watchdog redÃ©marre la carte au bout de 8,3 s.

### 2.3 En mode point d'accÃ¨s, le PC ne reÃ§oit pas d'adresse IP [SÃ»r, d'aprÃ¨s les sources du SDK]

`wifi_ap_start()` (`wifi.c:209`) active le point d'accÃ¨s mais ne lance aucun serveur DHCP, et le pico-sdk n'en lance pas tout seul.

**Contournement :** rÃ©gler le PC en IP fixe `192.168.4.2`, masque `255.255.255.0`, puis se connecter Ã  `192.168.4.1`.
**Correction :** ajouter `dhcpserver.c` de l'exemple officiel `pico_w/wifi/access_point` et appeler `dhcp_server_init`.

### 2.4 PiÃ¨ge : la configuration en flash Ã©crase `config.h` [SÃ»r]

Si le rover a dÃ©jÃ  fait un `set`, `wifi add` ou `conf save`, les valeurs en flash sont prioritaires (`cfgstore.c:97`). Reflasher un `.uf2` ne les efface pas. Si une modification de `config.h` semble ignorÃ©e, envoyer `conf reset`.

---

## 3. Ã€ vÃ©rifier sur le robot, roues en l'air

### 3.1 Commande des moteurs [Ã€ vÃ©rifier]

Le code et `CALIBRAGE.md` se contredisent. Le document de calibrage dit avoir Ã©tÃ© validÃ© sur le rover.

| | `CALIBRAGE.md` | Code C |
|---|---|---|
| Registre | `0x06` | `0x07` (`motors.h:15`) |
| Plage | Â±1000 | Â±3600 |
| FrÃ©quence I2C | 10 kHz (400 kHz Ã©chouait) | 100 kHz (`motors.c:92`) |
| Translation droite (canaux 0 Ã  3) | (âˆ’,+,+,âˆ’) | (+,âˆ’,âˆ’,+) |

La carte Yahboom a peut-Ãªtre les deux registres (vitesse et PWM), et le code dit avoir inversÃ© la translation aprÃ¨s un essai rÃ©el. Il faut tester `move 40 0 0` (avancer), `move 0 40 0` (droite) et `move 0 0 40` (rotation Ã  droite), puis corriger les signes ou le registre.

### 3.2 Lecture des encodeurs [Ã€ vÃ©rifier, point important]

`odo.c:53` lit 4 octets au registre `0x20+i` pour la roue `i`. D'aprÃ¨s ce que je connais de la documentation Yahboom, chaque roue occupe **deux** registres de 2 octets (`0x20`/`0x21` pour M1, `0x22`/`0x23` pour M2, etc.). Je n'ai pas pu le confirmer en ligne.

**Test :** tourner une seule roue Ã  la main et lire `i2cr 26 0x20 2`, `i2cr 26 0x21 2`, et ainsi de suite jusqu'Ã  `0x27`, pour voir quels registres changent.

Si la lecture est fausse, quatre fonctions le sont aussi : `go`, `turn`, anti-patinage et dÃ©tection de blocage. En particulier, **la dÃ©tection de blocage coupe les moteurs aprÃ¨s 2 s** si les encodeurs ne bougent pas (`odo.c:229`).

**En attendant :** envoyer `set anti_patinage 0` et retirer l'appel Ã  `odo_stall_check()`.

### 3.3 Sens des encodeurs [Ã€ vÃ©rifier]

Avancer correspond Ã  des consignes nÃ©gatives, mais `ODO_SENS_ENC` vaut `1` (`odo.h:24`). Si les compteurs diminuent en marche avant, `go 0.5` n'atteint jamais sa cible et roule pendant 30 s. VÃ©rifier avec `odo` aprÃ¨s une courte marche avant ; mettre `-1` si les valeurs sont nÃ©gatives.

---

## 4. SÃ©curitÃ© du robot

### 4.1 Le bouton BOOTSEL n'est pas lu correctement [SÃ»r]

`bootsel.h:18` lit directement la broche CS de la flash, qui est pilotÃ©e par le contrÃ´leur flash : l'appui n'est pas dÃ©tectÃ©. **L'arrÃªt d'urgence et le mode point d'accÃ¨s forcÃ© ne fonctionnent donc pas.** La mÃ©thode officielle (`pico-examples/picoboard/button`) demande en plus d'arrÃªter l'autre cÅ“ur pendant la lecture.

**Correction simple :** utiliser un bouton externe sur un GPIO libre. En attendant, ne pas compter sur BOOTSEL : prÃ©voir l'interrupteur d'alimentation.

### 4.2 Pendant `go` et `turn`, presque tout est suspendu [SÃ»r]

Les boucles de `odo.c:132` et `odo.c:188` n'appellent ni l'arrÃªt d'urgence, ni les alertes batterie et inclinaison, ni la console USB, ni le serveur HTTP. Seul `stop` par TCP ou BLE interrompt le mouvement.

**Correction :** ajouter `bootsel_poll()`, `alerts_poll()`, `console_usb_poll()` et `httpd_min_pump()` dans ces deux boucles, avec sortie de boucle en cas de lockout.

### 4.3 Un obstacle n'arrÃªte pas un `move` en cours [SÃ»r]

La distance n'est contrÃ´lÃ©e qu'Ã  la rÃ©ception de la commande. Le rover continue jusqu'Ã  3 s (dead-man) mÃªme si un obstacle apparaÃ®t.

**Correction :** dans la boucle principale, appeler `moteurs_stop()` si le rover avance et que la distance passe sous le seuil.

---

## 5. Fonctions cassÃ©es

| # | SymptÃ´me | Cause | Correction |
|---|---|---|---|
| 5.1 | **Les boutons MOVE, STOP et SPEED de la page web rÃ©pondent 403** [SÃ»r] | Un formulaire GET remplace les paramÃ¨tres de l'URL `action`, donc `token=` disparaÃ®t (`httpd_min.c:142-150`) | Mettre `<input type="hidden" name="token" value="...">` dans chaque formulaire |
| 5.2 | `help` et `get` sont coupÃ©s aprÃ¨s 7 lignes en TCP et BLE [SÃ»r] | La file d'envoi ne contient que 7 lignes et n'est pas vidÃ©e pendant la commande (`net.c:144`) | Agrandir la file Ã  48 lignes (aussi dans `ble.c` et `tls.c` si utilisÃ©s) |
| 5.3 | `log dump` perd environ une ligne sur 8 [SÃ»r] | `bb_dump_tick` envoie 8 lignes dans une file de 7 (`blackbox.c:338`) | Remplacer `sent < 8` par `sent < 7` |
| 5.4 | `go` et `turn` lancÃ©s depuis l'USB s'arrÃªtent aussitÃ´t (`go_end 0.0000`) [SÃ»r] | La boucle sort s'il n'y a aucun client TCP, BLE ou TLS (`odo.c:136`) | Ne pas appliquer ce test quand la commande vient de l'USB. Ã€ savoir pendant les essais |
| 5.5 | Le service mDNS `_rover._tcp` est introuvable [SÃ»r] | DÃ©clarÃ© en UDP avec `_tcp` dans le nom (`mdns_svc.c:31`) | Utiliser `"_rover"` et `DNSSD_PROTO_TCP`. `astra-rover.local` n'est pas concernÃ© |
| 5.6 | En diagonale, deux roues sont bridÃ©es Ã  60 % [SÃ»r] | L'anti-patinage compare les roues entre elles, alors qu'en Mecanum elles n'ont pas la mÃªme consigne (`motors.c:222-232`) | Laisser `anti_patinage 0` |
| 5.7 | La configuration du gyroscope ne part pas au bon registre [SÃ»r] | `0x18` au lieu de `0x1B` (`sensors.c:51`) | Corriger l'adresse. Sans effet tant que le capteur garde sa valeur par dÃ©faut |

---

## 6. Mise Ã  jour par WiFi (OTA) : ne pas l'utiliser pour l'instant

Flasher par USB (BOOTSEL au branchement, puis copie du `.uf2`) suffit pour avancer.

- **[SÃ»r]** Elle est inutilisable en l'Ã©tat : une signature est exigÃ©e (`config.h:167` et `174`), mais le dossier `tools/` et la clÃ© privÃ©e sont absents du dÃ©pÃ´t. `ota_flash.py` plante Ã  l'import avec `--sign`, et reÃ§oit `err need_sign` sans.
- **[Ã€ vÃ©rifier]** Risque de carte inutilisable jusqu'au reflash USB : `ota.c:41-91` efface le programme en cours tout en appelant `memcpy` et `watchdog_update`, qui sont par dÃ©faut dans la flash.
- **[SÃ»r]** LancÃ©e par BLE ou TLS, elle abandonne aprÃ¨s le premier secteur et laisse le cÅ“ur moteur arrÃªtÃ© (`ota.c:296`).

---

## 7. Points mineurs

- Si l'initialisation de l'IMU Ã©choue (`sensors.c:45`), le capteur reste en Â±2 g alors que le calcul suppose Â±8 g : alerte d'inclinaison dÃ¨s environ 7Â°.
- Sous 15 cm, toutes les directions sont bloquÃ©es, y compris la marche arriÃ¨re. C'est voulu, mais surprenant en test.
- Une batterie lue sous 6,6 V bloque `move` et `mot` (`err lockout`). Ã€ garder en tÃªte pour les essais sur table.
- `client_pc.py --cmd "go 1"` se dÃ©connecte au bout de 1 s, ce qui annule le mouvement. Ajouter `--duration 10`.
- `client_pc.py --csv` Ã©crit 19 colonnes sur les lignes non tÃ©lÃ©mÃ©triques, pour 18 en en-tÃªte.

---

## 8. DÃ©pÃ´t et documentation

- Les README citent des fichiers absents : `tools/`, les tests, `RAPPORT_INTEGRATION*.md`.
- Le README racine mÃªle l'ancien projet MicroPython (autres broches, autre adresse I2C) et le firmware actuel.
- `RAPPORT_TESTS.md` porte sur l'ancien code MicroPython. **Aucun de ses rÃ©sultats ne valide le firmware C.**
- `rover_fw.c.bak` et `test_host/gen/` sont des copies sans usage ici, qui prÃªtent Ã  confusion.
- La clÃ© privÃ©e TLS est dans `tls_cert.h`. Sans consÃ©quence tant que TLS reste dÃ©sactivÃ© et le dÃ©pÃ´t privÃ©.

---

## Ordre de travail conseillÃ©

1. Restaurer `net.c` (1.1), retirer les variables manquantes (1.2), gÃ©nÃ©rer le `.uf2` (1.3).
2. Mettre les mots de passe (2.1), allonger le dÃ©lai WiFi (2.2). VÃ©rifier `ping` par la console USB puis en TCP.
3. Couper l'anti-patinage et la dÃ©tection de blocage (3.2).
4. Roues en l'air : sens des moteurs (3.1), puis encodeurs (3.2 et 3.3).
5. SÃ©curitÃ© : bouton d'arrÃªt, boucles `go`/`turn`, obstacle (section 4).
6. Corriger la section 5.

Le projet embarque beaucoup de fonctions qui dÃ©passent sans doute le cadre d'un cours (OTA signÃ©e, TLS, mise en veille, boÃ®te noire, macros). Une fois la base fonctionnelle, retirer ce qui n'est pas demandÃ© rÃ©duirait fortement le nombre de choses Ã  dÃ©boguer. `-DROVER_BLE=OFF` et `ROVER_TLS` dÃ©sactivÃ© (dÃ©jÃ  le cas) sont un bon point de dÃ©part si le BLE n'est pas requis.
