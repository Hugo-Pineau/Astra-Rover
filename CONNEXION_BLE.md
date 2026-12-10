# 📡 CONNEXION_BLE.md — lien BLE : PC → Tailscale → téléphone → **BLE NUS** → rover

> Variante **sans câble** du pont `CONNEXION_CABLE.md` : le téléphone embarqué parle au
> rover en **Bluetooth Low Energy** (Nordic UART Service) au lieu de l'USB CDC. Le PC
> reste joint par Tailscale, la vidéo MJPEG reste sur le hotspot WiFi « RoverPC ».
> C'est le **canal de secours / sans-fil court** du projet : utile quand le câble USB
> gêne mécaniquement, pour le déploiement rapide, ou comme redondance du câble.
>
> **Aucun fichier existant n'a été modifié** : les trois fichiers ci-dessous sont les
> seuls ajouts (firmware, webapp, mockup, `app/` existante, `_hors_phase1` existant
> intacts — seul `BleRelay.kt` est un NOUVEAU fichier du dossier Android).

| Fichier | Rôle | État |
|---|---|---|
| `app/rover_ble_relay.py` | **nouveau** — relais PC : écoute `127.0.0.1:14243`, forward vers `téléphone:19091` (Tailscale). Reconnexion auto, `stop` prioritaire, file hors ligne non-motion, `--simulate`. **Testé 48/48** (§7.1). | ✅ testé |
| `_hors_phase1/android/app/src/main/java/com/astrarover/app/BleRelay.kt` | **nouveau** — service Android `dataSync` : scan BLE « AstraRover », GATT, `requestMtu(247)`, auth token, fragmentation 244 o, `ServerSocket` 19091, multi-clients (1 actif / N lecture seule), reconnexion backoff, watchdog. **Aucune dépendance Gradle** (API framework uniquement). | ⏳ à compiler (3-4 lignes de manifeste, voir §5.2) |
| `CONNEXION_BLE.md` | ce document | — |

---

## 1. Pourquoi, et ce que ça change

### 1.1 Le chemin

```
        ┌────────────────────────── vidéo (inchangée) ──────────────────────────┐
        │                                                                       │
   PC ──┼──WiFi/Tailscale──► téléphone :8081 (MjpegServer, pull/push)           │
        │                                                                       │
        └── commandes (nouveau) ────────────────────────────────────────────────┘

   app PC                  relais PC                    téléphone embarqué          rover
 ┌─────────┐   TCP     ┌───────────────┐  Tailscale   ┌──────────────────┐  BLE    ┌────────┐
 │rover_app│──────────►│rover_ble_relay│─────────────►│ BleRelay (service│──NUS──►│ Pico W │
 │ client  │127.0.0.1  │  :14243       │ 100.x:19091  │  dataSync)       │ MTU247 │ (CYW43)│
 │ _pc.py  │◄──────────│               │◄─────────────│  ServerSocket    │◄───────│  NUS   │
 └─────────┘  lignes   └───────────────┘   lignes     └──────────────────┘ notify └────────┘
                                                          ▲
                                              BLE, ~10 m, auth token obligatoire
```

Trois sauts, comme le câble, mais le dernier est **radio** :

1. **Tailscale PC → téléphone** : TCP keep-alive WireGuard, 10–40 ms direct
   (60–150 ms si DERP) — inchangé.
2. **BLE téléphone → rover** : Nordic UART Service du firmware (`ble.c`,
   `ROVER_BLE=1`), MTU négocié **247** (244 o utiles par trame), latence
   d'un aller-retour GATT ≈ **1–3 intervalle de connexion (7,5–15 ms) → 10–30 ms**.
3. **Le WiFi ne porte plus que la vidéo** → plus de contention commandes/vidéo.

Le rover cumule les canaux : TCP 4242 (WiFi), USB CDC (câble), **BLE NUS (sans fil)**.
Le parser est le même (`cmd_handle_line`, `SRC_BLE`) — toutes les commandes du GUIDE.md
fonctionnent à l'identique.

### 1.2 Débits : est-ce que ça passe ?

| Flux | Débit mesurable |
|---|---|
| Commandes joystick (20 `move`/s × ~12 o + `\n`) | ~0,25 Ko/s |
| Télémétrie (`tl ...` 10/s, `pt`, `status`, échos console) | ~3–5 Ko/s |
| **Total commandes + télémétrie** | **≈ 5,5 Ko/s** |
| **Capacité BLE MTU 247** (244 o/trame, 1–2 trames par intervalle de connexion 7,5–15 ms) | **≈ 15–25 Ko/s** (jusqu'à ~60 Ko/s si le contrôleur accepte plusieurs PDU par intervalle) |

**Marge ≈ ×3 à ×5** : la commande et la télémétrie passent confortablement. En
revanche le BLE ne remplacera **jamais** la vidéo (0,8–1,2 Mo/s) — elle reste sur WiFi,
c'est le principe de la séparation des flux. Le buffer TX du firmware est le même que
le TCP (fifo 8 × 160 o, `ble.c`) : au-delà, les lignes sont silencieusement perdues —
la garde du relais PC (file 32, refus hors ligne) évite d'atteindre cette limite.

Latence attendue bout-en-bout (`move` PC → moteurs) :
**≈ 20–60 ms** (Tailscale 10–40 ms + BLE 10–30 ms), à comparer aux **2–3 s** du chemin
WiFi partagé et aux **10–20 ms** du câble (§9).

---

## 2. Trois flux, trois ports

| Flux | Sens | Transport | Port | Auth |
|---|---|---|---|---|
| Commandes (nouveau) | PC → tel | Tailscale TCP | **19091** | aucune (tailnet = frontière de confiance) ; `--token` dispo côté PC |
| Commandes (local PC) | app PC → relais | TCP loopback | **14243** | bannière `hello` puis `auth` relayée |
| **Commandes (tel → rover)** | tel → rover | **BLE NUS, MTU 247** | — | **`auth <token>` OBLIGATOIRE** (SRC_BLE, `ble.c`) |
| Vidéo (inchangée) | tel → PC | WiFi/Tailscale | 8081 (pull) / 9090 (push) | aucune |

Pourquoi **19091** : le câble (`UsbRelay.kt`) occupe **19090** ; les deux services peuvent
coexister sur le même téléphone (un seul lien pilotera le rover à la fois — le firmware
répond sur les deux canaux, mais les `stop` de sécurité des deux ponts se croisent :
**ne lancez qu'un des deux ponts à la fois**). 19091 est hors des plages déjà prises
(4242 TCP/TLS, 4243, 8080, 8081, 9090, 19090). Le port local **14243** suit la même
logique (14242 = câble), et n'entre pas en conflit avec le faux rover des tests.

### 2.1 UUID et trames BLE (firmware `ble.c` / `ble_nus.gatt`)

| Élément | Valeur |
|---|---|
| Nom annoncé | `AstraRover` (adv : flags + nom complet, **pas d'UUID dans l'advert**) |
| Service NUS | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| RX (write, tel → rover) | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` |
| TX (notify, rover → tel) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` |
| MTU | **247** demandé (`requestMtu(247)`) → trames de **244 o** (MTU − 3 o d'en-tête ATT) |
| Appairage | Just Works (`IO_CAPABILITY_NO_INPUT_NO_OUTPUT`) — l'auth réelle est le **token applicatif** |
| Fragmentation | lignes `\n` ; tranches de 244 o côté téléphone, le firmware reconstitue (buffer RX 256 o) |

Séquence GATT du service : scan (filtre nom) → `connectGatt(TRANSPORT_LE)` →
`requestMtu(247)` → `discoverServices` → CCCD TX `ENABLE_NOTIFICATION` →
`auth <token>` (SharedPreferences) → `ok auth` → **`stop` de sécurité** → `@ble up`.

---

## 3. Protocole du lien PC ↔ téléphone

Lignes texte terminées par `\n`, comme le câble. **Le préfixe `@` est réservé** : il
n'est jamais écrit sur le NUS et le firmware n'en produit jamais.

| Sens | Ligne | Signification |
|---|---|---|
| tel → PC | `@ready proto=1 ble=up` | service prêt, GATT connecté **et authentifié** |
| tel → PC | `@ready proto=1 ble=none` | service prêt, rover BLE **absent/en auth** |
| PC → tel | `@ping` | keepalive (toutes les 3 s par défaut) |
| tel → PC | `@pong` | réponse immédiate (le service TCP est vivant) |
| tel → PC | `@ble up` / `@ble down` | le lien GATT vient de s'établir / de tomber |
| tel → PC | `@readonly` | ce client n'a pas le droit d'écrire |
| tel → PC | `@err ble_down` / `@err auth_pending` / `@err rate_limit` / `@err unknown_control` | erreurs côté téléphone |
| PC → tel | `@reset` | force une reconnexion BLE complète (scan → GATT → auth) |
| PC → tel | `<ligne rover>` | écrite telle quelle sur RX NUS (`stop`, `move 30 0 0`…) |
| tel → PC | `<ligne TX>` | diffusée telle quelle (`hello`, `ok auth`, `pong`, `status …`, `tl …`) |

Nuance **auth_pending** : le firmware exige l'auth en 1re ligne du canal BLE. Pendant
la poignée de main (≈ 1–2 s après la connexion GATT), toute commande non-`auth` reçue
du PC est répondu `@err auth_pending` (elle n'est **pas** écrite sur le NUS, sinon le
firmware répondrait `err auth` et **déconnecterait**). Le `stop` de reconnexion du
relais PC peut donc tomber pendant cette fenêtre : c'est sans risque, le téléphone
envoie **lui-même** un `stop` de sécurité dès que `ok auth` arrive (§4).

Côté client local (l'app PC), le relais **se fait passer pour le rover** : bannière
`hello ble-relay proto=1`, puis les lignes. `app/rover_app.py` et `app/client_pc.py`
fonctionnent **sans modification** en pointant sur `127.0.0.1:14243` (§6).

### 3.1 Politique de sécurité « stop » (identique à `conn_watchdog.py` et au câble)

| Situation | Comportement |
|---|---|
| (Re)connexion du lien téléphone (PC) | `stop` envoyé **en premier**, **avant** la file |
| Auth BLE réussie (téléphone) | `stop` envoyé **avant** d'annoncer `@ble up` |
| Consigne moteur (`move`, `mot`, `go`, `turn`, `play`) hors ligne | **refusée** (`err offline_motion`), jamais mise en file, jamais rejouée |
| Commande non-motion hors ligne (`status`, `help`…) | mise en file (32 max), rejouée après le `stop` de reconnexion |
| `stop` soumis par un client | écrit **immédiatement**, jamais mis en file ; côté téléphone il **saute la file d'écriture GATT** (sauf en plein milieu d'une ligne fragmentée — jamais de trame corrompue) |
| Le client local actif disparaît (app fermée, crash) | `stop` envoyé (PC **et** téléphone) |
| Perte du lien BLE (portée, interférence) | le **firmware coupe lui-même les moteurs** à la déconnexion BLE s'il ne reste aucun client (`ble.c` → `moteurs_stop()`) — double filet |
| Muet > 20 s (TCP) / > 5+5 s (watchdog BLE) | client fermé / lien GATT cassé → reconnexion |

Règle projet rappelée par GUIDE.md §8 : **on ne rejoue jamais une consigne moteur après
une reconnexion**. Les deux implémentations (PC et téléphone) l'appliquent.

---

## 4. Prérequis

### 4.1 Matériel

- **Pas de câble** : le rover (Pico W) est alimenté par sa batterie/onduleur du rover ;
  le téléphone communique par BLE dans un rayon **≈ 10 m** (moins à travers les
  coques métalliques et le corps du rover — viser < 5 m en pratique).
- Le CYW43 du Pico W fait **WiFi + BT simultanément** (`pico_btstack_cyw43`) : c'est
  le cas du firmware (`ble_init()` après `wifi_init()`), pas de sacrifice WiFi.

### 4.2 Logiciel

| Où | Prérequis |
|---|---|
| Pico W | firmware avec **`ROVER_BLE=1`** (défaut ON, option CMake) → NUS « AstraRover » (`ble.c`). Vérif : `status` → le rover répond ; `ble` visible avec `nRF Connect` (Android). ⚠️ Le **firmware BLE en préparation MTU 247** : le service actuel annonce avec MTU par défaut (23 → 20 o utiles) ; `BleRelay.kt` demande 247 et s'adapte (`tailleTranche() = mtu−3`). |
| Téléphone | Android ≥ 7 (minSdk 24 ; BLE depuis 4.3), appli AstraRover avec `BleRelay.kt` (§5.2), **Tailscale** connecté (IP `100.x`), Bluetooth activé, permissions API 31+ accordées (§5.2). |
| PC | Python 3.12, Tailscale au même tailnet, `adb` pour le déploiement. |
| Tailscale | ACL autorisant `PC → téléphone:19091`. Ne pas toucher à « Bloquer les connexions hors VPN » (hotspot). |

### 4.3 Ce qu'il **ne faut pas** toucher

- Ne **pas** exposer le port 19091 sur Internet (§8) — même si le BLE a un token,
  le pont TCP côté téléphone n'en a pas.
- Ne **pas** activer l'appairage « sécure » du côté rover : le firmware est en
  Just Works (l'auth est le token applicatif).

---

## 5. Mise en service pas à pas

```
1. flasher le firmware BLE (ROVER_BLE=1)      →  §5.1
2. ajouter BleRelay.kt + lignes de manifeste   →  §5.2
3. compiler/installer l'APK, démarrer le service →  §5.3
4. accorder les permissions Bluetooth          →  §5.3
5. lancer le relais PC                         →  §5.4
6. configurer l'app PC (127.0.0.1:14243)       →  §6
7. tester (ping/status/move/stop, RTT)         →  §7
```

### 5.1 Flasher le firmware BLE

Le NUS fait partie de `github/firmware_c` (`src/ble.c`, `src/ble_nus.gatt`,
`-DROVER_BLE=ON` par défaut) : flasher le build courant suffit. Vérifications :

```powershell
# sur le téléphone : nRF Connect (Play Store) → Scanner → « AstraRover » doit apparaître
# se connecter : service 6E400001-… ; RX 0002 (Write), TX 0003 (Notify)
adb shell am start-foreground-service -n com.astrarover.app/.BleRelay
adb logcat -s BleRelay     # doit montrer : rover trouvé -> GATT connecté -> MTU -> auth
```

### 5.2 Compiler l'APK avec le service `BleRelay`

`BleRelay.kt` est livré **seul** (aucun fichier existant modifié). Ajouts dans
`_hors_phase1/android/` :

**a) `android/app/src/main/AndroidManifest.xml` — permissions (API 31+ et legacy) :**

```xml
<manifest xmlns:android="http://schemas.android.com/apk/res/android">
    <!-- AJOUT — BLE (le scan sert à trouver « AstraRover », le connect à parler) -->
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

**b) AUCUNE dépendance Gradle** — contrairement au câble (`usb-serial-for-android`),
tout est dans le framework : `build.gradle` et `settings.gradle` restent inchangés.

**c) Permissions runtime (API 31+)** — à demander dans `MainActivity` avant le
premier démarrage (snippet complet dans l'en-tête de `BleRelay.kt`) :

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
BleRelay.demarrer(this)          // ou : am start-foreground-service (§5.3)
BleRelay.arreter(this)
// état visible : BleRelay.gattConnecte, BleRelay.authentifie, BleRelay.mtuNegocie,
//                BleRelay.clientsConnectes, BleRelay.dernierErreur
```

### 5.3 Installer, démarrer le service

```powershell
$adb = "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe"

& $adb install -r _hors_phase1\android\app\build\outputs\apk\debug\app-debug.apk
& $adb shell am start-foreground-service -n com.astrarover.app/.BleRelay

# vérifier l'écoute (19091 = 0x4A93) et le lien BLE
& $adb logcat -s BleRelay                     # « écoute TCP 19091 », « MTU négocié : 247 »
& $adb shell "cat /proc/net/tcp | grep 4A93"  # ligne état 0A (LISTEN)
```

Le service scanne tout seul : rover allumé à < 10 m → `rover trouvé … -> connexion
GATT` → `authentifié (mtu=247) -> stop de sécurité`. La notification foreground
affiche « rover BLE connecté (mtu=247) — écoute 19091 ».

### 5.4 Lancer le relais PC

```powershell
cd "C:\ALL\Cours\AERO 2\Rover\Documents Mistral\Astra-Rover"

py app\rover_ble_relay.py --phone 100.75.57.23 --verbose
#   -> [12:00:00] relais à l'écoute sur 127.0.0.1:14243 -> téléphone 100.75.57.23:19091
#   -> [12:00:01] téléphone prêt (@ready proto=1 ble=up)
#   -> [12:00:01] connecté à 100.75.57.23:19091 (ble=True)
#   -> [12:00:01] stop de sécurité envoyé à la (re)connexion
#   -> profil PC à utiliser : 127.0.0.1:14243 (lien BLE NUS)

# démo sans matériel (faux téléphone local, §7.1) :
py app\rover_ble_relay.py --simulate --cmd ping --cmd status --json
```

Options identiques au relais câble (`--phone`, `--local-port`, `--token`,
`--heartbeat`, `--e2e`, `--simulate`, `--sim-drop`, `--sim-latency`, `--json`…,
voir `py app\rover_ble_relay.py --help`). Le port local 14243 est **exclusif**
(`SO_EXCLUSIVEADDRUSE`) : un deuxième relais échoue proprement.

---

## 6. Profil PC à utiliser : `127.0.0.1:14243`

Le relais **émule le rover** côté client : l'app PC ne sait pas qu'elle parle en BLE.

```powershell
$env:ROVER_PORT = '14243'
$env:ROVER_HOST = '127.0.0.1'
py app\rover_app.py                                   # app graphique
py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd ping --cmd status
py infra\pc\relay_check.py --host 127.0.0.1 --port 14243 --pings 20
```

L'app affiche la bannière `hello ble-relay proto=1` puis `ok auth` (l'`auth` du
client est relayée ; le téléphone s'est déjà authentifié avec le même token, le
firmware ré-acquitte sans rien refaire). Intégration future d'un profil nommé
`ble` dans `app/rover_conn.py` : voir §11.

---

## 7. Tests

### 7.1 Tests locaux du relais PC (sans matériel) — ✅ 48/48

Script : `%TEMP%\astra_rover\test_rover_ble_relay.py` — faux téléphone **indépendant**
(ré-implémenté dans le script, pas celui du module) + client TCP local.

```powershell
py -3.12 %TEMP%\astra_rover\test_rover_ble_relay.py
```

| # | Test | Résultat mesuré |
|---|---|---|
| 1 | bannière `hello ble-relay proto=1` + `auth` → `ok auth`, `status`, `move`, `stop`, 20 ping/pong, API `request()` | **RTT local min 0,11 / moy 0,31–0,37 / max 0,92 ms** |
| 2 | panne : `move`/`go` refusés (`offline_motion`), `status`/`help` en file, reconnexion → **`stop` en 1re ligne** puis `status`,`help` dans l'ordre, **aucune consigne moteur transmise** | ✅ |
| 3 | 3 pannes successives : 4 connexions servies, **1 `stop` en 1re ligne de chaque connexion**, backoff borné, **jamais d'abandon** | ✅ |
| 4 | rover BLE absent (`@ready ble=none`) : `move` refusé (`err offline_motion` côté client), préfixe `@` refusé (`err reserved`), `status` en file | ✅ |
| 5 | 2e client local = **lecture seule** (`err readonly`), flux rover diffusé aux deux (miroir) | ✅ |
| 6 | port local déjà pris → `OSError` (pas de 2e relais) | ✅ |
| 7 | CLI `--simulate --cmd ping/status/stop --json` : rc=0, JSON valide, `last_rtt_ms` rempli | ✅ |
| 8 | latence injectée 20 ms → RTT mesuré **20,6–21,5 ms**, sonde e2e auto `last_rtt_ms` ≈ 21 | ✅ |
| 9 | le client actif disparaît (crash app) → **`stop` reçu en dernière ligne** par le téléphone, `stops_client_perdu=1` | ✅ |

**48/48 vérifications OK en ~8 s.** Compilation : `py -3.12 -m py_compile app\rover_ble_relay.py` → OK.

### 7.2 Sur matériel — séquence recommandée

| Étape | Commande (PC) | Attendu | Si échec |
|---|---|---|---|
| 1. tailnet | `tailscale ping 100.75.57.23` | `pong` direct (< 40 ms) | §10 « DERP » |
| 2. service | `adb shell "cat /proc/net/tcp \| grep 4A93"` | une ligne `0A` (LISTEN) | §10 |
| 3. scan + GATT | `adb logcat -s BleRelay` | `rover trouvé`, `GATT connecté`, `MTU négocié : 247` | §10 « rover introuvable » |
| 4. auth | `adb logcat -s BleRelay` | `authentifié (mtu=247) -> stop de sécurité` | §10 « err auth » |
| 5. relais | `py app\rover_ble_relay.py --phone 100.75.57.23 --verbose` | `connecté … (ble=True)` | §10 |
| 6. `ping` | `py infra\pc\relay_check.py --host 127.0.0.1 --port 14243 --pings 20` | 20/20, RTT OK | |
| 7. `status` | `py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd status` | `status uptime_s=… bat=… lockout=0 …` | |
| 8. `move` | `… --cmd "move 20 0 0"` puis `--cmd stop` | `ok move` puis arrêt **immédiat** | |
| 9. RTT | relais `--verbose --json` | `last_rtt_ms` ≈ **20–60 ms** direct (100–180 en DERP) | §10 |

Repères : `relay_check.py` juge `< 60 ms` bon, `< 150 ms` acceptable. Le BLE ajoute
10–30 ms au saut Tailscale.

### 7.3 Ce qui n'a pas pu être testé ici

- **`BleRelay.kt` non compilé** (pas de Gradle ni SDK Android dans cet environnement).
  Vérifications faites : équilibrage des blocs (`{}`/`()`/`[]` OK, 959 lignes), API
  double-signature API 33+ (`writeCharacteristic`/`writeDescriptor`/
  `onCharacteristicChanged`), `requestMtu` avant `discoverServices`, sérialisation
  des écritures GATT (une seule en vol, `onCharacteristicWrite` → pompage), pas
  d'affectation de `val` capturée. **Le premier build doit être fait dans Android
  Studio.**
- Les mesures de latence BLE (10–30 ms) et de débit (15–25 Ko/s) sont des
  **attentes** (théorie GATT + retours NUS usuels) ; seuls les 48 tests locaux du
  relais PC et la latence câble de `CONNEXION_CABLE.md` sont mesurés.

---

## 8. Sécurité

### 8.1 BLE ≠ USB : le médium est radio

| Propriété | Conséquence |
|---|---|
| Portée ≈ 10 m (moins dans une coque) | n'importe qui à proximité **écoute** (sniff) et peut **se connecter** |
| Appairage Just Works (firmware) | aucune protection cryptographique du lien |
| **Auth token applicative** (`ble.c`) | `auth <token>` **obligatoire** en 1re ligne sur `SRC_BLE` ; sans elle le firmware répond `err auth` et **déconnecte** — c'est LA barrière |
| Rate-limit 20 cmd/s sur SRC_BLE (net.c) | un attaquant ne peut pas noyer le rover ; `stop` reste exempt |
| Moteurs coupés à la perte BLE (`ble.c`) | un rover qui sort de portée **s'arrête seul** (si aucun autre client) |

### 8.2 Mesures appliquées (pont)

| Risque | Mesure |
|---|---|
| Sniff à proximité | token jamais en clair dans les logs (`logcat` : `auth ***`) ; **changer le token par défaut** (`ASTRA-CHANGE-ME-…`) dans l'UI Android |
| Client BLE non autorisé | le rover n'exécute rien sans `auth` ; le pont du téléphone **exige aussi** son propre client TCP actif unique |
| Exposition Internet du pont | **ne jamais exposer 19091 hors du tailnet** (pas de port-forward, pas de Funnel) ; ACL Tailscale limitée au PC |
| Processus local PC | bind `127.0.0.1` ; `--token` local (5 essais) ; port 14243 exclusif |
| Injection de lignes `@` | préfixe réservé, refusé (`err reserved`/`@err unknown_control`), jamais écrit sur le NUS |
| Emballement | 200 lignes/s côté téléphone (`@err rate_limit`) + 20 cmd/s firmware |
| Consigne moteur fantôme | jamais de rejeu moteur ; `stop` à chaque (re)connexion/auth, perte de client, watchdog cassé |
| Token erroné | boucle de reconnexion visible (`err auth` en boucle) — le rover reste immobile (aucune commande exécutée) |

### 8.3 À faire côté firmware (plus tard)

1. **Rotation/révocabilité du token** (aujourd'hui : un token unique dans `cfgstore`).
2. Éventuel *allowlist* d'adresses BLE côté firmware (le CYW43 sait filtrer
   l'advertising par adresse) pour éviter que le rover réponde à n'importe quel central.
3. Décision à documenter : faut-il exiger le **bonding/pairing** (LE Secure
   Connections) au lieu de Just Works — plus fort contre le sniff, mais plus fragile
   à la mise en service.

---

## 9. Comparaison des trois liens de commandes

| Critère | WiFi (variante A) | **Câble USB** (C) | **BLE** (D, ce document) |
|---|---|---|---|
| Chemin | PC → tel → WiFi → rover:4242 | PC → tel → **USB CDC** → rover | PC → tel → **BLE NUS MTU247** → rover |
| Latence typique `move` | **2–3 s** en charge (partage vidéo) — sinon 60–150 ms | **10–20 ms** (direct) / 60–150 ms (DERP) | **20–60 ms** (direct) / 100–180 ms (DERP) |
| Gigue | forte (file vidéo) | très faible | faible (intervalles de connexion réguliers) |
| Débit utile | ~1 Mo/s ( partagé) | ~115 Ko/s (série) | **15–25 Ko/s** (5,5 Ko/s nécessaires → OK) |
| Portée | celle du hotspot (~30 m) | 0 m (câble) | **~10 m** (radio) |
| Contrainte mécanique | aucune | **câble tel ↔ rover** (gêne le châssis, l'autonomie : le Pico consomme sur le tel) | **aucune** |
| Auth | token TCP (4242) | **aucune** (console USB de confiance) | **token BLE obligatoire** |
| Sécurité physique | WPA2 hotspot | possession du câble | sniffable à ~10 m → token |
| Redondance | canal historique | secours câblé | secours radio |
| Matériel requis | rien | câble OTG données | rien (BT du Pico W) |

**Choix conseillé** : câble pour les tests de précision et le bench (latence minimale),
BLE pour le déploiement sans contrainte mécanique et comme secours du câble, WiFi
seulement si ni câble ni BLE ne sont disponibles.

---

## 10. Dépannage

| Symptôme | Cause probable | Remède |
|---|---|---|
| `rover « AstraRover » introuvable` en boucle (logcat) | rover éteint, hors de portée, ou Bluetooth du téléphone coupé | allumer le rover ; rapprocher le téléphone (< 5 m) ; activer le BT ; vérifier avec `nRF Connect` |
| `permission BLE manquante` (logcat) | permissions runtime API 31+ non accordées | snippet §5.2c dans `MainActivity`, ou Paramètres → Applications → AstraRover → Permissions |
| `service NUS incomplet (RX/TX absents)` | firmware **sans** `ROVER_BLE=1`, ou autre périphérique nommé pareil | reflasher le firmware (§5.1) ; vérifier les UUID dans `nRF Connect` |
| `err auth` en boucle / `auth refusée par le rover` | token du téléphone ≠ `ROVER_TOKEN` du firmware | corriger le token dans l'UI Android (SharedPreferences `rover`/`token`) puis relancer le service |
| `MTU négocié : 23` (logcat) | téléphone ou rover ne supporte pas 247 | fonctionnel (tranches de 20 o) mais lent ; le firmware MTU 247 en préparation doit corriger |
| Commandes en escalier, `@ble down` fréquents | liaison BLE limite (portée, interférences 2,4 GHz du WiFi/hotspot !) | rapprocher ; **le hotspot WiFi du téléphone brouille son propre BLE** — éloigner le rover du téléphone ou baisser le trafic vidéo ; réduire la qualité MJPEG |
| `@err auth_pending` côté PC au démarrage | le `stop` de reconnexion du relais PC arrive pendant la poignée de main BLE | **normal et sans risque** (le téléphone envoie son propre `stop` après `ok auth`) ; disparaît dès l'auth faite |
| Le rover s'arrête tout seul en roulant | sortie de portée BLE → le firmware coupe les moteurs (sécurité) OU `@ble down` → relais PC hors ligne | comportement **voulu** ; réduire la distance ; le câble ou le WiFi prennent le relais |
| `téléphone injoignable` (relais PC) | Tailscale coupé, ACL, service non démarré | `tailscale status` des deux côtés ; `adb shell am start-foreground-service …` |
| `écoute 19091 impossible` | service déjà lancé ou port pris | `adb shell "cat /proc/net/tcp \| grep 4A93"` ; fermer l'autre instance |
| RTT correct mais pings watchdog parasites dans la console | watchdog (5 s de silence) + sonde e2e PC (5 s) | comportement attendu (les `pong` sont diffusés) ; réduire avec `--e2e 0` côté PC si gênant |
| Les deux ponts (19090 câble + 19091 BLE) lancés ensemble | deux sources écrivent sur le rover, les `stop` se croisent | **ne lancer qu'un pont à la fois** (l'un OU l'autre) |

---

## 11. Intégration future dans GUIDE.md §8 (texte à recopier)

> **Section à ajouter dans GUIDE.md §8**, après la variante C (câble). Aucune
> modification faite ici (contrainte de livraison) ; ce bloc est prêt à coller.

```markdown
| **D — BLE NUS** (nouveau) | PC ─Tailscale─ tel ─**BLE MTU247**─ rover | 20–60 ms direct (100–180 si DERP), stable | `app/rover_ble_relay.py`, `android/.../BleRelay.kt`, `CONNEXION_BLE.md` |

**Variante D — BLE (sans câble).** Le téléphone reste la passerelle, mais le dernier
saut est radio : `BleRelay.kt` (service `dataSync`) scanne le NUS « AstraRover »
(service `6E400001-…`, RX `0002` write, TX `0003` notify), négocie `requestMtu(247)`,
s'authentifie avec le token (SharedPreferences, masqué dans logcat) et sert un TCP
**19091** ; le PC lance `py app\rover_ble_relay.py --phone 100.75.57.23`, qui écoute
`127.0.0.1:14243` et relaie. L'app PC se connecte sur `ROVER_HOST=127.0.0.1` +
`ROVER_PORT=14243` (bannière `hello ble-relay`). La vidéo MJPEG reste sur le hotspot.
Même politique `stop` que le câble (`stop` à chaque reconnexion/auth, jamais de rejeu
moteur, file non-motion) + **token obligatoire sur le canal BLE** (SRC_BLE, `ble.c`),
le firmware coupant seul les moteurs à la perte BLE. Débit utile 15–25 Ko/s pour
~5,5 Ko/s de commandes+télémétrie ; portée ~10 m. ⚠️ Ne jamais exposer 19091 hors du
tailnet. Détails, tests et dépannage : `CONNEXION_BLE.md`.
```

Autres retouches cohérentes (même passage que le câble, §12 de `CONNEXION_CABLE.md`) :

| Fichier / section | Ajout proposé |
|---|---|
| GUIDE.md §2 (arborescence) | `app/rover_ble_relay.py` + `CONNEXION_BLE.md` |
| GUIDE.md §6.1 (canaux) | ligne `BLE NUS via Tailscale (19091) \| rover_ble_relay.py + BleRelay.kt \| token BLE obligatoire` |
| GUIDE.md §7.9 / §11 (Android) | fichier `BleRelay.kt` (service `dataSync`, scan + GATT + auth, TCP 19091, **aucune dépendance Gradle**) |
| GUIDE.md §13 (tests) | « 48/48 vérifications relais BLE (`%TEMP%\astra_rover\test_rover_ble_relay.py`) » |
| ROADMAP.md | case « variante D BLE » + reste : build APK, mesures RTT réelles, firmware MTU 247 |
| `app/rover_conn.py` | profil `ble` (`host=127.0.0.1`, `port=14243`) aux côtés du profil `cable` |

---

## 12. Risques et limites connus

| Risque | Impact | Mitigation / statut |
|---|---|---|
| `BleRelay.kt` non compilé ici | premier build possiblement à corriger | §7.3, code revu API par API ; build Studio à faire |
| Coexistence WiFi (hotspot vidéo) + BLE dans le même 2,4 GHz | interférences, `@ble down` intermittents | éloigner rover/téléphone ; réduire MJPEG ; watchdog + reconnexion auto (1→15 s) |
| Firmware actuel : MTU par défaut 23 | trames de 20 o, débit ~1–3 Ko/s → **sous** les 5,5 Ko/s de pointe | **le firmware MTU 247 en préparation est requis** pour la pleine utilisation ; `BleRelay.kt` est déjà prêt (demande 247, s'adapte sinon) |
| Portée ~10 m en champ libre, moins dans la coque | coupures si le rover s'éloigne | le rover s'arrête seul (sécurité firmware) ; watchdog téléphone ; relais PC reconnexion + file non-motion |
| `auth_pending` pendant la poignée de main (1–2 s) | le `stop`/`status` du PC pendant l'auth est refusé | sans risque (moteurs déjà coupés) ; le téléphone envoie son propre `stop` après `ok auth` |
| Les deux ponts (câble + BLE) actifs en même temps | commandes croisées, `stop` en rafale | ne lancer qu'un pont à la fois (documenté §2) |
| Token par défaut jamais changé | quiconque lit le dépôt pilote le rover à 10 m | **changer le token** dans l'UI (§8.2) |
| Fifo TX firmware 8 × 160 o | pertes silencieuses si débit > capacité | garde-fous : file 32 relais PC, rate-limit téléphone, refus hors ligne |

---

## 13. Prochaines étapes (ordre conseillé)

1. **Builder l'APK** (3-4 lignes de manifeste, §5.2 — aucune dépendance Gradle) ;
   corriger les éventuelles erreurs de compilation (code non compilé ici).
2. **Finaliser le firmware MTU 247** (en préparation) et reflasher ; vérifier
   `MTU négocié : 247` dans logcat.
3. **Valider sur le rover** : §7.2 étapes 1→9, noter `last_rtt_ms` réel (direct vs
   DERP), mesurer le débit réel en télémétrie maximale, et l'effet de la coexistence
   hotspot WiFi + BLE.
4. **Profil `ble`** dans `app/rover_conn.py` (avec le profil `cable`) → bouton dans
   l'UI, plus de variables d'environnement.
5. **Supervision** : exposer `BleRelay.gattConnecte`/`authentifie`/`mtuNegocie`/
   `dernierErreur` dans l'UI Android (pastille « BLE OK »), et les `stats` du relais
   PC dans l'onglet Console.
6. **Choix d'exploitation** : documenter quand utiliser câble vs BLE (§9) et brancher
   le basculement automatique éventuel (câble → BLE) dans `conn_watchdog.py` — projet
   futur, hors périmètre de cette livraison.

---

## 14. Mémo des commandes

```powershell
# --- téléphone
& $adb shell am start-foreground-service -n com.astrarover.app/.BleRelay
& $adb logcat -s BleRelay
& $adb shell "cat /proc/net/tcp | grep 4A93"          # 19091 en écoute

# --- PC : relais BLE
py app\rover_ble_relay.py --phone 100.75.57.23 --verbose
py app\rover_ble_relay.py --simulate --cmd ping --cmd status   # démo sans matériel

# --- PC : client à travers le BLE
$env:ROVER_PORT='14243'; $env:ROVER_HOST='127.0.0.1'; py app\rover_app.py
py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd ping --cmd status --cmd "move 20 0 0" --cmd stop
py infra\pc\relay_check.py --host 127.0.0.1 --port 14243 --pings 30

# --- tests locaux du relais (sans matériel)
py -3.12 %TEMP%\astra_rover\test_rover_ble_relay.py          # 48/48
py -3.12 -m py_compile app\rover_ble_relay.py
```


---

## 15. Firmware `firmware_ble_native` (10/12/2026) : réécriture 100% BLE, lien stable

### 15.1 Pourquoi une réécriture

La variante `github/firmware_c_ble` (firmware WiFi avec canal BLE greffé) souffrait d'un gel
de core0 reproductible : le lien BLE tombait toutes les ~13-30 s (status=8 côté téléphone),
et le Pico se réinitialisait en `reset cause: wd=1` (watchdog). Trois itérations de
diagnostic (marqueurs `hb` 1 Hz, `txS>/HTX>/BWT>/HWB>` dans le chemin HCI du SDK) ont montré :

- le gel suivait systématiquement le **premier paquet RX après une période d'inactivité**
  (le paquet `auth` juste après le CCCD enable) ;
- les garde-fous ajoutés (attentes DMA bornées dans `cyw43_bus_pio_spi.c`, boucle HCI
  bornée `PICO_BTSTACK_CYW43_MAX_HCI_PROCESS_LOOP_COUNT=32`, ioctls 20 ms) n'ont pas
  suffi — le gel se situait dans l'interation boucle principale / `cyw43_arch_poll()` /
  btstack, héritée de l'architecture WiFi (lwIP poll).

La réécriture `github/firmware_ble_native` repart d'une base minimale :

- **`pico_cyw43_arch_none`** (threadsafe_background) : le SDK pilote BTstack dans son
  propre contexte d'interruption basse priorité ; la boucle principale n'appelle
  **jamais** `cyw43_arch_poll()`. Plus aucun lwIP/TCP/mDNS/HTTP/OTA/blackbox/macro/cfgstore.
- **adv ré-armé à chaque déconnexion** (le firmware_c_ble ne le faisait qu'au
  `HCI_STATE_WORKING` : après une chute, l'annonce restait muette des minutes entières).
- **aucune demande de mise à jour des paramètres de connexion** (le build 16:16 la
  diffèrait de 5 s ; le lien tombait exactement ~10 s après l'update appliquée).
- **aucun printf dans les handlers btstack** (contexte IRQ) : tout passe par des anneaux
  single-producer/single-consumer ; le main consomme et imprime.
- bug fixé en cours de route : `getchar_timeout_us(0)` rend `PICO_ERROR_TIMEOUT` (et non
  `PICO_ERROR_NO_DATA`) quand il n'y a rien — comparer à la mauvaise constante figeait la
  boucle dans la console USB (garbage 0xFF + `err unknown` sur toute commande).

### 15.2 Fichiers

| Fichier | Rôle |
|---|---|
| `github/firmware_ble_native/CMakeLists.txt` | build minimal (`pico_cyw43_arch_none` + `pico_btstack_ble` + `pico_btstack_cyw43`), GATT généré |
| `src/main.c` | init + boucle courte : événements BLE, commandes, dead-man, console USB, LED 1 Hz, hb 5 s |
| `src/ble_link.c/.h` | serveur NUS : anneaux RX/TX/événements, pump TX borné (budget 4 notifications), timer btstack 10 ms |
| `src/cmd.c/.h` | `auth <token>`, `ping`, `status`, `stop`, `move vx vy w`, `mot c0..c3`, `speed [pct]`, `bat`, `help`, `reboot` |
| `src/motors.c/.h` | Yahboom 4CH I2C0 @0x26, rampe asymétrique, dead-man 500 ms, batterie reg 0x08, core1 100 Hz |
| `src/ble_nus.gatt`, `src/btstack_config.h`, `src/ble_frag.c/.h` | repris de `firmware_c_ble` (prouvés) |
| `src/config.h` | `NATIVE_TOKEN` (**en dur** : `ASTRA-CHANGE-ME-7f3d9a2c` — pas de cfgstore) |

### 15.3 Build / flash / chaîne

```powershell
# build ( UF2 dans build\rover_fw.uf2, ~334 Ko )
powershell -ExecutionPolicy Bypass -File github\firmware_ble_native\build_ble_native.ps1

# flash BOOTSEL : copier l'UF2 sur C:\temp\rover_fw_BUILD1413_blefix.uf2 puis
py -3.12 C:\temp\watch_rpi.py     # appuyer BOOTSEL + rebrancher le Pico W

# chaîne inchangée : relais PC puis client
py app\rover_ble_relay.py --phone 100.75.57.23 --verbose
py app\client_pc.py --host 127.0.0.1 --port 14243 --cmd status
```

Le token applicatif est identique à celui du téléphone (`SharedPreferences rover/token`)
et du relais : `ASTRA-CHANGE-ME-7f3d9a2c`. Le profil `ble` de `app/rover_conn.py`
(127.0.0.1:14243) est ajouté au sélecteur de `rover_app.py`.

### 15.4 Tests du 10/12/2026 (build 18:02, tous réussis)

| Test | Résultat |
|---|---|
| Lien BLE : connexion + auth + MTU 247 | `ble=1 auth=1`, aucune chute (l'ancien tenait ~14 s) |
| Rover sans reset | `up=500 s` continu, aucun `wd=1` |
| `status` en boucle via 14243 | **20/20 OK** (3 s d'intervalle) |
| `move 25 0 0` (roues en l'air) | `ok move`, consignes `-175` sur 4 canaux, moteurs tournent |
| Dead-man 500 ms | arrêt auto confirmé (cons repassent à 0) |
| `stop` | `ok stop`, cons=0 |
| Chute BLE (force-stop du service Android pendant `move`) | moteurs coupés, `ble=0` détecté en < 2 s |
| Redémarrage du service Android | reconnexion automatique, `ok status` à nouveau à travers tout le pont |
