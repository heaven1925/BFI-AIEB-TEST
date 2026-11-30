# Uygulamayi derler, eSRAM'e yukler ve calistirir (debug'siz).
#   scripts\run.ps1                 -> blink
#   scripts\run.ps1 -App blink -NoBuild
#
# eNVM'ye dokunmaz: kart resetlenince ya da gucu kesilince eNVM'deki uygulama geri gelir.
param(
    [string]$App = 'blink',
    [switch]$NoBuild
)
. "$PSScriptRoot\env.ps1"

if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -App $App -Mem esram }

$elf = Get-ElfPath $App 'esram'
if (-not (Test-Path $elf)) { throw "ELF yok: $elf" }

$logDir = Join-Path $SF2.Build '_log'
$server = Start-OpenOcdServer $logDir
try {
    $lines = Invoke-GdbBatch "$PSScriptRoot\gdb\run-esram.gdb" $elf $logDir
    $lines | Where-Object { $_ -match '^(Loading|Start address|Transfer rate|  yuklendi)|rror' } |
        Where-Object { $_ -notmatch 'Remote communication error' }   # 'monitor shutdown' sonrasi beklenen satir
    if (-not ($lines -match '^  yuklendi')) { throw "Yukleme basarisiz. Ayrinti: $logDir" }
}
finally {
    Stop-OpenOcdServer $server
}
"Calisiyor (eSRAM). Seri cikti icin: scripts\serial.ps1"
