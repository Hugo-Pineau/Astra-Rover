# 🔌 CONNEXION_CABLE.md — lien CÂBLE : PC → Tailscale → téléphone → **USB CDC** → rover

> Nouvelle méthode de connexion (2026) pour **supprimer la latence réseau des commandes**.
> La vidéo MJPEG reste sur le WiFi hotspot « RoverPC » ; les **commandes** passent par le
> **câble USB** du téléphone vers la Pico W. Les deux flux sont physiquement séparés, donc
> les commandes ne sont plus coincées derrière la file d'attente du flux vidéo.
>
> **Aucun fichier existant n'a été modifié** : ce document et les deux fichiers ci-dessous
> sont les seuls ajouts (GUIDE.md / ROADMAP.md / firmware / webapp / app existante intacts).

| Fichier | Rôle | État |
|---|---|---|
| `app/rover_usb_relay.py` | **nouveau** — relais PC : écoute `127.0.0.1:14242`, forward vers `téléphone:19090` (Tailscale). Reconnexion auto, `stop` prioritaire, file hors ligne non-motion. Testé (48/48). | ✅ testé |
| `_hors_phase1/android/app/src/main/java/com/astrarover/app/UsbRelay.kt` | **nouveau** — service Android `dataSync` : USB host → port CDC du rover, `ServerSocket` 19090, multi-clients (1 actif / N lecture seule), BroadcastReceiver USB, reconnexion. | ⏳ à compiler (dépendance Gradle à ajouter, voir §6.1) |
| `CONNEXION_CABLE.md` | ce document | — |

---

## 1. Pourquoi, et ce que ça change

### 1.1 Le problème mesuré

Chemin **actuel** (variante A de GUIDE.md §8) :

```
PC ──Tailscale──► téléphone ──WiFi hotspot──► rover :4242
                        ▲
                        └── le MJPEG (~30 fps, 320×240 q55) sature le même lien WiFi
```

Les trames vidéo et les `move` partagent la même file d'attente côté téléphone/hotspot :
quand le MJPEG occupe la liaison, un `move` peut attendre **2–3 s** (mesuré au joystick).
Aggravant : le firmware n'accepte **qu'un seul client TCP** et **stoppe les moteurs à la
perte du client** → toute gigue se traduit par des à-coups.

### 1.2 Le nouveau chemin

```
        ┌────────────────────────── vidéo (inchangée) ──────────────────────────┐
        │                                                                       │
   PC ──┼──WiFi/Tailscale──► téléphone :8081 (MjpegServer, pull/push)           │
        │                                                                       │
        └── commandes (nouveau) ────────────────────────────────────────────────┘

   app PC                  relais PC                    téléphone embarqué          rover
 ┌─────────┐   TCP     ┌───────────────┐  Tailscale   ┌──────────────────┐  USB   ┌────────┐
 │rover_app│──────────►│rover_usb_relay│─────────────►│ UsbRelay (service│──CDC──►│ Pico W │
 │ client  │127.0.0.1  │  :14242       │ 100.x:19090  │  dataSync)       │ ttyACM0│ console│
 │ _pc.py  │◄──────────│               │◄─────────────│  ServerSocket    │◄───────│  USB   │
 └─────────┘  lignes   └───────────────┘   lignes     └──────────────────┘  115200└────────┘
                                                          ▲
                                              câble USB (données + alim du Pico)
```

Trois ruptures de couche, chacune utile :

1. **Le WiFi ne porte plus que la vidéo** → plus de contention commandes/vidéo.
2. **Le saut Tailscale est un simple TCP keep-alive** (WireGuard, 10–40 ms direct ;
   60–150 ms si DERP) au lieu d'un aller-retour applicatif vers la Pico.
3. **USB CDC = latence série** : ~1–3 ms de bout en bout téléphone→rover. La latence
   perçue devient celle du tailnet, sans les 2–3 s de mise en file.

Réserve honnête : le câble **n'annule pas** la latence Tailscale du premier saut. Il la rend
**stable** (pas de pics) et **décharge** le lien WiFi. Les valeurs attendues sont au §8.

---

## 2. Trois flux, trois ports

| Flux | Sens | Transport | Port | Auth |
|---|---|---|---|---|
| Commandes (nouveau) | PC → tel | Tailscale TCP | **19090** | aucune (tailnet = frontière de confiance) ; `--token` dispo côté PC |
| Commandes (local PC) | app PC → relais | TCP loopback | **14242** | bannière `hello` puis `auth` relayée |
| Vidéo (inchangé) | tel → PC | WiFi/Tailscale | 8081 (pull) / 9090 (push) | aucune |
| Ancien chemin (conservé) | PC → tel → rover | Tailscale + WiFi | 4242 | token firmware |

Le port **14242** est déjà celui du faux rover des tests (`conn_watchdog.py --simulate`,
`relay_check.py`) : cohérent, et **jamais** utilisé en production par le firmware.
`19090` a été choisi hors des plages déjà prises (4242 TCP/TLS, 4243, 8080, 8081, 9090).

---

## 3. Protocole du lien PC ↔ téléphone

Lignes texte terminées par `\n`, comme le firmware. **Le préfixe `@` est réservé** : il
n'est jamais écrit sur le CDC et le firmware n'en produit jamais (`ok`, `err`, `status`,
`tl`, `pt`, `warn`, `hello` uniquement).

| Sens | Ligne | Signification |
|---|---|---|
| tel → PC | `@ready proto=1 cdc=/dev/ttyACM0` | service prêt, CDC ouvert (à l'accept) |
| tel → PC | `@ready proto=1 cdc=none` | service prêt, **CDC absent** (câble débranché) |
| PC → tel | `@ping` | keepalive (toutes les 3 s par défaut) |
| tel → PC | `@pong` | réponse immédiate (le service est vivant) |
| tel → PC | `@cdc up` / `@cdc down` | le port série vient d'ouvrir / de tomber |
| tel → PC | `@readonly` | ce client n'a pas le droit d'écrire |
| tel → PC | `@err <raison>` | `cdc_down`, `readonly`, `rate_limit`, `unknown_control` |
| PC → tel | `@reset` | demande de réouverture du port CDC |
| PC → tel | `<ligne rover>` | écrite telle quelle sur le CDC (`stop`, `move 30 0 0`…) |
| tel → PC | `<ligne CDC>` | diffusée telle quelle (`ok auth`, `pong`, `status …`) |

Côté client local (l'app PC), le relais **se fait passer pour le rover** : bannière
`hello usb-relay proto=1`, puis les lignes. `app/rover_app.py` et `app/client_pc.py`
fonctionnent **sans modification** en pointant sur `127.0.0.1:14242`.

### 3.1 Politique de sécurité « stop » (identique à `conn_watchdog.py`)

| Situation | Comportement |
|---|---|
| (Re)connexion du lien téléphone | `stop` envoyé **en premier**, **avant** la file |
| Consigne moteur (`move`, `mot`, `go`, `turn`, `play`) hors ligne | **refusée** (`err offline_motion`), jamais mise en file, jamais rejouée |
| Commande non-motion hors ligne (`status`, `help`…) | mise en file (32 max), rejouée après le `stop` de reconnexion |
| `stop` soumis par un client | écrit **immédiatement**, jamais mis en file (priorité absolue) |
| Le client local actif disparaît (app fermée, crash) | `stop` envoyé |
| Le client TCP actif disparaît côté téléphone | `stop` envoyé sur le CDC |
| Ouverture du port CDC (démarrage, rebranchement) | `stop` envoyé (le CDC n'a **aucune** auth) |

Règle projet rappelée par GUIDE.md §8 : **on ne rejoue jamais une consigne moteur après une
reconnexion**. Les deux implémentations (PC et téléphone) appliquent cette règle.

---

## 4. Prérequis

### 4.1 Matériel

- **Câble USB de données** (pas un câble « charge seule ») entre le téléphone et la Pico W.
- Téléphone **compatible USB host / OTG** (quasi tous les Android ≥ 7 ; certains bloquent
  l'OTG en mode « charge uniquement », voir §9).
- Le Pico W est **alimenté par le téléphone** via ce câble (≈ 30–60 mA au repos).
- ⚠️ **Autonomie** : avec le Pico sur le port USB, le téléphone **ne se charge plus** par ce
  port. Prévoir une charge sans fil, une coque batterie, ou un câble OTG en Y
  (alimentation + données) si l'autonomie devient un problème.

### 4.2 Logiciel

| Où | Prérequis |
|---|---|
| Pico W | firmware ≥ build 1415, `stdio_init_all()` actif → **console USB CDC** (`/dev/ttyACM0`, COMx sur Windows). Rien à changer : le canal existe déjà (GUIDE.md §6.1). |
| Téléphone | Android ≥ 7 (minSdk 24), appli AstraRover installée **avec `UsbRelay.kt`** (§6.1), Tailscale connecté (IP `100.x`), hotspot « RoverPC » actif pour la vidéo. |
| PC | Python 3.12 (déjà requis), Tailscale connecté au même tailnet, `adb` pour le déploiement. |
| Tailscale | ACL autorisant `PC → téléphone:19090`. Aucun réglage de route nécessaire : c'est le téléphone qui est joint directement (il est déjà `100.75.57.23` dans GUIDE.md §8). |

### 4.3 Ce qu'il **ne faut pas** toucher

- Ne **pas** désactiver « Bloquer les connexions hors VPN » → ça couperait le hotspot
  (déjà signalé GUIDE.md §8).
- Ne **pas** exposer le port 19090 sur Internet (voir §10).

---

## 5. Vue d'ensemble de la mise en service

```
1. compiler l'APK avec UsbRelay    →  §6.1  (dépendance Gradle + manifeste)
2. installer et démarrer le service →  §6.2  (adb)
3. brancher le Pico, autoriser l'USB →  §6.3
4. lancer le relais PC              →  §6.4
5. configurer l'app PC (127.0.0.1:14242) → §7
6. tester (ping/status/move/stop, RTT)   → §8
```

---

## 6. Mise en service pas à pas

### 6.1 Compiler l'APK avec le service `UsbRelay`

Le fichier `UsbRelay.kt` est livré **seul** (on ne modifie pas `build.gradle` ici). Trois
ajouts sont nécessaires dans le projet Android `_hors_phase1/android/` :

**a) `android/app/build.gradle` — dépendance série USB (mik3y) :**

```gradle
dependencies {
    implementation 'androidx.core:core-ktx:1.13.1'
    implementation 'androidx.appcompat:appcompat:1.7.0'
    // AJOUT — USB host / CDC-ACM (usb-serial-for-android de mik3y)
    implementation 'com.github.mik3y:usb-serial-for-android:3.8.1'
}
```

**b) `android/settings.gradle` — dépôt JitPack (la lib n'est pas sur Maven Central) :**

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

**d) Démarrage depuis l'UI** (dans `MainActivity.kt`, quand on le souhaite) :

```kotlin
UsbRelay.demarrer(this)     // démarre le service (notification « lien câble USB »)
UsbRelay.arreter(this)      // l'arrête
// état visible : UsbRelay.cdcPath, UsbRelay.clientsConnectes, UsbRelay.dernierErreur
```

Puis compiler comme d'habitude (GUIDE.md §11) :

```powershell
cd _hors_phase1\android
.\build_apk.bat          # ou ouvrir le dossier dans Android Studio
# APK : android\app\build\outputs\apk\debug\app-debug.apk
```

> Sans cet ajout Gradle, `UsbRelay.kt` ne compile pas (imports `com.hardware.usb.serial.*`).
> Les autres fichiers Kotlin du projet ne sont pas affectés.

### 6.2 Installer, démarrer le service

```powershell
$adb = "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe"     # adapter si besoin

& $adb devices                          # le téléphone doit être « device » (pas « unauthorized »)
& $adb install -r _hors_phase1\android\app\build\outputs\apk\debug\app-debug.apk

# démarrer le service (foreground, type dataSync)
& $adb shell am start-foreground-service -n com.astrarover.app/.UsbRelay

# vérifier : écoute TCP + état
& $adb logcat -s UsbRelay            # doit afficher : service démarré, écoute TCP 19090
& $adb shell "cat /proc/net/tcp | grep 4A92"   # 19090 = 0x4A92, ligne avec état 0A (LISTEN)
```

> ⚠️ **Si le Pico est branché sur le téléphone, `adb` par USB ne fonctionne plus** (le
> téléphone est en mode hôte). Deux solutions : débrancher le Pico pendant le déploiement,
> ou passer `adb` en WiFi (`adb tcpip 5555` puis `adb connect <ip-tel>:5555`).

### 6.3 Brancher le Pico et autoriser l'USB

1. Brancher le câble **téléphone ↔ Pico**.
2. Android affiche **« Autoriser l'application AstraRover à accéder au périphérique USB ? »**
   → **OK** (cocher « Toujours » si proposé).
   `logcat -s UsbRelay` doit alors montrer :
   ```
   broadcast USB : android.hardware.usb.action.USB_DEVICE_ATTACHED
   permission USB demandée pour /dev/bus/usb/001/002
   permission USB : accordée
   CDC ouvert : usb:2e8a:000a
   CDC <- stop
   ```
3. Si le dialogue n'apparaît pas : `adb shell dumpsys usb | Select-String -Pattern "2e8a"` pour
   vérifier que le périphérique est vu en mode **hôte**. Sinon le téléphone n'est pas en mode
   hôte (voir §9).

### 6.4 Lancer le relais PC

```powershell
cd "C:\ALL\Cours\AERO 2\Rover\Documents Mistral\Astra-Rover"

# remplacer par l'IP Tailscale réelle du téléphone (100.75.57.23 dans GUIDE.md §8)
py app\rover_usb_relay.py --phone 100.75.57.23 --verbose
#   -> [12:00:00] connecté à 100.75.57.23:19090 (cdc=True)
#   -> [12:00:00] stop de sécurité envoyé à la (re)connexion
#   -> [12:00:00] relais à l'écoute sur 127.0.0.1:14242 -> téléphone 100.75.57.23:19090
```

Options utiles :

| Option | Effet |
|---|---|
| `--phone H` | host Tailscale du téléphone (ou env `ROVER_PHONE_TS`) |
| `--local-port P` | port local (défaut **14242**, `0` = éphémère, affiché au démarrage) |
| `--token T` | exige `auth <T>` des clients **locaux** (défense en profondeur, §10) |
| `--heartbeat 3` / `--hb-timeout 3` | keepalive `@ping`/`@pong` (détection de panne) |
| `--e2e 5` | sonde `ping` bout-en-bout toutes les 5 s → `last_rtt_ms` |
| `--no-queue` | aucune file hors ligne (échec propre immédiat) |
| `--simulate` | faux téléphone local (démo/tests sans matériel) |
| `--json` | bilan en JSON à la sortie |

> Le port local est **exclusif** (bind Windows `SO_EXCLUSIVEADDRUSE`) : un deuxième relais
> sur 14242 échoue avec `OSError: écoute impossible sur 127.0.0.1:14242`. C'est voulu :
> deux programmes qui pilotent le rover en alternance, c'est un accident.

### 6.5 En autostart (optionnel)

Le relais peut tourner en tâche de fond ; il ne rejoue **jamais** de consigne moteur, donc le
laisser actif est sans risque. Pour le démarrer avec Windows, un raccourci dans
`shell:startup` suffit :

```
pyw -3.12 "C:\ALL\...\Astra-Rover\app\rover_usb_relay.py" --phone 100.75.57.23
```

---

## 7. Profil PC à utiliser : `127.0.0.1:14242`

Le relais **émule le rover** côté client : l'app PC ne sait pas qu'elle parle à un câble.

### 7.1 App graphique (`app/rover_app.py`)

`rover_app.py` prend le **port** dans la variable d'environnement `ROVER_PORT` (le port des
profils `rover_conn.json` sert au relais d'infos, pas au socket). Donc :

```powershell
$env:ROVER_PORT = '14242'
$env:ROVER_HOST = '127.0.0.1'      # ou : py app\rover_app.py 127.0.0.1
py app\rover_app.py
```

L'app affiche la bannière `hello usb-relay proto=1`, puis `ok auth` (l'`auth` est relayée au
CDC, qui répond `ok auth` sans vérifier : voir §10).

### 7.2 Client CLI (`app/client_pc.py`) et diagnostic (`infra/pc/relay_check.py`)

```powershell
py app\client_pc.py --host 127.0.0.1 --port 14242 --cmd ping --cmd status
py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 20
```

### 7.3 Intégration future : profil `cable` dans `rover_conn.py`

Aujourd'hui : `ROVER_PORT=14242` suffit, **aucune modification de code**. Quand on voudra un
profil nommé (bouton dans l'UI), il faudra ajouter `'cable'` au tuple `PROFILS` de
`app/rover_conn.py` (fichier **existant**, donc hors de cette livraison) et faire lire le
port du profil par `rover_app.py`. Voir §12.

---

## 8. Tests

### 8.1 Tests locaux du relais PC (sans matériel) — ✅ 48/48

Script : `%TEMP%\astra_rover\test_rover_usb_relay.py` (faux téléphone **indépendant**,
implémenté dans le script, pas celui du module — pour ne pas tester le module avec lui-même).

```powershell
py %TEMP%\astra_rover\test_rover_usb_relay.py
```

| # | Test | Résultat mesuré |
|---|---|---|
| 1 | bannière + `auth` → `ok auth`, `status`, `move`, `stop`, 20 ping/pong | **RTT local min 0,12 / moy 0,19 / max 0,49 ms** (gigue 0,10 ms) |
| 2 | panne de 1,5 s : `move`/`go` refusés (`offline_motion`), `status`/`help` en file, reconnexion → **`stop` en 1re ligne** puis `status`,`help` dans l'ordre, **aucune consigne moteur rejouée** | ✅ |
| 3 | 3 pannes de 0,6 s : 4 connexions servies, **1 `stop` par (re)connexion**, backoff borné, **jamais d'abandon** | ✅ |
| 4 | CDC absent (`@err cdc_down`) : `move` refusé côté relais, client prévenu `err offline_motion`, préfixe `@` refusé (`err reserved`) | ✅ |
| 5 | 2e client local = **lecture seule** (`err readonly`), flux rover diffusé aux deux | ✅ |
| 6 | port local déjà pris → `OSError` (pas de 2e relais) | ✅ |
| 7 | CLI `--simulate --cmd ping/status/stop --json` | ✅ (rc=0, `last_rtt_ms` rempli) |
| 8 | latence injectée 20 ms → RTT mesuré | **21,0 ms** (min 20,8 / max 21,2) ; sonde auto `last_rtt_ms=21,0` |

Compilation :

```powershell
py -3.12 -m py_compile app\rover_usb_relay.py    # OK
```

### 8.2 Sur matériel — séquence recommandée

À exécuter dans l'ordre, en gardant `logcat -s UsbRelay` ouvert sur le téléphone.

| Étape | Commande (PC) | Attendu | Si échec |
|---|---|---|---|
| 1. tailnet | `tailscale ping 100.75.57.23` | `pong` direct (< 40 ms), sinon `via DERP` | §9 « DERP » |
| 2. service | `adb shell "cat /proc/net/tcp \| grep 4A92"` | une ligne `0A` (LISTEN) | service non démarré → §6.2 |
| 3. CDC | `adb logcat -s UsbRelay` | `CDC ouvert : usb:2e8a:000a` | §9 « CDC non détecté » |
| 4. relais | `py app\rover_usb_relay.py --phone 100.75.57.23 --verbose` | `connecté … (cdc=True)` | relais en boucle → §9 |
| 5. `ping` | `py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 20` | 20/20, `OK — RTT moy … ms` | |
| 6. `status` | `py app\client_pc.py --host 127.0.0.1 --port 14242 --cmd status` | `status uptime_s=… wifi=… ip=10.194.178.52 …` | |
| 7. `move` | `… --cmd "move 20 0 0"` puis `… --cmd stop` | `ok move` (ou `err obstacle` < 25 cm) puis arrêt immédiat | obstacle/lockout |
| 8. `stop` | `… --cmd stop` | moteurs coupés **immédiatement** | voir §9 |
| 9. RTT réel | relais `--verbose --json` | `last_rtt_ms` ≈ **10–20 ms** direct, 60–150 ms en DERP | |

**Mesure de RTT propre** (sans passer par l'app) :

```powershell
# côté PC, à travers le relais (donc PC -> tel -> CDC -> rover)
py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 30 --json
```

Repères : `relay_check.py` juge `< 60 ms` bon et `< 150 ms` acceptable (mêmes seuils que
`infra/pc/relay_check.py`). En câble direct, on attend **10–20 ms** (le saut Tailscale).

### 8.3 Ce qui n'a pas pu être testé ici

- **`UsbRelay.kt` non compilé** (pas de Gradle ni de SDK Android dans cet environnement) :
  la syntaxe et l'équilibrage des blocs ont été vérifiés (`{}`, `()`, `[]` équilibrés,
  681 lignes), les API utilisées sont celles de `usb-serial-for-android` 3.8.1
  (`UsbSerialProber.getDefaultProber().findAllDrivers()`, `UsbSerialPort.read(byte[],int)`,
  `write(byte[],int)`, `setParameters`, `setDTR`, `setRTS`). **Le premier build doit être
  fait dans Android Studio** et l'APK installé avant les tests du §8.2.
- Les mesures `10–20 ms` sont des **attentes** basées sur le §8.1 (0,19 ms en local, 21 ms
  avec 20 ms injectés) + la latence tailnet documentée dans GUIDE.md §8 ; elles restent à
  confirmer sur le rover réel.

---

## 9. Dépannage

| Symptôme | Cause probable | Remède |
|---|---|---|
| Dialogue de permission USB jamais affiché | téléphone **pas en mode hôte** (OTG désactivé, câble charge seule, hub) | tester un autre câble ; activer l'OTG dans les réglages ; `adb shell dumpsys usb` doit lister `2e8a` en hôte |
| `aucun périphérique CDC détecté` en boucle | câble **données** absent, Pico non alimenté, ou firmware sans `stdio_init_all()` | changer de câble ; vérifier que le Pico boote (LED) ; `getDefaultProber()` ne voit que les CDC connus → vérifier vendor `2e8a` |
| `permission USB refusée` | l'utilisateur a refusé, ou permission perdue après débranchage | débrancher/rebrancher, accepter « Toujours » ; redémarrer le service |
| `écoute 19090 impossible` | port pris par une autre appli, ou service déjà lancé | `adb shell "cat /proc/net/tcp \| grep 4A92"` ; fermer l'autre instance |
| Relais PC : `téléphone injoignable` en boucle | Tailscale arrêté sur le téléphone, ACL, ou service non démarré | `tailscale status` des deux côtés ; `tailscale ping 100.75.57.23` ; §6.2 |
| `tailscale ping` OK mais connexion refusée | un pare-feu Android bloque l'entrée (cf. GUIDE.md §12 pour le MJPEG) | autoriser l'appli dans le pare-feu, ou vérifier l'ACL Tailscale (les connexions **entrantes** vers le téléphone sont filtrées) |
| **DERP** au lieu de direct (`via DERP`) | NAT strict des deux côtés, ports UDP 41641 bloqués | latence 60–150 ms mais **stable** ; ouvrir l'UDP sortant ; le câble reste utilisable (bien mieux que 2–3 s) |
| Les commandes marchent, la vidéo non | c'est le comportement attendu si le hotspot tombe | la vidéo repasse par le WiFi : vérifier `RoverPC` (GUIDE.md §8) |
| `move` accepté mais rover immobile | `lockout=1` (batterie), obstacle < 25 cm, ou `warn tilt` | `status` / `bat` / `dist` (GUIDE.md §6.2) |
| Le rover s'arrête aléatoirement | c'est la **sécurité** : `stop` envoyé à la perte du client (app fermée, `@ping` manqué) | augmenter `--hb-timeout` si le tailnet est lent ; ne **pas** désactiver `stop` |
| `err offline_motion` alors que tout semble branché | lien considéré hors ligne (CDC `down`) | `logcat -s UsbRelay` : `@cdc down` ? rebrancher ; `--verbose` côté PC |
| RTT correct mais sensation « en escalier » | joystick 20 Hz + `TCP_NODELAY` OK ; sinon Nagle côté téléphone | déjà désactivé (`tcpNoDelay = true`) des deux côtés |
| `adb` ne voit plus le téléphone | le téléphone est **hôte USB** (Pico branché) | débrancher le Pico ou `adb connect <ip>:5555` |

---

## 10. Sécurité

### 10.1 Le point dur : **le CDC n'a pas d'authentification**

GUIDE.md §6.1 le dit : la console USB est un canal de **confiance physique** (`SRC_USB`) —
`auth` y répond toujours `ok auth` **sans vérifier** (net.c). Conséquences :

- Quiconque atteint le port 19090 du téléphone **pilote le rover sans token**.
- Donc : **ne jamais exposer 19090 sur Internet** (pas de port-forward, pas de Funnel
  Tailscale, pas de relais public). Le service écoute sur `0.0.0.0` uniquement parce que
  l'interface Tailscale est une interface comme une autre ; la frontière est le **tailnet**.
- Côté PC, le relais n'écoute que sur **`127.0.0.1`** (défaut) : jamais le LAN. `--bind`
  existe mais affiche un avertissement explicite.

### 10.2 Mesures appliquées

| Risque | Mesure |
|---|---|
| Exposition Internet | écoute Tailscale uniquement, aucun port-forward ; ACL Tailscale limitée au PC |
| Autre processus local sur le PC | bind `127.0.0.1` ; option `--token` (auth locale, 5 essais) ; port exclusif (pas de 2e relais) |
| Client TCP non autorisé sur le téléphone | ACL Tailscale ; **un seul** client peut écrire, les autres en lecture seule ; client muet > 20 s fermé |
| Injection de lignes de contrôle | préfixe `@` réservé, refusé côté client (`err reserved`) et jamais écrit sur le CDC |
| Emballement de commandes | garde-fou 200 lignes/s côté téléphone (`@err rate_limit`) ; le firmware n'a **pas** de rate-limit sur l'USB |
| Fuite de token dans les logs | `logcat` remplace `auth <token>` par `auth ***` (le CDC n'en a pas besoin) |
| Consigne moteur fantôme | jamais de rejeu moteur ; `stop` à chaque (re)connexion, perte de client, ouverture du port |
| Arrêt brutal | `stop` aussi dans `nettoyer()` (arrêt du service) |

### 10.3 Ce qu'il faudra faire côté firmware (plus tard)

1. **Token sur le CDC** : accepter `auth <token>` sur `SRC_USB` et refuser les commandes
   moteur sans auth (le CDC restant utilisable en local pour `help`/`status`).
   → supprime la dépendance totale au tailnet.
2. **Rate-limit USB** : appliquer le même `20 cmd/s` que TCP/BLE (aujourd'hui contourné
   par `SRC_USB`).
3. Optionnel : `stop` obligatoire si aucune commande depuis N s sur le canal USB
   (dead-man), comme le dead-man 3 s des moteurs.

Tant que (1) n'est pas fait, **le câble est un canal de confiance** : le traiter comme tel
(un seul PC autorisé dans l'ACL, téléphone non prêté).

---

## 11. Risques et limites connus

| Risque | Impact | Mitigation / statut |
|---|---|---|
| `UsbRelay.kt` non compilé dans cet environnement | premier build possiblement à corriger | §8.3, code revu API par API ; build Studio à faire |
| Autonomie du téléphone (plus de charge par USB) | session courte | charge sans fil / câble Y / batterie externe |
| Un seul client peut écrire (par conception) | un moniteur ne peut pas piloter | comportement voulu (§3.1) |
| Tailscale en DERP | 60–150 ms au lieu de 10–40 | toujours **stable**, très en dessous des 2–3 s actuelles |
| Perte du tailnet | commandes coupées (vidéo aussi) | reconnexion auto + `stop` ; l'ancien chemin 4242 reste disponible (GUIDE.md §8 variante A) |
| Port local 14242 déjà pris par un test `conn_watchdog --simulate` | relais refuse de démarrer | message clair + `--local-port` |
| Le firmware envoie ses `printf` de boot sur le CDC | bruit dans le flux au démarrage (lignes `=== BOOT rover_fw ===`) | inoffensif : lignes diffusées, le client les journalise |
| Débranchement du câble pendant un `move` | mouvement poursuivi jusqu'au dead-man 3 s du firmware | le téléphone envoie `stop` dès `DETACHED` |

---

## 12. Intégration future dans GUIDE.md §8 (texte à recopier)

> **Section à ajouter dans GUIDE.md §8**, après le tableau des variantes A/B. Aucune
> modification n'est faite ici (contrainte de livraison) ; ce bloc est prêt à coller.

```markdown
| **C — CÂBLE USB** (nouvelle, 2026) | PC ─Tailscale─ tel ─**USB CDC**─ rover | 10–40 ms direct (60–150 si DERP), **stable** | `app/rover_usb_relay.py`, `android/.../UsbRelay.kt`, `CONNEXION_CABLE.md` |

**Variante C — câble USB (séparation commandes / vidéo).** Le téléphone reste la passerelle,
mais les **commandes** ne passent plus par le WiFi : `UsbRelay.kt` (service `dataSync`) ouvre
le port CDC du rover en USB host et sert un TCP **19090** ; le PC lance
`py app\rover_usb_relay.py --phone 100.75.57.23`, qui écoute `127.0.0.1:14242` et relaie.
L'app PC se connecte sur `ROVER_HOST=127.0.0.1` + `ROVER_PORT=14242` (bannière
`hello usb-relay`, `auth` relayée). La vidéo MJPEG reste sur le hotspot « RoverPC » : plus de
contention, donc plus de pics de 2–3 s. Même politique `stop` que `conn_watchdog.py`
(`stop` à chaque reconnexion, **jamais** de rejeu de consigne moteur, file limitée aux
commandes non-motion). ⚠️ Le CDC **n'a pas d'auth** : ne jamais exposer 19090 hors du tailnet ;
prévoir un token sur `SRC_USB` côté firmware. Détails, tests et dépannage :
`CONNEXION_CABLE.md`.
```

Autres retouches cohérentes (à faire dans le même passage) :

| Fichier / section | Ajout proposé |
|---|---|
| GUIDE.md §2 (arborescence) | `app/rover_usb_relay.py` + `CONNEXION_CABLE.md` |
| GUIDE.md §6.1 (canaux) | ligne `USB via Tailscale (19090) \| rover_usb_relay.py + UsbRelay.kt \| non (tailnet)` |
| GUIDE.md §7.9 / §11 (Android) | fichier `UsbRelay.kt` (service `dataSync`, USB host, TCP 19090) + dépendance `com.github.mik3y:usb-serial-for-android:3.8.1` (JitPack) |
| GUIDE.md §13 (tests) | « 48/48 vérifications relais câble (`%TEMP%\astra_rover\test_rover_usb_relay.py`) » |
| ROADMAP.md | case « variante C câble USB » + reste : build APK, auth CDC firmware, profil `cable` |
| `app/rover_conn.py` | profil `cable` (`host=127.0.0.1`, `port=14242`) + lecture du port du profil par `rover_app.py` |

---

## 13. Prochaines étapes (ordre conseillé)

1. **Builder l'APK** avec la dépendance Gradle + les 3 lignes de manifeste (§6.1) ; corriger
   les éventuelles erreurs de compilation (le code n'a pas été compilé ici).
2. **Valider sur le rover** : §8.2 étapes 1→9, noter `last_rtt_ms` réel (direct vs DERP) et
   comparer avec l'ancien chemin (joystick : avant/après).
3. **Profil `cable`** dans `app/rover_conn.py` + port lu depuis le profil (§7.3) → un bouton
   dans l'UI, plus de variables d'environnement.
4. **Auth CDC côté firmware** (§10.3, point 1) : `auth <token>` réellement vérifié sur
   `SRC_USB`, puis rate-limit USB. À partir de là, le relais pourra transmettre l'`auth` du
   client sans risque et `--token` deviendra la règle.
5. **Supervision** : exposer `UsbRelay.cdcPath`/`clientsConnectes`/`dernierErreur` dans l'UI
   Android (pastille « câble OK »), et `stats` du relais PC dans l'app (onglet Console).
6. **Basculer la vidéo en push** sur le WiFi uniquement (déjà en place, GUIDE.md §12) et
   vérifier que les deux flux coexistent sans régression.

---

## 14. Mémo des commandes

```powershell
# --- téléphone
& $adb shell am start-foreground-service -n com.astrarover.app/.UsbRelay
& $adb logcat -s UsbRelay
& $adb shell "cat /proc/net/tcp | grep 4A92"          # 19090 en écoute

# --- PC : relais
py app\rover_usb_relay.py --phone 100.75.57.23 --verbose
py app\rover_usb_relay.py --simulate --cmd ping --cmd status   # démo sans matériel

# --- PC : client à travers le câble
$env:ROVER_PORT='14242'; $env:ROVER_HOST='127.0.0.1'; py app\rover_app.py
py app\client_pc.py --host 127.0.0.1 --port 14242 --cmd ping --cmd status --cmd "move 20 0 0" --cmd stop
py infra\pc\relay_check.py --host 127.0.0.1 --port 14242 --pings 30

# --- tests locaux du relais (sans matériel)
py %TEMP%\astra_rover\test_rover_usb_relay.py
py -3.12 -m py_compile app\rover_usb_relay.py
```
