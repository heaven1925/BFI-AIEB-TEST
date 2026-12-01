# Builds an application for eNVM and writes it PERMANENTLY to eNVM.
#   scripts\flash-envm.ps1 -App blink
#
# WARNING: overwrites the existing eNVM application on the board. Take a backup first:
#   scripts\envm-backup.ps1
# Asks for confirmation; -Force writes without asking.
#
# NOTE: this script has NOT been tried on the board yet (to preserve the current eNVM contents).
param(
    [string]$App = 'blink',
    [switch]$NoBuild,
    [switch]$Force
)
. "$PSScriptRoot\env.ps1"

if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -App $App -Mem envm }
$elf = Get-ElfPath $App 'envm'
if (-not (Test-Path $elf)) { throw "ELF not found: $elf" }

if (-not $Force) {
    $answer = Read-Host "The existing eNVM application will be overwritten with '$App'. Continue? (yes/no)"
    if ($answer -ne 'yes') { "Cancelled."; return }
}

$logDir = Join-Path $SF2.Build '_log'
$server = Start-OpenOcdServer $logDir
try {
    $lines = Invoke-GdbBatch "$PSScriptRoot\gdb\flash-envm.gdb" $elf $logDir
    $lines | Where-Object { $_ -match '^(Loading|Start address|Transfer rate|Section|  written)|rror|MIS-MATCHED' } |
        Where-Object { $_ -notmatch 'Remote communication error' }   # expected line after 'monitor shutdown'
    if (-not ($lines -match '^  written')) { throw "Write failed. Details: $logDir" }
}
finally {
    Stop-OpenOcdServer $server
}
"Written to eNVM; board reset."
