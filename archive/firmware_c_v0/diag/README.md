# diag/ â€” Diagnostic du bring-up CYW43 sur Pico W (RP2040)

Firmware minimal dont le seul but est de dire **Ã  quelle Ã©tape exacte** un Pico W
s'arrÃªte au dÃ©marrage quand le firmware complet ne produit aucun log sÃ©rie.

## Principe (voir `diag.c`)

- Le **watchdog est armÃ© avant tout** (8 s). Si une Ã©tape se bloque, la carte
  reboote toute seule et le boot suivant affiche le dernier stade atteint
  (stockÃ© dans `watchdog_hw->scratch[0]`, qui survit au reset watchdog).
- On **attend que le terminal USB soit connectÃ©** (`stdio_usb_connected()`) avant
  le 1er printf, parce que stdio_usb jette silencieusement tout ce qui est Ã©mis
  avant â€” c'est la cause classique du Â« 0 octet sur le COM Â».
- Heartbeat `alive ...` chaque seconde : on peut ouvrir le terminal Ã  n'importe
  quel moment.
- Stades tracÃ©s : `boot â†’ usb â†’ avant cyw43_arch_init â†’ aprÃ¨s cyw43_arch_init
  â†’ avant enable_ap_mode (1er vrai accÃ¨s PIO/SPI/DMA Ã  la puce) â†’ aprÃ¨s
  enable_ap_mode â†’ boucle`.

## Build (toolchain portable, identique Ã  `../build3.ps1`)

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

(`pico_sdk_import.cmake` est copiÃ© dans ce dossier, le `include()` du
CMakeLists fonctionne tel quel. `-DPICO_NO_PICOTOOL=1` Ã©vite que
`pico_add_extra_outputs` ne tente de tÃ©lÃ©charger picotool.)

## Flash + lecture

1. BOOTSEL + replug â†’ lecteur `RPI-RP2` (vÃ©rifier `INFO_UF2.TXT` = RPI-RP2).
2. Copier `build\cyw43_diag.uf2` sur le lecteur, Ã©jecter, rebrancher sans BOOTSEL.
3. Ouvrir le port COM du `2e8a:000a` (dÃ©tection auto, ex-COM8) **avant** le boot
   (ex: `py -3.12 C:\Users\hugop\AppData\Local\Temp\serial_log.py`).

## InterprÃ©tation

| Dernier log | Signification |
|---|---|
| `REBOOT WATCHDOG ... avant cyw43_arch_init` | blocage dans `cyw43_arch_init()` (bus PIO SPI) |
| `aprÃ¨s cyw43_arch_init` mais pas `avant enable_ap_mode` | init OK, le plantage est au 1er accÃ¨s puce |
| `ECHEC SILENCIEUX : puce non initialisee` | `enable_ap_mode()` n'a rien levÃ© (`itf_state`) : bring-up CYW43 KO |
| `OK : SSID PICO-DIAG diffuse` + `alive` en boucle | CYW43 sain â†’ le problÃ¨me est ailleurs (lwIP, pile, code applicatif) |

## Ã‰tape A â†’ Ã©tape B (dans `CMakeLists.txt`)

- **Ã‰tape A (actuel)** : `pico_cyw43_arch_none` â€” isole uniquement le bring-up du
  CYW43, sans lwIP.
- **Ã‰tape B** : si A rÃ©ussit, remplacer par `pico_cyw43_arch_lwip_poll`, copier
  `../src/lwipopts.h` ici et dÃ©commenter `target_include_directories(...)`.
