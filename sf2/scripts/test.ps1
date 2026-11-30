# AIEB dogrulama testlerini calistirir (firmware/apps/aieb_test).
#   scripts\test.ps1               -> derler, eSRAM'e yukler, test ciktisini OZET satirina kadar gosterir
#   scripts\test.ps1 -NoBuild
#   scripts\test.ps1 -Port COM19
#
# Konsol portu yuklemeden ONCE acilir (testler acilista calisir, cikti kacmasin).
# Gunluk: build\_log\test-<tarih>.log. Cikis kodu: 0 = tum testler gecti/atlandi, 1 = hata var.
# eNVM'ye dokunmaz. Yukledikten sonra konsoldan tekrar: a=hepsi s=SPI h=HI-3593 r=RS-422
param(
    [switch]$NoBuild,
    [string]$Port,
    [int]$TimeoutSec = 120
)
. "$PSScriptRoot\env.ps1"

if (-not $Port) { $Port = Get-ConsolePort }
$logDir = Join-Path $SF2.Build '_log'
New-Item -ItemType Directory -Force $logDir | Out-Null
$log = Join-Path $logDir ("test-{0}.log" -f (Get-Date -Format 'yyyyMMdd-HHmmss'))

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$sp.ReadBufferSize = 1MB
$sp.Open()
$text = ''
try {
    $runArgs = @{ App = 'aieb_test' }
    if ($NoBuild) { $runArgs.NoBuild = $true }
    & "$PSScriptRoot\run.ps1" @runArgs | Out-Host

    Write-Host "--- $Port (test ciktisi) ---"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $TimeoutSec) {
        $chunk = $sp.ReadExisting()
        if ($chunk) {
            Write-Host -NoNewline $chunk
            $text += $chunk
            if ($text -match '== OZET:[^\r\n]*==') { Start-Sleep -Milliseconds 200; $text += $sp.ReadExisting(); break }
        } else {
            Start-Sleep -Milliseconds 50
        }
    }
}
finally {
    $sp.Close()
    Set-Content -Path $log -Value $text -Encoding utf8
}
Write-Host "`nGunluk: $log"
if ($text -notmatch '== OZET:') { throw "Test ozeti $TimeoutSec s icinde gelmedi (program calisti mi?)." }
if ($text -match '== OZET:[^\r\n]*BASARISIZ') { exit 1 }
exit 0
