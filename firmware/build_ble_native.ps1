# build_ble_native.ps1 — build du firmware BLE natif (firmware_ble_native).
# Usage :  powershell -ExecutionPolicy Bypass -File build_ble_native.ps1
$ErrorActionPreference = 'Stop'
$PROJ = Split-Path -Parent $MyInvocation.MyCommand.Path
$env:Path = "C:\tools\cmake\bin;C:\tools\ninja;C:\tools\armgcc\bin;C:\tools\mingw\bin;$env:Path"
$env:CC  = 'C:\tools\mingw\bin\gcc.exe'
$env:CXX = 'C:\tools\mingw\bin\g++.exe'
$env:CFLAGS   = '-include stdint.h'
$env:CXXFLAGS = '-include cstdint'
$env:PICO_SDK_PATH = 'C:/pico-sdk'
Set-Location $PROJ
if (Test-Path build) { Remove-Item -Recurse -Force build }
& cmake -G Ninja -B build -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk -DPICO_NO_PICOTOOL=1 -DPICO_STDIO_USB=ON -DPICO_STDIO_UART=OFF -DCMAKE_BUILD_TYPE=MinSizeRel
if ($LASTEXITCODE -ne 0) { throw 'cmake fail' }
& ninja -C build rover_fw.elf
if ($LASTEXITCODE -ne 0) { throw 'ninja fail' }
& arm-none-eabi-size build\rover_fw.elf
& arm-none-eabi-objcopy -O binary build\rover_fw.elf build\rover_fw.bin
if ($LASTEXITCODE -ne 0) { throw 'objcopy fail' }
$len = (Get-Item build\rover_fw.bin).Length
Write-Host ("rover_fw.bin = {0} octets (flash Pico W 2 Mo : marge {1})" -f $len, (2097152 - $len))
& py -3.12 make_uf2.py --from-bin build\rover_fw.bin -o build\rover_fw.uf2
if ($LASTEXITCODE -ne 0) { throw 'uf2 gen fail' }
& py -3.12 make_uf2.py --check build\rover_fw.uf2
if ($LASTEXITCODE -ne 0) { throw 'uf2 check fail' }
Get-Item build\rover_fw.bin, build\rover_fw.uf2 | Select-Object Name, Length, LastWriteTime
