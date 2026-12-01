# diag/ — Diagnostic du bring-up CYW43 sur Pico W (RP2040)

Firmware minimal dont le seul but est de dire **à quelle étape exacte** un Pico W
s'arrête au démarrage quand le firmware complet ne produit aucun log série.

## Principe (voir `diag.c`)

- Le **watchdog est armé avant tout** (8 s). Si une étape se bloque, la carte
  reboote toute seule et le boot suivant affiche le dernier stade atteint
  (stocké dans `watchdog_hw->scratch[0]`, qui survit au reset watchdog).
- On **attend que le terminal USB soit connecté** (`stdio_usb_connected()`) avant
  le 1er printf, parce que stdio_usb jette silencieusement tout ce qui est émis
  avant — c'est la cause classique du « 0 octet sur le COM ».
- Heartbeat `alive ...` chaque seconde : on peut ouvrir le terminal à n'importe
  quel moment.
- Stades tracés : `boot → usb → avant cyw43_arch_init → après cyw43_arch_init
  → avant enable_ap_mode (1er vrai accès PIO/SPI/DMA à la puce) → après
  enable_ap_mode → boucle`.

## Build (toolchain portable, identique à `../build3.ps1`)

```powershell
$env:Path = "C:\tools\cmake\bin;C:\tools\ninja;C:\tools\armgcc\bin;C:\tools\mingw\bin;$env:Path"
$env:CC  = 'C:\tools\mingw\bin\gcc.exe'
$env:CXX = 'C:\tools\mingw\bin\g++.exe'
$env:CFLAGS   = '-include stdint.h'
$env:CXXFLAGS = '-include cstdint'
cd firmware_c\diag
cmake -G Ninja -B build -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk -DPICO_NO_PICOTOOL=1 -DCMAKE_BUILD_TYPE=Release
ninja -C build cyw43_diag.elf
arm-none-eabi-objcopy -O binary build\cyw43_diag.elf build\cyw43_diag.bin
py -3.12 ..\make_uf2.py --from-bin build\cyw43_diag.bin -o build\cyw43_diag.uf2
py -3.12 ..\make_uf2.py --check build\cyw43_diag.uf2
```

(`pico_sdk_import.cmake` est copié dans ce dossier, le `include()` du
CMakeLists fonctionne tel quel. `-DPICO_NO_PICOTOOL=1` évite que
`pico_add_extra_outputs` ne tente de télécharger picotool.)

## Flash + lecture

1. BOOTSEL + replug → lecteur `RPI-RP2` (vérifier `INFO_UF2.TXT` = RPI-RP2).
2. Copier `build\cyw43_diag.uf2` sur le lecteur, éjecter, rebrancher sans BOOTSEL.
3. Ouvrir le port COM du `2e8a:000a` (détection auto, ex-COM8) **avant** le boot
   (ex: `py -3.12 C:\Users\hugop\AppData\Local\Temp\serial_log.py`).

## Interprétation

| Dernier log | Signification |
|---|---|
| `REBOOT WATCHDOG ... avant cyw43_arch_init` | blocage dans `cyw43_arch_init()` (bus PIO SPI) |
| `après cyw43_arch_init` mais pas `avant enable_ap_mode` | init OK, le plantage est au 1er accès puce |
| `ECHEC SILENCIEUX : puce non initialisee` | `enable_ap_mode()` n'a rien levé (`itf_state`) : bring-up CYW43 KO |
| `OK : SSID PICO-DIAG diffuse` + `alive` en boucle | CYW43 sain → le problème est ailleurs (lwIP, pile, code applicatif) |

## Étape A → étape B (dans `CMakeLists.txt`)

- **Étape A (actuel)** : `pico_cyw43_arch_none` — isole uniquement le bring-up du
  CYW43, sans lwIP.
- **Étape B** : si A réussit, remplacer par `pico_cyw43_arch_lwip_poll`, copier
  `../src/lwipopts.h` ici et décommenter `target_include_directories(...)`.
