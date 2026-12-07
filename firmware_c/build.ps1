<<<<<<< HEAD
$ErrorActionPreference = 'Stop'
$PROJ = 'C:\ALL\Cours\AERO 2\Rover\Documents Mistral\_work\p-logbox\firmware_c'
$env:Path = "C:\tools\cmake\bin;C:\tools\ninja;C:\tools\armgcc\bin;C:\tools\mingw\bin;$env:Path"
$env:CC  = 'C:\tools\mingw\bin\gcc.exe'
$env:CXX = 'C:\tools\mingw\bin\g++.exe'
$env:CFLAGS   = '-include stdint.h -DPICO_STACK_SIZE=0x2000 -DPICO_CORE1_STACK_SIZE=0x1000'
$env:CXXFLAGS = '-include cstdint -DPICO_STACK_SIZE=0x2000 -DPICO_CORE1_STACK_SIZE=0x1000'
$env:PICO_SDK_PATH = 'C:/pico-sdk'
Set-Location $PROJ
if (Test-Path build) { Remove-Item -Recurse -Force build }
& cmake -G Ninja -B build -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk -DPICO_NO_PICOTOOL=1 -DPICO_STDIO_USB=ON -DPICO_STDIO_UART=OFF -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'cmake fail' }
& ninja -C build rover_fw.elf
if ($LASTEXITCODE -ne 0) { throw 'ninja fail' }
& arm-none-eabi-size build\rover_fw.elf
& arm-none-eabi-objcopy -O binary build\rover_fw.elf build\rover_fw.bin
if ($LASTEXITCODE -ne 0) { throw 'objcopy fail' }
& py -3.12 make_uf2.py --from-bin build\rover_fw.bin -o build\rover_fw.uf2
if ($LASTEXITCODE -ne 0) { throw 'uf2 gen fail' }
& py -3.12 make_uf2.py --check build\rover_fw.uf2
Get-Item build\rover_fw.bin, build\rover_fw.uf2 | Select-Object Name, Length, LastWriteTime
=======
$ErrorActionPreference = 'Stop'
$PROJ = 'C:\ALL\Cours\AERO 2\Rover\Documents Mistral\_work\p-logbox\firmware_c'
$env:Path = "C:\tools\cmake\bin;C:\tools\ninja;C:\tools\armgcc\bin;C:\tools\mingw\bin;$env:Path"
$env:CC  = 'C:\tools\mingw\bin\gcc.exe'
$env:CXX = 'C:\tools\mingw\bin\g++.exe'
$env:CFLAGS   = '-include stdint.h -DPICO_STACK_SIZE=0x2000 -DPICO_CORE1_STACK_SIZE=0x1000'
$env:CXXFLAGS = '-include cstdint -DPICO_STACK_SIZE=0x2000 -DPICO_CORE1_STACK_SIZE=0x1000'
$env:PICO_SDK_PATH = 'C:/pico-sdk'
Set-Location $PROJ
if (Test-Path build) { Remove-Item -Recurse -Force build }
& cmake -G Ninja -B build -DPICO_BOARD=pico_w -DPICO_SDK_PATH=C:/pico-sdk -DPICO_NO_PICOTOOL=1 -DPICO_STDIO_USB=ON -DPICO_STDIO_UART=OFF -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'cmake fail' }
& ninja -C build rover_fw.elf
if ($LASTEXITCODE -ne 0) { throw 'ninja fail' }
& arm-none-eabi-size build\rover_fw.elf
& arm-none-eabi-objcopy -O binary build\rover_fw.elf build\rover_fw.bin
if ($LASTEXITCODE -ne 0) { throw 'objcopy fail' }
& py -3.12 make_uf2.py --from-bin build\rover_fw.bin -o build\rover_fw.uf2
if ($LASTEXITCODE -ne 0) { throw 'uf2 gen fail' }
& py -3.12 make_uf2.py --check build\rover_fw.uf2
Get-Item build\rover_fw.bin, build\rover_fw.uf2 | Select-Object Name, Length, LastWriteTime
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
