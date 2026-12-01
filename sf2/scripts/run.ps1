# Builds an application, loads it into eSRAM and runs it (without debugging).
#   scripts\run.ps1                 -> blink
#   scripts\run.ps1 -App blink -NoBuild
#   scripts\run.ps1 -Elf examples\02_example-a429-ic1-ballard\Debug\a429_ic1_ballard.elf
#                                   -> loads an ELF built elsewhere (examples); no build step
#
# Does not touch eNVM: after a reset or power cycle the application in eNVM runs again.
param(
    [string]$App = 'blink',
    [switch]$NoBuild,
    [string]$Elf
)
. "$PSScriptRoot\env.ps1"

if ($Elf) {
    $elf = (Resolve-Path $Elf).Path
} else {
    if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -App $App -Mem esram }
    $elf = Get-ElfPath $App 'esram'
}
if (-not (Test-Path $elf)) { throw "ELF not found: $elf" }

$logDir = Join-Path $SF2.Build '_log'
$server = Start-OpenOcdServer $logDir
try {
    $lines = Invoke-GdbBatch "$PSScriptRoot\gdb\run-esram.gdb" $elf $logDir
    $lines | Where-Object { $_ -match '^(Loading|Start address|Transfer rate|  loaded)|rror' } |
        Where-Object { $_ -notmatch 'Remote communication error' }   # expected line after 'monitor shutdown'
    if (-not ($lines -match '^  loaded')) { throw "Load failed. Details: $logDir" }
}
finally {
    Stop-OpenOcdServer $server
}
"Running (eSRAM). Serial output: scripts\serial.ps1"
