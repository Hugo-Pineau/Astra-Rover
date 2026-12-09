# ðŸ”Œ CONNEXION_CABLE.md â€” lien CÃ‚BLE : PC â†’ Tailscale â†’ tÃ©lÃ©phone â†’ **USB CDC** â†’ rover

> Nouvelle mÃ©thode de connexion (2026) pour **supprimer la latence rÃ©seau des commandes**.
> La vidÃ©o MJPEG reste sur le WiFi hotspot Â« RoverPC Â» ; les **commandes** passent par le
> **cÃ¢ble USB** du tÃ©lÃ©phone vers la Pico W. Les deux flux sont physiquement sÃ©parÃ©s, donc
> les commandes ne sont plus coincÃ©es derriÃ¨re la file d'attente du flux vidÃ©o.
>
> **Aucun fichier existant n'a Ã©tÃ© modifiÃ©** : ce document et les deux fichiers ci-dessous
> sont les seuls ajouts (GUIDE.md / ROADMAP.md / firmware / webapp / app existante intacts).

| Fichier | RÃ´le | Ã‰tat |
|---|---|---|
| `app/rover_usb_relay.py` | **nouveau** â€” relais PC : Ã©coute `127.0.0.1:14242`, forward vers `tÃ©lÃ©phone:19090` (Tailscale). Reconnexion auto, `stop` prioritaire, file hors ligne non-motion. TestÃ© (48/48). | âœ… testÃ© |
| `_hors_phase1/android/app/src/main/java/com/astrarover/app/UsbRelay.kt` | **nouveau** â€” service Android `dataSync` : USB host â†’ port CDC du rover, `ServerSocket` 19090, multi-clients (1 actif / N lecture seule), BroadcastReceiver USB, reconnexion. | â³ Ã  compiler (dÃ©pendance Gradle Ã  ajouter, voir Â§6.1) |
| `CONNEXION_CABLE.md` | ce document | â€” |

---

## 1. Pourquoi, et ce que Ã§a change

### 1.1 Le problÃ¨me mesurÃ©

Chemin **actuel** (variante A de GUIDE.md Â§8) :

```
PC â”€â”€Tailscaleâ”€â”€â–º tÃ©lÃ©phone â”€â”€WiFi hotspotâ”€â”€â–º rover :4242
                        â–²
                        â””â”€â”€ le MJPEG (~30 fps, 320Ã—240 q55) sature le mÃªme lien WiFi
```

Les trames vidÃ©o et les `move` partagent la mÃªme file d'attente cÃ´tÃ© tÃ©lÃ©phone/hotspot :
quand le MJPEG occupe la liaison, un `move` peut attendre **2â€“3 s** (mesurÃ© au joystick).
Aggravant : le firmware n'accepte **qu'un seul client TCP** et **stoppe les moteurs Ã  la
perte du client** â†’ toute gigue se traduit par des Ã -coups.

### 1.2 Le nouveau chemin

```
        â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ vidÃ©o (inchangÃ©e) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
        â”‚                                                                       â”‚
   PC â”€â”€â”¼â”€â”€WiFi/Tailscaleâ”€â”€â–º tÃ©lÃ©phone :8081 (MjpegServer, pull/push)           â”‚
        â”‚                                                                       â”‚
        â””â”€â”€ commandes (nouveau) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜

   app PC                  relais PC                    tÃ©lÃ©phone embarquÃ©          rover
 â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”   TCP     â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  Tailscale   â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”  USB   â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”
 â”‚rover_appâ”‚â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–ºâ”‚rover_usb_relayâ”‚â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â–ºâ”‚ UsbRelay (serviceâ”‚â”€â”€CDCâ”€â”€â–ºâ”‚ Pico W â”‚
 â”‚ client  â”‚127.0.0.1  â”‚  :14242       â”‚ 100.x:19090  â”‚  dataSync)       â”‚ ttyACM0â”‚ consoleâ”‚
 â”‚ _pc.py  â”‚â—„â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”‚               â”‚â—„â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”‚  ServerSocket    â”‚â—„â”€â”€â”€â”€â”€â”€â”€â”‚  USB   â”‚
 â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  lignes   â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜   lignes     â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜  115200â””â”€â”€â”€â”€â”€â”€â”€â”€â”˜
                                                          â–²
                                              cÃ¢ble USB (donnÃ©es + alim du Pico)
```

Trois ruptures de couche, chacune utile :

1. **Le WiFi ne porte plus que la vidÃ©o** â†’ plus de contention commandes/vidÃ©o.
2. **Le saut Tailscale est un simple TCP keep-alive** (WireGuard, 10â€“40 ms direct ;
   60â€“150 ms si DERP) au lieu d'un aller-retour applicatif vers la Pico.
3. **USB CDC = latence sÃ©rie** : ~1â€“3 ms de bout en bout tÃ©lÃ©phoneâ†’rover. La latence
   perÃ§ue devient celle du tailnet, sans les 2â€“3 s de mise en file.

RÃ©serve honnÃªte : le cÃ¢ble **n'annule pas** la latence Tailscale du premier saut. Il la rend
**stable** (pas de pics) et **dÃ©charge** le lien WiFi. Les valeurs attendues sont au Â§8.

---

## 2. Trois flux, trois ports

| Flux | Sens | Transport | Port | Auth |
|---|---|---|---|---|
| Commandes (nouveau) | PC â†’ tel | Tailscale TCP | **19090** | aucune (tailnet = frontiÃ¨re de confiance) ; `--token` dispo cÃ´tÃ© PC |
| Commandes (local PC) | app PC â†’ relais | TCP loopback | **14242** | banniÃ¨re `hello` puis `auth` relayÃ©e |
| VidÃ©o (inchangÃ©) | tel â†’ PC | WiFi/Tailscale | 8081 (pull) / 9090 (push) | aucune |
| Ancien chemin (conservÃ©) | PC â†’ tel â†’ rover | Tailscale + WiFi | 4242 | token firmware |

Le port **14242** est dÃ©jÃ  celui du faux rover des tests (`conn_watchdog.py --simulate`,
`relay_check.py`) : cohÃ©rent, et **jamais** utilisÃ© en production par le firmware.
`19090` a Ã©tÃ© choisi hors des plages dÃ©jÃ  prises (4242 TCP/TLS, 4243, 8080, 8081, 9090).

---

## 3. Protocole du lien PC â†” tÃ©lÃ©phone

Lignes texte terminÃ©es par `\n`, comme le firmware. **Le prÃ©fixe `@` est rÃ©servÃ©** : il
n'est jamais Ã©crit sur le CDC et le firmware n'en produit jamais (`ok`, `err`, `status`,
`tl`, `pt`, `warn`, `hello` uniquement).

| Sens | Ligne | Signification |
|---|---|---|
| tel â†’ PC | `@ready proto=1 cdc=/dev/ttyACM0` | service prÃªt, CDC ouvert (Ã  l'accept) |
| tel â†’ PC | `@ready proto=1 cdc=none` | service prÃªt, **CDC absent** (cÃ¢ble dÃ©branchÃ©) |
| PC â†’ tel | `@ping` | keepalive (toutes les 3 s par dÃ©faut) |
| tel â†’ PC | `@pong` | rÃ©ponse immÃ©diate (le service est vivant) |
| tel â†’ PC | `@cdc up` / `@cdc down` | le port sÃ©rie vient d'ouvrir / de tomber |
| tel â†’ PC | `@readonly` | ce client n'a pas le droit d'Ã©crire |
| tel â†’ PC | `@err <raison>` | `cdc_down`, `readonly`, `rate_limit`, `unknown_control` |
| PC â†’ tel | `@reset` | demande de rÃ©ouverture du port CDC |
| PC â†’ tel | `<ligne rover>` | Ã©crite telle quelle sur le CDC (`stop`, `move 30 0 0`â€¦) |
| tel â†’ PC | `<ligne CDC>` | diffusÃ©e telle quelle (`ok auth`, `pong`, `status â€¦`) |

CÃ´tÃ© client local (l'app PC), le relais **se fait passer pour le rover** : banniÃ¨re
`hello usb-relay proto=1`, puis les lignes. `app/rover_app.py` et `app/client_pc.py`
fonctionnent **sans modification** en pointant sur `127.0.0.1:14242`.

### 3.1 Politique de sÃ©curitÃ© Â« stop Â» (identique Ã  `conn_watchdog.py`)

| Situation | Comportement |
|---|---|
| (Re)connexion du lien tÃ©lÃ©phone | `stop` envoyÃ© **en premier**, **avant** la file |
| Consigne moteur (`move`, `mot`, `go`, `turn`, `play`) hors ligne | **refusÃ©e** (`err offline_motion`), jamais mise en file, jamais rejouÃ©e |
| Commande non-motion hors ligne (`status`, `help`â€¦) | mise en file (32 max), rejouÃ©e aprÃ¨s le `stop` de reconnexion |
| `stop` soumis par un client | Ã©crit **immÃ©diatement**, jamais mis en file (prioritÃ© absolue) |
| Le client local actif disparaÃ®t (app fermÃ©e, crash) | `stop` envoyÃ© |
| Le client TCP actif disparaÃ®t cÃ´tÃ© tÃ©lÃ©phone | `stop` envoyÃ© sur le CDC |
| Ouverture du port CDC (dÃ©marrage, rebranchement) | `stop` envoyÃ© (le CDC n'a **aucune** auth) |

RÃ¨gle projet rappelÃ©e par GUIDE.md Â§8 : **on ne rejoue jamais une consigne moteur aprÃ¨s une
reconnexion**. Les deux implÃ©mentations (PC et tÃ©lÃ©phone) appliquent cette rÃ¨gle.

---

## 4. PrÃ©requis

### 4.1 MatÃ©riel

- **CÃ¢ble USB de donnÃ©es** (pas un cÃ¢ble Â« charge seule Â») entre le tÃ©lÃ©phone et la Pico W.
- TÃ©lÃ©phone **compatible USB host / OTG** (quasi tous les Android â‰¥ 7 ; certains bloquent
  l'OTG en mode Â« charge uniquement Â», voir Â§9).
- Le Pico W est **alimentÃ© par le tÃ©lÃ©phone** via ce cÃ¢ble (â‰ˆ 30â€“60 mA au repos).
- âš ï¸ **Autonomie** : avec le Pico sur le port USB, le tÃ©lÃ©phone **ne se charge plus** par ce
  port. PrÃ©voir une charge sans fil, une coque batterie, ou un cÃ¢ble OTG en Y
  (alimentation + donnÃ©es) si l'autonomie devient un problÃ¨me.

### 4.2 Logiciel

| OÃ¹ | PrÃ©requis |
|---|---|
| Pico W | firmware â‰¥ build 1415, `stdio_init_all()` actif â†’ **console USB CDC** (`/dev/ttyACM0`, COMx sur Windows). Rien Ã  changer : le canal existe dÃ©jÃ  (GUIDE.md Â§6.1). |
| TÃ©lÃ©phone | Android â‰¥ 7 (minSdk 24), appli AstraRover installÃ©e **avec `UsbRelay.kt`** (Â§6.1), Tailscale connectÃ© (IP `100.x`), hotspot Â« RoverPC Â» actif pour la vidÃ©o. |
| PC | Python 3.12 (dÃ©jÃ  requis), Tailscale connectÃ© au mÃªme tailnet, `adb` pour le dÃ©ploiement. |
| Tailscale | ACL autorisant `PC â†’ tÃ©lÃ©phone:19090`. Aucun rÃ©glage de route nÃ©cessaire : c'est le tÃ©lÃ©phone qui est joint directement (il est dÃ©jÃ  `<IP-TEL-TAILSCALE>` dans GUIDE.md Â§8). |

### 4.3 Ce qu'il **ne faut pas** toucher

- Ne **pas** dÃ©sactiver Â« Bloquer les connexions hors VPN Â» â†’ Ã§a couperait le hotspot
  (dÃ©jÃ  signalÃ© GUIDE.md Â§8).
- Ne **pas** exposer le port 19090 sur Internet (voir Â§10).

---

## 5. Vue d'ensemble de la mise en service

```
1. compiler l'APK avec UsbRelay    â†’  Â§6.1  (dÃ©pendance Gradle + manifeste)
2. installer et dÃ©marrer le service â†’  Â§6.2  (adb)
3. brancher le Pico, autoriser l'USB â†’  Â§6.3
4. lancer le relais PC              â†’  Â§6.4
5. configurer l'app PC (127.0.0.1:14242) â†’ Â§7
6. tester (ping/status/move/stop, RTT)   â†’ Â§8
```

---

## 6. Mise en service pas Ã  pas

### 6.1 Compiler l'APK avec le service `UsbRelay`

Le fichier `UsbRelay.kt` est livrÃ© **seul** (on ne modifie pas `build.gradle` ici). Trois
ajouts sont nÃ©cessaires dans le projet Android `_hors_phase1/android/` :

**a) `android/app/build.gradle` â€” dÃ©pendance sÃ©rie USB (mik3y) :**

```gradle
dependencies {
    implementation 'androidx.core:core-ktx:1.13.1'
    implementation 'androidx.appcompat:appcompat:1.7.0'
    // AJOUT â€” USB host / CDC-ACM (usb-serial-for-android de mik3y)
    implementation 'com.github.mik3y:usb-serial-for-android:3.8.1'
}
```

**b) `android/settings.gradle` â€” dÃ©pÃ´t JitPack (la lib n'est pas sur Maven Central) :**

```gradle
dependencyResolutionManagement {
    repositories {
        google()
        mavenCentral()
        maven { url 'https://jitpack.io' }   // AJOUT
    }
}
```

**c) `android/app/src/main/AndroidManifest.xml` :**

```xml
<manifest xmlns:android="http://schemas.android.com/apk/res/android">
    <!-- ... permissions existantes ... -->
    <uses-feature android:name="android.hardware.usb.host" android:required="false" />
    <uses-permission android:name="android.permission.FOREGROUND_SERVICE_DATA_SYNC" />

    <application ...>
        <!-- ... activity + CamService existants ... -->
        <service
            android:name=".UsbRelay"
            android:exported="false"
            android:foregroundServiceType="dataSync" />
    </application>
</manifest>
```

**d) DÃ©marrage depuis l'UI** (dans `MainActivity.kt`, quand on le souhaite) :

```kotlin
UsbRelay.demarrer(this)     // dÃ©marre le service (notification Â« lien cÃ¢ble USB Â»)
UsbRelay.arreter(this)      // l'arrÃªte
// Ã©tat visible : UsbRelay.cdcPath, UsbRelay.clientsConnectes, UsbRelay.dernierErreur
```

Puis compiler comme d'habitude (GUIDE.md Â§11) :

```powershell
cd _hors_phase1\android
.\build_apk.bat          # ou ouvrir le dossier dans Android Studio
# APK : android\app\build\outputs\apk\debug\app-debug.apk
```

> Sans cet ajout Gradle, `UsbRelay.kt` ne compile pas (imports `com.hardware.usb.serial.*`).
> Les autres fichiers Kotlin du projet ne sont pas affectÃ©s.

### 6.2 Installer, dÃ©marrer le service

```powershell
$adb = "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe"     # adapter si besoin

& $adb devices                          # le tÃ©lÃ©phone doit Ãªtre Â« device Â» (pas Â« unauthorized Â»)
& $adb install -r _hors_phase1\android\app\build\outputs\apk\debug\app-debug.apk

# dÃ©marrer le service (foreground, type dataSync)
& $adb shell am start-foreground-service -n com.astrarover.app/.UsbRelay

# vÃ©rifier : Ã©coute TCP + Ã©tat
& $adb logcat -s UsbRelay            # doit afficher : service dÃ©marrÃ©, Ã©coute TCP 19090
& $adb shell "cat /proc/net/tcp | grep 4A92"   # 19090 = 0x4A92, ligne avec Ã©tat 0A (LISTEN)
```

> âš ï¸ **Si le Pico est branchÃ© sur le tÃ©lÃ©phone, `adb` par USB ne fonctionne plus** (le
> tÃ©lÃ©phone est en mode hÃ´te). Deux solutions : dÃ©brancher le Pico pendant le dÃ©ploiement,
> ou passer `adb` en WiFi (`adb tcpip 5555` puis `adb connect <ip-tel>:5555`).

### 6.3 Brancher le Pico et autoriser l'USB

1. Brancher le cÃ¢ble **tÃ©lÃ©phone â†” Pico**.
2. Android affiche **Â« Autoriser l'application AstraRover Ã  accÃ©der au pÃ©riphÃ©rique USB ? Â»**
   â†’ **OK** (cocher Â« Toujours Â» si proposÃ©).
   `logcat -s UsbRelay` doit alors montrer :
   ```
   broadcast USB : android.hardware.usb.action.USB_DEVICE_ATTACHED
   permission USB demandÃ©e pour /dev/bus/usb/001/002
   permission USB : accordÃ©e
   CDC ouvert : usb:2e8a:000a
   CDC <- stop
   ```
3. Si le dialogue n'apparaÃ®t pas : `adb shell dumpsys usb | Select-String -Pattern "2e8a"` pour
   vÃ©rifier que le pÃ©riphÃ©rique est vu en mode **hÃ´te**. Sinon le tÃ©lÃ©phone n'est pas en mode
   hÃ´te (voir Â§9).

### 6.4 Lancer le relais PC

```powershell
cd "C:\ALL\Cours\AERO 2\Rover\Documents Mistral\Astra-Rover"

# remplacer par l'IP Tailscale rÃ©elle du tÃ©lÃ©phone (<IP-TEL-TAILSCALE> dans GUIDE.md Â§8)
py app\rover_usb_relay.py --phone <IP-TEL-TAILSCALE> --verbose
#   -> [12:00:00] connectÃ© Ã  <IP-TEL-TAILSCALE>:19090 (cdc=True)
#   -> [12:00:00] stop de sÃ©curitÃ© envoyÃ© Ã  la (re)connexion
#   -> [12:00:00] relais Ã  l'Ã©coute sur 127.0.0.1:14242 -> tÃ©lÃ©phone <IP-TEL-TAILSCALE>:19090
```

Options utiles :

| Option | Effet |
|---|---|
| `--phone H` | host Tailscale du tÃ©lÃ©phone (ou env `ROVER_PHONE_TS`) |
| `--local-port P` | port local (dÃ©faut **14242**, `0` = Ã©phÃ©mÃ¨re, affichÃ© au dÃ©marrage) |
| `--token T` | exige `auth <T>` des clients **locaux** (dÃ©fense en profondeur, Â§10) |
| `--heartbeat 3` / `--hb-timeout 3` | keepalive `@ping`/`@pong` (dÃ©tection de panne) |
| `--e2e 5` | sonde `ping` bout-en-bout toutes les 5 s â†’ `last_rtt_ms` |
| `--no-queue` | aucune file hors ligne (Ã©chec propre immÃ©diat) |
| `--simulate` | faux tÃ©lÃ©phone local (dÃ©mo/tests sans matÃ©riel) |
| `--json` | bilan en JSON Ã  la sortie |

> Le port local est **exclusif** (bind Windows `SO_EXCLUSIVEADDRUSE`) : un deuxiÃ¨me relais
> sur 14242 Ã©choue avec `OSError: Ã©coute impossible sur 127.0.0.1:14242`. C'est voulu :
> deux programmes qui pilotent le rover en alternance, c'est un accident.

### 6.5 En autostart (optionnel)

Le relais peut tourner en tÃ¢che de fond ; il ne rejoue **jamais** de consigne moteur, donc le
laisser actif est sans risque. Pour le dÃ©marrer avec Windows, un raccourci dans
`shell:startup` suffit :

```
pyw -3.12 "C:\ALL\...\Astra-Rover\app\rover_usb_relay.py" --phone <IP-TEL-TAILSCALE>
```

---

## 7. Profil PC Ã  utiliser : `127.0.0.1:14242`

Le relais **Ã©mule le rover** cÃ´tÃ© client : l'app PC ne sait pas qu'elle parle Ã  un cÃ¢ble.

### 7.1 App graphique (`app/rover_app.py`)

`rover_app.py` prend le **port** dans la variable d'environnement `ROVER_PORT` (le port des
profils `rover_conn.json` sert au relais d'infos, pas au socket). Donc :

```powershell
$env:ROVER_PORT = '14242'
$env:ROVER_HOST = '127.0.0.1'      # ou : py app\rover_app.py 127.0.0.1
py app\rover_app.py
```

L'app affiche la banniÃ¨re `hello usb-relay proto=1`, puis `ok auth` (l'`auth` est relayÃ©e au
CDC, qui rÃ©pond `ok auth` sans vÃ©rifier : voir Â§10).

### 7.2 Client CLI (`app/client_pc.py`) et diagnostic (`infra/pc/relay_check.py`)

```powershell
py app\client_pc.py --host 127.0.0.1 --port 14242 --cmd ping --cmd status
py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 20
```

### 7.3 IntÃ©gration future : profil `cable` dans `rover_conn.py`

Aujourd'hui : `ROVER_PORT=14242` suffit, **aucune modification de code**. Quand on voudra un
profil nommÃ© (bouton dans l'UI), il faudra ajouter `'cable'` au tuple `PROFILS` de
`app/rover_conn.py` (fichier **existant**, donc hors de cette livraison) et faire lire le
port du profil par `rover_app.py`. Voir Â§12.

---

## 8. Tests

### 8.1 Tests locaux du relais PC (sans matÃ©riel) â€” âœ… 48/48

Script : `%TEMP%\astra_rover\test_rover_usb_relay.py` (faux tÃ©lÃ©phone **indÃ©pendant**,
implÃ©mentÃ© dans le script, pas celui du module â€” pour ne pas tester le module avec lui-mÃªme).

```powershell
py %TEMP%\astra_rover\test_rover_usb_relay.py
```

| # | Test | RÃ©sultat mesurÃ© |
|---|---|---|
| 1 | banniÃ¨re + `auth` â†’ `ok auth`, `status`, `move`, `stop`, 20 ping/pong | **RTT local min 0,12 / moy 0,19 / max 0,49 ms** (gigue 0,10 ms) |
| 2 | panne de 1,5 s : `move`/`go` refusÃ©s (`offline_motion`), `status`/`help` en file, reconnexion â†’ **`stop` en 1re ligne** puis `status`,`help` dans l'ordre, **aucune consigne moteur rejouÃ©e** | âœ… |
| 3 | 3 pannes de 0,6 s : 4 connexions servies, **1 `stop` par (re)connexion**, backoff bornÃ©, **jamais d'abandon** | âœ… |
| 4 | CDC absent (`@err cdc_down`) : `move` refusÃ© cÃ´tÃ© relais, client prÃ©venu `err offline_motion`, prÃ©fixe `@` refusÃ© (`err reserved`) | âœ… |
| 5 | 2e client local = **lecture seule** (`err readonly`), flux rover diffusÃ© aux deux | âœ… |
| 6 | port local dÃ©jÃ  pris â†’ `OSError` (pas de 2e relais) | âœ… |
| 7 | CLI `--simulate --cmd ping/status/stop --json` | âœ… (rc=0, `last_rtt_ms` rempli) |
| 8 | latence injectÃ©e 20 ms â†’ RTT mesurÃ© | **21,0 ms** (min 20,8 / max 21,2) ; sonde auto `last_rtt_ms=21,0` |

Compilation :

```powershell
py -3.12 -m py_compile app\rover_usb_relay.py    # OK
```

### 8.2 Sur matÃ©riel â€” sÃ©quence recommandÃ©e

Ã€ exÃ©cuter dans l'ordre, en gardant `logcat -s UsbRelay` ouvert sur le tÃ©lÃ©phone.

| Ã‰tape | Commande (PC) | Attendu | Si Ã©chec |
|---|---|---|---|
| 1. tailnet | `tailscale ping <IP-TEL-TAILSCALE>` | `pong` direct (< 40 ms), sinon `via DERP` | Â§9 Â« DERP Â» |
| 2. service | `adb shell "cat /proc/net/tcp \| grep 4A92"` | une ligne `0A` (LISTEN) | service non dÃ©marrÃ© â†’ Â§6.2 |
| 3. CDC | `adb logcat -s UsbRelay` | `CDC ouvert : usb:2e8a:000a` | Â§9 Â« CDC non dÃ©tectÃ© Â» |
| 4. relais | `py app\rover_usb_relay.py --phone <IP-TEL-TAILSCALE> --verbose` | `connectÃ© â€¦ (cdc=True)` | relais en boucle â†’ Â§9 |
| 5. `ping` | `py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 20` | 20/20, `OK â€” RTT moy â€¦ ms` | |
| 6. `status` | `py app\client_pc.py --host 127.0.0.1 --port 14242 --cmd status` | `status uptime_s=â€¦ wifi=â€¦ ip=10.194.178.52 â€¦` | |
| 7. `move` | `â€¦ --cmd "move 20 0 0"` puis `â€¦ --cmd stop` | `ok move` (ou `err obstacle` < 25 cm) puis arrÃªt immÃ©diat | obstacle/lockout |
| 8. `stop` | `â€¦ --cmd stop` | moteurs coupÃ©s **immÃ©diatement** | voir Â§9 |
| 9. RTT rÃ©el | relais `--verbose --json` | `last_rtt_ms` â‰ˆ **10â€“20 ms** direct, 60â€“150 ms en DERP | |

**Mesure de RTT propre** (sans passer par l'app) :

```powershell
# cÃ´tÃ© PC, Ã  travers le relais (donc PC -> tel -> CDC -> rover)
py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 30 --json
```

RepÃ¨res : `relay_check.py` juge `< 60 ms` bon et `< 150 ms` acceptable (mÃªmes seuils que
`infra/pc/relay_check.py`). En cÃ¢ble direct, on attend **10â€“20 ms** (le saut Tailscale).

### 8.3 Ce qui n'a pas pu Ãªtre testÃ© ici

- **`UsbRelay.kt` non compilÃ©** (pas de Gradle ni de SDK Android dans cet environnement) :
  la syntaxe et l'Ã©quilibrage des blocs ont Ã©tÃ© vÃ©rifiÃ©s (`{}`, `()`, `[]` Ã©quilibrÃ©s,
  681 lignes), les API utilisÃ©es sont celles de `usb-serial-for-android` 3.8.1
  (`UsbSerialProber.getDefaultProber().findAllDrivers()`, `UsbSerialPort.read(byte[],int)`,
  `write(byte[],int)`, `setParameters`, `setDTR`, `setRTS`). **Le premier build doit Ãªtre
  fait dans Android Studio** et l'APK installÃ© avant les tests du Â§8.2.
- Les mesures `10â€“20 ms` sont des **attentes** basÃ©es sur le Â§8.1 (0,19 ms en local, 21 ms
  avec 20 ms injectÃ©s) + la latence tailnet documentÃ©e dans GUIDE.md Â§8 ; elles restent Ã 
  confirmer sur le rover rÃ©el.

---

## 9. DÃ©pannage

| SymptÃ´me | Cause probable | RemÃ¨de |
|---|---|---|
| Dialogue de permission USB jamais affichÃ© | tÃ©lÃ©phone **pas en mode hÃ´te** (OTG dÃ©sactivÃ©, cÃ¢ble charge seule, hub) | tester un autre cÃ¢ble ; activer l'OTG dans les rÃ©glages ; `adb shell dumpsys usb` doit lister `2e8a` en hÃ´te |
| `aucun pÃ©riphÃ©rique CDC dÃ©tectÃ©` en boucle | cÃ¢ble **donnÃ©es** absent, Pico non alimentÃ©, ou firmware sans `stdio_init_all()` | changer de cÃ¢ble ; vÃ©rifier que le Pico boote (LED) ; `getDefaultProber()` ne voit que les CDC connus â†’ vÃ©rifier vendor `2e8a` |
| `permission USB refusÃ©e` | l'utilisateur a refusÃ©, ou permission perdue aprÃ¨s dÃ©branchage | dÃ©brancher/rebrancher, accepter Â« Toujours Â» ; redÃ©marrer le service |
| `Ã©coute 19090 impossible` | port pris par une autre appli, ou service dÃ©jÃ  lancÃ© | `adb shell "cat /proc/net/tcp \| grep 4A92"` ; fermer l'autre instance |
| Relais PC : `tÃ©lÃ©phone injoignable` en boucle | Tailscale arrÃªtÃ© sur le tÃ©lÃ©phone, ACL, ou service non dÃ©marrÃ© | `tailscale status` des deux cÃ´tÃ©s ; `tailscale ping <IP-TEL-TAILSCALE>` ; Â§6.2 |
| `tailscale ping` OK mais connexion refusÃ©e | un pare-feu Android bloque l'entrÃ©e (cf. GUIDE.md Â§12 pour le MJPEG) | autoriser l'appli dans le pare-feu, ou vÃ©rifier l'ACL Tailscale (les connexions **entrantes** vers le tÃ©lÃ©phone sont filtrÃ©es) |
| **DERP** au lieu de direct (`via DERP`) | NAT strict des deux cÃ´tÃ©s, ports UDP 41641 bloquÃ©s | latence 60â€“150 ms mais **stable** ; ouvrir l'UDP sortant ; le cÃ¢ble reste utilisable (bien mieux que 2â€“3 s) |
| Les commandes marchent, la vidÃ©o non | c'est le comportement attendu si le hotspot tombe | la vidÃ©o repasse par le WiFi : vÃ©rifier `RoverPC` (GUIDE.md Â§8) |
| `move` acceptÃ© mais rover immobile | `lockout=1` (batterie), obstacle < 25 cm, ou `warn tilt` | `status` / `bat` / `dist` (GUIDE.md Â§6.2) |
| Le rover s'arrÃªte alÃ©atoirement | c'est la **sÃ©curitÃ©** : `stop` envoyÃ© Ã  la perte du client (app fermÃ©e, `@ping` manquÃ©) | augmenter `--hb-timeout` si le tailnet est lent ; ne **pas** dÃ©sactiver `stop` |
| `err offline_motion` alors que tout semble branchÃ© | lien considÃ©rÃ© hors ligne (CDC `down`) | `logcat -s UsbRelay` : `@cdc down` ? rebrancher ; `--verbose` cÃ´tÃ© PC |
| RTT correct mais sensation Â« en escalier Â» | joystick 20 Hz + `TCP_NODELAY` OK ; sinon Nagle cÃ´tÃ© tÃ©lÃ©phone | dÃ©jÃ  dÃ©sactivÃ© (`tcpNoDelay = true`) des deux cÃ´tÃ©s |
| `adb` ne voit plus le tÃ©lÃ©phone | le tÃ©lÃ©phone est **hÃ´te USB** (Pico branchÃ©) | dÃ©brancher le Pico ou `adb connect <ip>:5555` |

---

## 10. SÃ©curitÃ©

### 10.1 Le point dur : **le CDC n'a pas d'authentification**

GUIDE.md Â§6.1 le dit : la console USB est un canal de **confiance physique** (`SRC_USB`) â€”
`auth` y rÃ©pond toujours `ok auth` **sans vÃ©rifier** (net.c). ConsÃ©quences :

- Quiconque atteint le port 19090 du tÃ©lÃ©phone **pilote le rover sans token**.
- Donc : **ne jamais exposer 19090 sur Internet** (pas de port-forward, pas de Funnel
  Tailscale, pas de relais public). Le service Ã©coute sur `0.0.0.0` uniquement parce que
  l'interface Tailscale est une interface comme une autre ; la frontiÃ¨re est le **tailnet**.
- CÃ´tÃ© PC, le relais n'Ã©coute que sur **`127.0.0.1`** (dÃ©faut) : jamais le LAN. `--bind`
  existe mais affiche un avertissement explicite.

### 10.2 Mesures appliquÃ©es

| Risque | Mesure |
|---|---|
| Exposition Internet | Ã©coute Tailscale uniquement, aucun port-forward ; ACL Tailscale limitÃ©e au PC |
| Autre processus local sur le PC | bind `127.0.0.1` ; option `--token` (auth locale, 5 essais) ; port exclusif (pas de 2e relais) |
| Client TCP non autorisÃ© sur le tÃ©lÃ©phone | ACL Tailscale ; **un seul** client peut Ã©crire, les autres en lecture seule ; client muet > 20 s fermÃ© |
| Injection de lignes de contrÃ´le | prÃ©fixe `@` rÃ©servÃ©, refusÃ© cÃ´tÃ© client (`err reserved`) et jamais Ã©crit sur le CDC |
| Emballement de commandes | garde-fou 200 lignes/s cÃ´tÃ© tÃ©lÃ©phone (`@err rate_limit`) ; le firmware n'a **pas** de rate-limit sur l'USB |
| Fuite de token dans les logs | `logcat` remplace `auth <token>` par `auth ***` (le CDC n'en a pas besoin) |
| Consigne moteur fantÃ´me | jamais de rejeu moteur ; `stop` Ã  chaque (re)connexion, perte de client, ouverture du port |
| ArrÃªt brutal | `stop` aussi dans `nettoyer()` (arrÃªt du service) |

### 10.3 Ce qu'il faudra faire cÃ´tÃ© firmware (plus tard)

1. **Token sur le CDC** : accepter `auth <token>` sur `SRC_USB` et refuser les commandes
   moteur sans auth (le CDC restant utilisable en local pour `help`/`status`).
   â†’ supprime la dÃ©pendance totale au tailnet.
2. **Rate-limit USB** : appliquer le mÃªme `20 cmd/s` que TCP/BLE (aujourd'hui contournÃ©
   par `SRC_USB`).
3. Optionnel : `stop` obligatoire si aucune commande depuis N s sur le canal USB
   (dead-man), comme le dead-man 3 s des moteurs.

Tant que (1) n'est pas fait, **le cÃ¢ble est un canal de confiance** : le traiter comme tel
(un seul PC autorisÃ© dans l'ACL, tÃ©lÃ©phone non prÃªtÃ©).

---

## 11. Risques et limites connus

| Risque | Impact | Mitigation / statut |
|---|---|---|
| `UsbRelay.kt` non compilÃ© dans cet environnement | premier build possiblement Ã  corriger | Â§8.3, code revu API par API ; build Studio Ã  faire |
| Autonomie du tÃ©lÃ©phone (plus de charge par USB) | session courte | charge sans fil / cÃ¢ble Y / batterie externe |
| Un seul client peut Ã©crire (par conception) | un moniteur ne peut pas piloter | comportement voulu (Â§3.1) |
| Tailscale en DERP | 60â€“150 ms au lieu de 10â€“40 | toujours **stable**, trÃ¨s en dessous des 2â€“3 s actuelles |
| Perte du tailnet | commandes coupÃ©es (vidÃ©o aussi) | reconnexion auto + `stop` ; l'ancien chemin 4242 reste disponible (GUIDE.md Â§8 variante A) |
| Port local 14242 dÃ©jÃ  pris par un test `conn_watchdog --simulate` | relais refuse de dÃ©marrer | message clair + `--local-port` |
| Le firmware envoie ses `printf` de boot sur le CDC | bruit dans le flux au dÃ©marrage (lignes `=== BOOT rover_fw ===`) | inoffensif : lignes diffusÃ©es, le client les journalise |
| DÃ©branchement du cÃ¢ble pendant un `move` | mouvement poursuivi jusqu'au dead-man 3 s du firmware | le tÃ©lÃ©phone envoie `stop` dÃ¨s `DETACHED` |

---

## 12. IntÃ©gration future dans GUIDE.md Â§8 (texte Ã  recopier)

> **Section Ã  ajouter dans GUIDE.md Â§8**, aprÃ¨s le tableau des variantes A/B. Aucune
> modification n'est faite ici (contrainte de livraison) ; ce bloc est prÃªt Ã  coller.

```markdown
| **C â€” CÃ‚BLE USB** (nouvelle, 2026) | PC â”€Tailscaleâ”€ tel â”€**USB CDC**â”€ rover | 10â€“40 ms direct (60â€“150 si DERP), **stable** | `app/rover_usb_relay.py`, `android/.../UsbRelay.kt`, `CONNEXION_CABLE.md` |

**Variante C â€” cÃ¢ble USB (sÃ©paration commandes / vidÃ©o).** Le tÃ©lÃ©phone reste la passerelle,
mais les **commandes** ne passent plus par le WiFi : `UsbRelay.kt` (service `dataSync`) ouvre
le port CDC du rover en USB host et sert un TCP **19090** ; le PC lance
`py app\rover_usb_relay.py --phone <IP-TEL-TAILSCALE>`, qui Ã©coute `127.0.0.1:14242` et relaie.
L'app PC se connecte sur `ROVER_HOST=127.0.0.1` + `ROVER_PORT=14242` (banniÃ¨re
`hello usb-relay`, `auth` relayÃ©e). La vidÃ©o MJPEG reste sur le hotspot Â« RoverPC Â» : plus de
contention, donc plus de pics de 2â€“3 s. MÃªme politique `stop` que `conn_watchdog.py`
(`stop` Ã  chaque reconnexion, **jamais** de rejeu de consigne moteur, file limitÃ©e aux
commandes non-motion). âš ï¸ Le CDC **n'a pas d'auth** : ne jamais exposer 19090 hors du tailnet ;
prÃ©voir un token sur `SRC_USB` cÃ´tÃ© firmware. DÃ©tails, tests et dÃ©pannage :
`CONNEXION_CABLE.md`.
```

Autres retouches cohÃ©rentes (Ã  faire dans le mÃªme passage) :

| Fichier / section | Ajout proposÃ© |
|---|---|
| GUIDE.md Â§2 (arborescence) | `app/rover_usb_relay.py` + `CONNEXION_CABLE.md` |
| GUIDE.md Â§6.1 (canaux) | ligne `USB via Tailscale (19090) \| rover_usb_relay.py + UsbRelay.kt \| non (tailnet)` |
| GUIDE.md Â§7.9 / Â§11 (Android) | fichier `UsbRelay.kt` (service `dataSync`, USB host, TCP 19090) + dÃ©pendance `com.github.mik3y:usb-serial-for-android:3.8.1` (JitPack) |
| GUIDE.md Â§13 (tests) | Â« 48/48 vÃ©rifications relais cÃ¢ble (`%TEMP%\astra_rover\test_rover_usb_relay.py`) Â» |
| ROADMAP.md | case Â« variante C cÃ¢ble USB Â» + reste : build APK, auth CDC firmware, profil `cable` |
| `app/rover_conn.py` | profil `cable` (`host=127.0.0.1`, `port=14242`) + lecture du port du profil par `rover_app.py` |

---

## 13. Prochaines Ã©tapes (ordre conseillÃ©)

1. **Builder l'APK** avec la dÃ©pendance Gradle + les 3 lignes de manifeste (Â§6.1) ; corriger
   les Ã©ventuelles erreurs de compilation (le code n'a pas Ã©tÃ© compilÃ© ici).
2. **Valider sur le rover** : Â§8.2 Ã©tapes 1â†’9, noter `last_rtt_ms` rÃ©el (direct vs DERP) et
   comparer avec l'ancien chemin (joystick : avant/aprÃ¨s).
3. **Profil `cable`** dans `app/rover_conn.py` + port lu depuis le profil (Â§7.3) â†’ un bouton
   dans l'UI, plus de variables d'environnement.
4. **Auth CDC cÃ´tÃ© firmware** (Â§10.3, point 1) : `auth <token>` rÃ©ellement vÃ©rifiÃ© sur
   `SRC_USB`, puis rate-limit USB. Ã€ partir de lÃ , le relais pourra transmettre l'`auth` du
   client sans risque et `--token` deviendra la rÃ¨gle.
5. **Supervision** : exposer `UsbRelay.cdcPath`/`clientsConnectes`/`dernierErreur` dans l'UI
   Android (pastille Â« cÃ¢ble OK Â»), et `stats` du relais PC dans l'app (onglet Console).
6. **Basculer la vidÃ©o en push** sur le WiFi uniquement (dÃ©jÃ  en place, GUIDE.md Â§12) et
   vÃ©rifier que les deux flux coexistent sans rÃ©gression.

---

## 14. MÃ©mo des commandes

```powershell
# --- tÃ©lÃ©phone
& $adb shell am start-foreground-service -n com.astrarover.app/.UsbRelay
& $adb logcat -s UsbRelay
& $adb shell "cat /proc/net/tcp | grep 4A92"          # 19090 en Ã©coute

# --- PC : relais
py app\rover_usb_relay.py --phone <IP-TEL-TAILSCALE> --verbose
py app\rover_usb_relay.py --simulate --cmd ping --cmd status   # dÃ©mo sans matÃ©riel

# --- PC : client Ã  travers le cÃ¢ble
$env:ROVER_PORT='14242'; $env:ROVER_HOST='127.0.0.1'; py app\rover_app.py
py app\client_pc.py --host 127.0.0.1 --port 14242 --cmd ping --cmd status --cmd "move 20 0 0" --cmd stop
py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 30

# --- tests locaux du relais (sans matÃ©riel)
py %TEMP%\astra_rover\test_rover_usb_relay.py
py -3.12 -m py_compile app\rover_usb_relay.py
```
