# Uygulamayi eNVM icin derler ve eNVM'ye KALICI olarak yazar.
#   scripts\flash-envm.ps1 -App blink
#
# DIKKAT: karttaki mevcut eNVM uygulamasinin uzerine yazar. Once yedek alin:
#   scripts\envm-backup.ps1
# Onay sorar; sormadan yazmak icin -Force.
#
# NOT: bu betik kart uzerinde henuz DENENMEDI (mevcut eNVM icerigini bozmamak icin).
param(
    [string]$App = 'blink',
    [switch]$NoBuild,
    [switch]$Force
)
. "$PSScriptRoot\env.ps1"

if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -App $App -Mem envm }
$elf = Get-ElfPath $App 'envm'
if (-not (Test-Path $elf)) { throw "ELF yok: $elf" }

if (-not $Force) {
    $answer = Read-Host "eNVM'deki mevcut uygulamanin uzerine '$App' yazilacak. Devam? (evet/hayir)"
    if ($answer -ne 'evet') { "Vazgecildi."; return }
}

$logDir = Join-Path $SF2.Build '_log'
$server = Start-OpenOcdServer $logDir
try {
    $lines = Invoke-GdbBatch "$PSScriptRoot\gdb\flash-envm.gdb" $elf $logDir
    $lines | Where-Object { $_ -match '^(Loading|Start address|Transfer rate|Section|  yazildi)|rror|MIS-MATCHED' } |
        Where-Object { $_ -notmatch 'Remote communication error' }   # 'monitor shutdown' sonrasi beklenen satir
    if (-not ($lines -match '^  yazildi')) { throw "Yazma basarisiz. Ayrinti: $logDir" }
}
finally {
    Stop-OpenOcdServer $server
}
"eNVM'ye yazildi; kart resetlendi."
