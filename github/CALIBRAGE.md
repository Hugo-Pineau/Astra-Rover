# Calibrage & retour d'expérience — Rover Astra (Pico W + Yahboom Quad-MD)

Ce fichier résume tout ce qu'il faut savoir pour écrire du nouveau code
sans retomber sur les problèmes rencontrés.

## 1. Matériel identifié

| Élément | Référence | Bus / broches | Adresse I2C |
|---|---|---|---|
| Carte principale | Raspberry Pi Pico W | — | — |
| Driver moteurs | **Yahboom 4-Channel Encoder Motor Drive Module** (Quad-MD, STM32F103RCT6) | **I2C0 : SDA=GP4, SCL=GP5** | **0x26** |
| IMU | MPU-6050 sur carte LS2 (IPSA) | I2C1 : SDA=GP6, SCL=GP7 | 0x68 |

⚠️ Ne PAS utiliser GP0/GP1 ni l'adresse 0x08 (hypothèses initiales fausses).

## 2. Protocole I2C du driver Yahboom (0x26)

- Toujours initialiser avec **pull-ups internes + fréquence basse** :
  ```python
  i2c = I2C(0, sda=Pin(4, Pin.IN, Pin.PULL_UP),
            scl=Pin(5, Pin.IN, Pin.PULL_UP), freq=10000)
  ```
  (à 400 kHz sans pull-ups externes → `OSError: [Errno 5] EIO`)
- Registre vitesse **`0x06`** : écrire 8 octets = 4 moteurs × int16 **big-endian**,
  plage **−1000…+1000** (négatif = marche arrière, complément à 2).
  ```python
  i2c.writeto_mem(0x26, 0x06, trame)   # trame = 8 octets
  ```
- Le scan (`i2c.scan()`) peut voir `0x26` alors que les transferts échouent :
  symptôme de pull-ups manquantes ou d'alimentation driver insuffisante.

## 3. Correspondance canaux → roues (constatée au test)

| Canal (octets) | Moteur Yahboom | Roue réelle |
|---|---|---|
| 0 (octets 0-1) | M1 | **arrière gauche** |
| 1 (octets 2-3) | M2 | **avant gauche** |
| 2 (octets 4-5) | M3 | **arrière droit** |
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

- Protocole : −1000…+1000, mais **VITESSE_MAX = 900** pour les futurs programmes (marge batterie).

## 4b. Bouton de la Pico W

- Le seul bouton embarqué est **BOOTSEL**, lisible via `import rp2; rp2.bootsel_button()`.
- ⚠️ Sur ce rover, **la position par défaut (relâché) lit 0, pas 1** — inverser la logique dans les futurs programmes (attendre `== 1` pour détecter l'appui).
- **Ne pas utiliser GP3/GP15** pour un bouton : ces broches sont tirées à 0 en permanence sur ce rover (faux positifs).
- Test du bouton : `Test.py` (LED ON si BOOTSEL appuyé).

## 4c. Signe des moteurs (constaté)

- **avant/arrière inversés** : `avancer()` envoie des vitesses **négatives**.
- Drift latéral droit (Mecanum X) : `moteurs(v, -v, -v, v)` par roue (av_g, ar_g, av_d, ar_d).

## 5. Pièges rencontrés et solutions

| Problème | Cause | Solution |
|---|---|---|
| `EIO` à l'écriture I2C | pull-ups faibles + 400 kHz | pull-ups internes + **10 kHz** |
| Scan vide | batterie LiPo à 4,1 V, régulateur HW-316E (buck) ne sort plus 5 V | batterie chargée (2S ≥ 6,4 V) ou 2× 18650 3,5 Ah |
| Moteurs muets malgré I2C OK | mauvais format de trame (hypothèse 1 octet/moteur) | registre `0x06`, 8 octets int16 |
| Moteurs muets, I2C OK | **batterie non branchée sur la carte Yahboom** (borne DC IN, 7,4 V pour moteurs TT) | toujours alimenter la carte driver séparément |
| `ValueError: bad SCL pin` | GP4 utilisé comme SCL | SDA=GP4 (pin 6), SCL=GP5 (pin 7) uniquement |
| Bouton "ne repond pas" sur GP3/GP15 | broches bloquees a 0 sur ce rover | utiliser **BOOTSEL** via `rp2.bootsel_button()` |
| Carré = escalier | signe de drift inversé + avant/arrière inversés | `avancer` en négatif, `translater_droite = moteurs(v,-v,-v,v)` |

## 5b. Bluetooth (BLE)

- Pico W = **BLE uniquement** (pas de Bluetooth classique). Service UART Nordic :
  - RX (PC→Pico, write) : `6E400002-B5A3-F393-E0A9-E50E24DCCA9E`
  - TX (Pico→PC, notify) : `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`
  - Nom annonce : **PicoRover**
- Commandes texte (ligne terminee par `\n`) : `avant|reculer|gauche|droite [vitesse]`, `stop`, `upload <nom>` + contenu + `EOF`.
- PC : `pip install bleak`, lancer `rover_pc.py`.

## 5c. Stabilité WiFi (bugs résolus)

**Topologie retenue** : le WiFi est hébergé par le **PC** (hotspot Windows « RoverPC », mdp `***REMOVED***`), la Pico s'y connecte en **STA** — bien plus stable que l'AP du CYW43. L'IP du rover est affichée au boot (ex. 192.168.137.x) ; l'app PC la détecte automatiquement (scan du sous-réseau).

Causes du « rover qui ne répond plus / WiFi coupé après quelques secondes » :
1. **Power-save du chip WiFi CYW43** → freeze connu du Pico W. Fix : `ap.config(pm=ap.PM_NONE)`.
2. **Watchdog** : `WDT(timeout=30000)` + `wdt.feed()` dans la boucle (30 s pour laisser passer le carré ~10 s).
3. **Boucle principale protégée** par try/except (une erreur ne tue plus le serveur).
4. **Brownout** : moteurs à fond + WiFi = pic de courant, la batterie chute, la Pico reboot.
   Fix matériel : gros condensateur (1000 µF) entre VSYS et GND, ou alim Pico séparée (powerbank USB) de la batterie moteurs.

## 5d. Dual core

- **MicroPython** : `_thread.start_new_thread()` utilise le 2e cœur du RP2040 (1 thread/cœur). `main.py` actuel : core1 = moteurs 100 Hz, core0 = WiFi/TCP, consigne partagee par `_thread.allocate_lock()`.
- **C (Pico SDK)** : `firmware_c/` pour plus de perfs (multicore + lwIP threadsafe).

MicroPython n'utilise qu'un cœur du RP2040. Pour les 2 cœurs → **C/C++ (pico-sdk)** :
- `firmware_c/` : core0 = WiFi AP + TCP, core1 = boucle moteurs I2C 100 Hz (`multicore_launch_core1`), consigne partagee par spinlock.
- Build : `export PICO_SDK_PATH=...; cmake -B build && cmake --build build` → `rover_fw.uf2` (flasher en BOOTSEL).

## 5e. Capteurs carte (ultrason + servo + IMU)

- Servo SG90 = **GP22** (PWM 50 Hz), SRF05 : Trig **GP16**, Echo **GP17**, MPU-6050 : **I2C1 GP6/GP7 @ 0x68**.
- Commandes WiFi : `scan` (ponctuel) ; **`scan_start` / `scan_stop`** (scan continu non bloquant) ; `imu` ; **`dist`** → `dist <m>` (encodeurs Yahboom reg 0x20+, TT: 45×13 imp/tour, roue 68 mm) ; **`go <m>`** → avance de m mètres avec arrêt auto (watchdog nourri), renvoie `go_end <m>`.
- App : onglet Carte avec **mapping manuel** (✏️ Murs: clic pour poser des murs, sauvegardés avec les positions), bouton **Avancer de X m**.
- Onglet **Carte** de l'app : carte polaire (0°=avant, portée 4 m), points rouges = obstacles.

## 5f. Audit massif (tests headless)

`test_massif.py` : 17/17 OK — artefacts (mur conservé, outliers supprimés, 0 doublon, perf 4800 pts < 2 s), parsing réseau avec chunks coupés, sauvegarde positions JSON, mock Pico (protocole complet), combos clavier. Lint pyflakes clean. Bugs corrigés : buffer de lignes TCP, doublons de points, clavier capturé dans les champs texte, bouton non réactivé si découverte échoue, POS_FILE à côté de l'exe, lambda tardif.

## 5g. Anti-patinage

Dans la boucle moteurs (core1, 100 Hz) : lit les 4 encodeurs, calcule la vitesse de chaque roue, et si une roue dépasse la médiane de +35 % dans le même sens → sa consigne est réduite à 60 %. Constantes : `ANTI_PATINAGE`, `SEUIL_PATINAGE`, `FACTEUR_CORRECTION`.

## 5h. Idée en réserve : relais par smartphone embarqué

Non implémenté. Un téléphone sur le rover pourrait servir de relai :
- **local** : hotspot 2,4 GHz du tel → Pico (portée ~10–30 m) ;
- **internet** : tel en 4G + relai TCP public (ngrok/serveur perso) → PC contrôle le rover à distance (latence 50–200 ms).
Utile si le réseau école est en 802.1X (Pico incapable de s'y connecter seule ; le PC fait déjà le pont actuellement).

## 6. Fichiers du projet

- **`main.py`** : **tout nouveau code s'écrit ici** (s'exécute au boot, sans PC) — actuellement : BLE + commandes moteurs + carre test au boot si BOOTSEL appuye
- `rover_app.py` : **appli PC** (customtkinter -> .exe PyInstaller), pilotage WiFi RoverAP
- `test_app.py` : **tests extensifs** automatises : `python test_app.py [IP]` (ping, 8 directions, rotations, vitesses, robustesse, --start pour le carre)
- `rover_pc.py` : ancien client BLE console
- `mistrale.py` : ancien test (ne plus y toucher)
- `Test.py` : test du bouton BOOTSEL
- `blink.py` : hello world LED seule
