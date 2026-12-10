# build_ble.ps1 — build de la variante BLE (firmware_c_ble) dans build_ble/.
#
# Memes flags que ../firmware_c/build.ps1 (meme toolchain, meme SDK, memes
# definitions de pile) ; seul le repertoire de build change (build_ble) et une
# verification de taille est ajoutee : le .bin doit rester < SLOT_B_MAX
# (0x7F000 = 520192 o), sinon l'OTA/backup du slot A casse.
#
# Usage :  powershell -ExecutionPolicy Bypass -File build_ble.ps1
$ErrorActionPreference = 'Stop'
$PROJ = Split-Path -Parent $MyInvocation.MyCommand.Path
$env:Path = "C:\tools\cmake\bin;C:\tools\ninja;C:\tools\armgcc\bin;C:\tools\mingw\bin;$env:Path"
$env:CC  = 'C:\tools\mingw\bin\gcc.exe'
$env:CXX = 'C:\tools\mingw\bin\g++.exe'
$env:CFLAGS   = '-include stdint.h -DPICO_STACK_SIZE=0x2000 -DPICO_CORE1_STACK_SIZE=0x1000'
$env:CXXFLAGS = '-include cstdint -DPICO_STACK_SIZE=0x2000 -DPICO_CORE1_STACK_SIZE=0x1000'
$env:PICO_SDK_PATH = 'C:/pico-sdk'
Set-Location $PROJ
if (Test-Path build_ble) { Remove-Item -Recurse -Force build_ble }
& cmake -G Ninja -B build_ble -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk -DPICO_NO_PICOTOOL=1 -DPICO_STDIO_USB=ON -DPICO_STDIO_UART=OFF -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'cmake fail' }
& ninja -C build_ble rover_fw.elf
if ($LASTEXITCODE -ne 0) { throw 'ninja fail' }
& arm-none-eabi-size build_ble\rover_fw.elf
& arm-none-eabi-objcopy -O binary build_ble\rover_fw.elf build_ble\rover_fw.bin
if ($LASTEXITCODE -ne 0) { throw 'objcopy fail' }
$len = (Get-Item build_ble\rover_fw.bin).Length
$max = 0x7F000   # SLOT_B_MAX (src/config.h) : 520192 octets
Write-Host ("rover_fw.bin = {0} octets / SLOT_B_MAX = {1} (marge {2})" -f $len, $max, ($max - $len))
if ($len -ge $max) { throw "BIN TROP GROS : $len >= $max (le firmware ne tiendrait pas dans le slot A OTA)" }
& py -3.12 make_uf2.py --from-bin build_ble\rover_fw.bin -o build_ble\rover_fw.uf2
if ($LASTEXITCODE -ne 0) { throw 'uf2 gen fail' }
& py -3.12 make_uf2.py --check build_ble\rover_fw.uf2
if ($LASTEXITCODE -ne 0) { throw 'uf2 check fail' }
Get-Item build_ble\rover_fw.bin, build_ble\rover_fw.uf2 | Select-Object Name, Length, LastWriteTime
