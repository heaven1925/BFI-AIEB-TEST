# Seri port dinleyici.
#   scripts\serial.ps1                  -> konsol portunu surekli dinler (Ctrl+C ile cikilir)
#   scripts\serial.ps1 -Port COM18
#   scripts\serial.ps1 -Seconds 5       -> 5 saniye dinleyip cikar
#   scripts\serial.ps1 -Scan            -> FlashPro5'in tum portlarini 3'er saniye dinler
#
# -Port verilmezse FlashPro5'in "D" kanali kullanilir (kartta MMUART_1 buraya bagli).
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
        Write-Host "`n--- FlashPro5 kanal $letter = $($fp[$letter]) ---"
        try { Read-Port $fp[$letter] $Baud 3 } catch { Write-Host "  (acilamadi: $($_.Exception.Message))" }
    }
    Write-Host ''
    return
}

if (-not $Port) {
    $Port = $fp['D']
    if (-not $Port) { throw "FlashPro5 portu bulunamadi; -Port COMx verin." }
}
Write-Host "--- $Port @ $Baud (Ctrl+C ile cikis) ---"
Read-Port $Port $Baud $Seconds
