# Serial port listener.
#   scripts\serial.ps1                  -> listens to the console port continuously (Ctrl+C to exit)
#   scripts\serial.ps1 -Port COM18
#   scripts\serial.ps1 -Seconds 5       -> listens for 5 seconds and exits
#   scripts\serial.ps1 -Scan            -> listens to every FlashPro5 port for 3 seconds each
#
# Without -Port the FlashPro5 "D" channel is used (MMUART_1 of the board is connected there).
param(
    [string]$Port,
    [int]$Baud = 115200,
    [int]$Seconds = 0,
    [switch]$Scan
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\env.ps1"   # Get-FlashProPorts

function Read-Port([string]$Name, [int]$Baud, [int]$Seconds) {
    $sp = New-Object System.IO.Ports.SerialPort $Name, $Baud, 'None', 8, 'One'
    $sp.ReadTimeout = 200
    $sp.Open()
    try {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($Seconds -le 0 -or $sw.Elapsed.TotalSeconds -lt $Seconds) {
            $text = $sp.ReadExisting()
            if ($text) { Write-Host -NoNewline $text } else { Start-Sleep -Milliseconds 50 }
        }
    }
    finally {
        $sp.Close()
    }
}

$fp = Get-FlashProPorts
if ($Scan) {
    foreach ($letter in $fp.Keys) {
        Write-Host "`n--- FlashPro5 channel $letter = $($fp[$letter]) ---"
        try { Read-Port $fp[$letter] $Baud 3 } catch { Write-Host "  (could not open: $($_.Exception.Message))" }
    }
    Write-Host ''
    return
}

if (-not $Port) {
    $Port = $fp['D']
    if (-not $Port) { throw "FlashPro5 port not found; pass -Port COMx." }
}
Write-Host "--- $Port @ $Baud (Ctrl+C to exit) ---"
Read-Port $Port $Baud $Seconds
