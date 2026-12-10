# Calibrage & retour d'expÃ©rience â€” Rover Astra (Pico W + Yahboom Quad-MD)

Ce fichier rÃ©sume tout ce qu'il faut savoir pour Ã©crire du nouveau code
sans retomber sur les problÃ¨mes rencontrÃ©s.

## 1. MatÃ©riel identifiÃ©

| Ã‰lÃ©ment | RÃ©fÃ©rence | Bus / broches | Adresse I2C |
|---|---|---|---|
| Carte principale | Raspberry Pi Pico W | â€” | â€” |
| Driver moteurs | **Yahboom 4-Channel Encoder Motor Drive Module** (Quad-MD, STM32F103RCT6) | **I2C0 : SDA=GP4, SCL=GP5** | **0x26** |
| IMU | MPU-6050 sur carte LS2 (IPSA) | I2C1 : SDA=GP6, SCL=GP7 | 0x68 |

âš ï¸ Ne PAS utiliser GP0/GP1 ni l'adresse 0x08 (hypothÃ¨ses initiales fausses).

## 2. Protocole I2C du driver Yahboom (0x26)

- Toujours initialiser avec **pull-ups internes + frÃ©quence basse** :
  ```python
  i2c = I2C(0, sda=Pin(4, Pin.IN, Pin.PULL_UP),
            scl=Pin(5, Pin.IN, Pin.PULL_UP), freq=10000)
  ```
  (Ã  400 kHz sans pull-ups externes â†’ `OSError: [Errno 5] EIO`)
- Registre vitesse **`0x06`** : Ã©crire 8 octets = 4 moteurs Ã— int16 **big-endian**,
  plage **âˆ’1000â€¦+1000** (nÃ©gatif = marche arriÃ¨re, complÃ©ment Ã  2).
  ```python
  i2c.writeto_mem(0x26, 0x06, trame)   # trame = 8 octets
  ```
- Le scan (`i2c.scan()`) peut voir `0x26` alors que les transferts Ã©chouent :
  symptÃ´me de pull-ups manquantes ou d'alimentation driver insuffisante.

## 3. Correspondance canaux â†’ roues (constatÃ©e au test)

| Canal (octets) | Moteur Yahboom | Roue rÃ©elle |
|---|---|---|
| 0 (octets 0-1) | M1 | **arriÃ¨re gauche** |
| 1 (octets 2-3) | M2 | **avant gauche** |
| 2 (octets 4-5) | M3 | **arriÃ¨re droit** |
| 3 (octets 6-7) | M4 | **avant droit** |

## 4. Commandes de base (copier-coller)

```python
def moteurs(v_av_g, v_ar_g, v_av_d, v_ar_d):  # par roue, -1000..1000
    canaux = [v_ar_g, v_av_g, v_ar_d, v_av_d]   # ordre M1..M4
    trame = bytearray(8)
    for i, v in enumerate(canaux):
        v = max(-1000, min(1000, int(v)))
        if v < 0: v += 0x10000
        trame[2*i] = (v >> 8) & 0xFF
        trame[2*i+1] = v & 0xFF
    i2c.writeto_mem(0x26, 0x06, trame)

avancer  = lambda v=500: moteurs(-v, -v, -v, -v)  # signe INVERSE constate au test
# Roues Mecanum en X : translation laterale (drift) sans tourner
translater_droite  = lambda v=500: moteurs(v, -v, -v, v)
translater_gauche  = lambda v=500: moteurs(-v, v, v, -v)
# pivot sur place
tourner_droite = lambda v=400: moteurs(v, v, -v, -v)
```

## 4a. Vitesse max

- Protocole : âˆ’1000â€¦+1000, mais **VITESSE_MAX = 900** pour les futurs programmes (marge batterie).

## 4b. Bouton de la Pico W

- Le seul bouton embarquÃ© est **BOOTSEL**, lisible via `import rp2; rp2.bootsel_button()`.
- âš ï¸ Sur ce rover, **la position par dÃ©faut (relÃ¢chÃ©) lit 0, pas 1** â€” inverser la logique dans les futurs programmes (attendre `== 1` pour dÃ©tecter l'appui).
- **Ne pas utiliser GP3/GP15** pour un bouton : ces broches sont tirÃ©es Ã  0 en permanence sur ce rover (faux positifs).
- Test du bouton : `Test.py` (LED ON si BOOTSEL appuyÃ©).

## 4c. Signe des moteurs (constatÃ©)

- **avant/arriÃ¨re inversÃ©s** : `avancer()` envoie des vitesses **nÃ©gatives**.
- Drift latÃ©ral droit (Mecanum X) : `moteurs(v, -v, -v, v)` par roue (av_g, ar_g, av_d, ar_d).

## 5. PiÃ¨ges rencontrÃ©s et solutions

| ProblÃ¨me | Cause | Solution |
|---|---|---|
| `EIO` Ã  l'Ã©criture I2C | pull-ups faibles + 400 kHz | pull-ups internes + **10 kHz** |
| Scan vide | batterie LiPo Ã  4,1 V, rÃ©gulateur HW-316E (buck) ne sort plus 5 V | batterie chargÃ©e (2S â‰¥ 6,4 V) ou 2Ã— 18650 3,5 Ah |
| Moteurs muets malgrÃ© I2C OK | mauvais format de trame (hypothÃ¨se 1 octet/moteur) | registre `0x06`, 8 octets int16 |
| Moteurs muets, I2C OK | **batterie non branchÃ©e sur la carte Yahboom** (borne DC IN, 7,4 V pour moteurs TT) | toujours alimenter la carte driver sÃ©parÃ©ment |
| `ValueError: bad SCL pin` | GP4 utilisÃ© comme SCL | SDA=GP4 (pin 6), SCL=GP5 (pin 7) uniquement |
| Bouton "ne repond pas" sur GP3/GP15 | broches bloquees a 0 sur ce rover | utiliser **BOOTSEL** via `rp2.bootsel_button()` |
| CarrÃ© = escalier | signe de drift inversÃ© + avant/arriÃ¨re inversÃ©s | `avancer` en nÃ©gatif, `translater_droite = moteurs(v,-v,-v,v)` |

## 5b. Bluetooth (BLE)

- Pico W = **BLE uniquement** (pas de Bluetooth classique). Service UART Nordic :
  - RX (PCâ†’Pico, write) : `6E400002-B5A3-F393-E0A9-E50E24DCCA9E`
  - TX (Picoâ†’PC, notify) : `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`
  - Nom annonce : **PicoRover**
- Commandes texte (ligne terminee par `\n`) : `avant|reculer|gauche|droite [vitesse]`, `stop`, `upload <nom>` + contenu + `EOF`.
- PC : `pip install bleak`, lancer `rover_pc.py`.

## 5c. StabilitÃ© WiFi (bugs rÃ©solus)

**Topologie retenue** : le WiFi est hÃ©bergÃ© par le **PC** (hotspot Windows Â« RoverPC Â», mdp `***REMOVED***`), la Pico s'y connecte en **STA** â€” bien plus stable que l'AP du CYW43. L'IP du rover est affichÃ©e au boot (ex. 192.168.137.x) ; l'app PC la dÃ©tecte automatiquement (scan du sous-rÃ©seau).

Causes du Â« rover qui ne rÃ©pond plus / WiFi coupÃ© aprÃ¨s quelques secondes Â» :
1. **Power-save du chip WiFi CYW43** â†’ freeze connu du Pico W. Fix : `ap.config(pm=ap.PM_NONE)`.
2. **Watchdog** : `WDT(timeout=30000)` + `wdt.feed()` dans la boucle (30 s pour laisser passer le carrÃ© ~10 s).
3. **Boucle principale protÃ©gÃ©e** par try/except (une erreur ne tue plus le serveur).
4. **Brownout** : moteurs Ã  fond + WiFi = pic de courant, la batterie chute, la Pico reboot.
   Fix matÃ©riel : gros condensateur (1000 ÂµF) entre VSYS et GND, ou alim Pico sÃ©parÃ©e (powerbank USB) de la batterie moteurs.

## 5d. Dual core

- **MicroPython** : `_thread.start_new_thread()` utilise le 2e cÅ“ur du RP2040 (1 thread/cÅ“ur). `main.py` actuel : core1 = moteurs 100 Hz, core0 = WiFi/TCP, consigne partagee par `_thread.allocate_lock()`.
- **C (Pico SDK)** : `firmware_c/` pour plus de perfs (multicore + lwIP threadsafe).

MicroPython n'utilise qu'un cÅ“ur du RP2040. Pour les 2 cÅ“urs â†’ **C/C++ (pico-sdk)** :
- `firmware_c/` : core0 = WiFi AP + TCP, core1 = boucle moteurs I2C 100 Hz (`multicore_launch_core1`), consigne partagee par spinlock.
- Build : `export PICO_SDK_PATH=...; cmake -B build && cmake --build build` â†’ `rover_fw.uf2` (flasher en BOOTSEL).

## 5e. Capteurs carte (ultrason + servo + IMU)

- Servo SG90 = **GP22** (PWM 50 Hz), SRF05 : Trig **GP16**, Echo **GP17**, MPU-6050 : **I2C1 GP6/GP7 @ 0x68**.
- Commandes WiFi : `scan` (ponctuel) ; **`scan_start` / `scan_stop`** (scan continu non bloquant) ; `imu` ; **`dist`** â†’ `dist <m>` (encodeurs Yahboom reg 0x20+, TT: 45Ã—13 imp/tour, roue 68 mm) ; **`go <m>`** â†’ avance de m mÃ¨tres avec arrÃªt auto (watchdog nourri), renvoie `go_end <m>`.
- App : onglet Carte avec **mapping manuel** (âœï¸ Murs: clic pour poser des murs, sauvegardÃ©s avec les positions), bouton **Avancer de X m**.
- Onglet **Carte** de l'app : carte polaire (0Â°=avant, portÃ©e 4 m), points rouges = obstacles.

## 5f. Audit massif (tests headless)

`test_massif.py` : 17/17 OK â€” artefacts (mur conservÃ©, outliers supprimÃ©s, 0 doublon, perf 4800 pts < 2 s), parsing rÃ©seau avec chunks coupÃ©s, sauvegarde positions JSON, mock Pico (protocole complet), combos clavier. Lint pyflakes clean. Bugs corrigÃ©s : buffer de lignes TCP, doublons de points, clavier capturÃ© dans les champs texte, bouton non rÃ©activÃ© si dÃ©couverte Ã©choue, POS_FILE Ã  cÃ´tÃ© de l'exe, lambda tardif.

## 5g. Anti-patinage

Dans la boucle moteurs (core1, 100 Hz) : lit les 4 encodeurs, calcule la vitesse de chaque roue, et si une roue dÃ©passe la mÃ©diane de +35 % dans le mÃªme sens â†’ sa consigne est rÃ©duite Ã  60 %. Constantes : `ANTI_PATINAGE`, `SEUIL_PATINAGE`, `FACTEUR_CORRECTION`.

## 5h. IdÃ©e en rÃ©serve : relais par smartphone embarquÃ©

Non implÃ©mentÃ©. Un tÃ©lÃ©phone sur le rover pourrait servir de relai :
- **local** : hotspot 2,4 GHz du tel â†’ Pico (portÃ©e ~10â€“30 m) ;
- **internet** : tel en 4G + relai TCP public (ngrok/serveur perso) â†’ PC contrÃ´le le rover Ã  distance (latence 50â€“200 ms).
Utile si le rÃ©seau Ã©cole est en 802.1X (Pico incapable de s'y connecter seule ; le PC fait dÃ©jÃ  le pont actuellement).

## 6. Fichiers du projet

- **`main.py`** : **tout nouveau code s'Ã©crit ici** (s'exÃ©cute au boot, sans PC) â€” actuellement : BLE + commandes moteurs + carre test au boot si BOOTSEL appuye
- `rover_app.py` : **appli PC** (customtkinter -> .exe PyInstaller), pilotage WiFi RoverAP
- `test_app.py` : **tests extensifs** automatises : `python test_app.py [IP]` (ping, 8 directions, rotations, vitesses, robustesse, --start pour le carre)
- `rover_pc.py` : ancien client BLE console
- `mistrale.py` : ancien test (ne plus y toucher)
- `Test.py` : test du bouton BOOTSEL
- `blink.py` : hello world LED seule
