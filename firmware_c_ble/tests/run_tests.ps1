# tests/run_tests.ps1 — tests HOST du firmware (gcc mingw, PAS le SDK Pico).
#
# Ces tests compilent les VRAIS sources de src/ (net.c, motors.c, ble_frag.c)
# contre les mocks de tests/mock/ : ils tournent sur Windows, sans Pico, sans flash.
# Ils ne font PAS partie du build firmware (CMakeLists.txt ignore tests/).
#
# Usage :  powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1
#
# Tests :
#   test_net_ratelimit    : "stop" jamais rate-limite, 25 move/s acceptes,
#                           move < 150 ms apres stop ignore, ACK ok stop/ok move   (ROVER_BLE=0)
#   test_motors_deadman   : dead-man 500 ms, non-regression client 25 Hz,
#                           rampe asymetrique (deceleration 3-4 x acceleration)      (ROVER_BLE=0)
#   test_ble_frag         : fragmentation TX BLE : 244 o/notification a MTU 247,
#                           20 o a MTU 23, borne a 244 meme si le central demande 517,
#                           concatenation sans perte                                (ble_frag.c seul)
#   test_ble_channel      : canal BLE de la variante firmware_c_ble : rate-limit
#                           identique TCP (ring BLE separe, "stop" exempte), auth
#                           obligatoire, telemetrie 10 Hz en BLE / 20 Hz en TCP,
#                           commande "tlble", OTA refusee par BLE               (ROVER_BLE=1)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$proj = Split-Path -Parent $here
Set-Location $proj

# gcc mingw (meme toolchain hote que le build firmware)
$gcc = 'C:\tools\mingw\bin\gcc.exe'
if (-not (Test-Path $gcc)) {
    $c = Get-Command gcc -ErrorAction SilentlyContinue
    if (-not $c) { throw "gcc introuvable (ni C:\tools\mingw\bin\gcc.exe ni dans le PATH)" }
    $gcc = $c.Source
}

$out = Join-Path $here 'build'
New-Item -ItemType Directory -Force -Path $out | Out-Null

# base commune a tous les tests
$base = @('-std=gnu11', '-g', '-O1', '-DHOST_TEST=1',
          '-Itests/mock', '-Isrc', '-Wall', '-Wextra', '-Wno-unused-parameter')

# pico stubs + drivers reels : inutiles pour un test de logique pure (ble_frag)
$stubs = @('tests/mock_stubs.c', 'src/motors.c')

$tests = @(
    @{ name = 'test_net_ratelimit';  src = 'src/net.c';      defs = @('-DROVER_BLE=0', '-DROVER_TLS=0'); stubs = $true },
    @{ name = 'test_motors_deadman'; src = '';               defs = @('-DROVER_BLE=0', '-DROVER_TLS=0'); stubs = $true },
    @{ name = 'test_ble_frag';       src = 'src/ble_frag.c'; defs = @('-DROVER_BLE=1', '-DROVER_TLS=0'); stubs = $false },
    @{ name = 'test_ble_channel';    src = 'src/net.c';      defs = @('-DROVER_BLE=1', '-DROVER_TLS=0'); stubs = $true }
)

$fail = 0
foreach ($t in $tests) {
    $exe = Join-Path $out ($t.name + '.exe')
    $gccArgs = @("tests/$($t.name).c") + $base + $t.defs
    if ($t.stubs) { $gccArgs += $stubs }
    if ($t.src) { $gccArgs += $t.src }
    $gccArgs += @('-o', $exe, '-lm')
    Write-Host "== compile $($t.name) == ($($t.defs -join ' '))"
    & $gcc @gccArgs
    if ($LASTEXITCODE -ne 0) { Write-Host "COMPILE FAIL $($t.name)"; $fail++; continue }
    Write-Host "== run $($t.name) =="
    & $exe
    if ($LASTEXITCODE -ne 0) { Write-Host "TEST FAIL $($t.name)"; $fail++ }
}

if ($fail) { Write-Host "$fail test(s) en echec"; exit 1 }
Write-Host "TOUS LES TESTS HOST PASSENT"
exit 0
