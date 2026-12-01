# Runs the AIEB verification tests (firmware/apps/aieb_test).
#   scripts\test.ps1               -> builds, loads into eSRAM, shows the output up to the SUMMARY line
#   scripts\test.ps1 -NoBuild
#   scripts\test.ps1 -Port COM19
#
# The console port is opened BEFORE loading (the tests run at start-up; no output is lost).
# Log: build\_log\test-<date>.log. Exit code: 0 = all tests passed/skipped, 1 = failures.
# Does not touch eNVM. Re-run from the console after loading: a=all s=SPI h=HI-3593 r=RS-422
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

    Write-Host "--- $Port (test output) ---"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $TimeoutSec) {
        $chunk = $sp.ReadExisting()
        if ($chunk) {
            Write-Host -NoNewline $chunk
            $text += $chunk
            if ($text -match '== SUMMARY:[^\r\n]*==') { Start-Sleep -Milliseconds 200; $text += $sp.ReadExisting(); break }
        } else {
            Start-Sleep -Milliseconds 50
        }
    }
}
finally {
    $sp.Close()
    Set-Content -Path $log -Value $text -Encoding utf8
}
Write-Host "`nLog: $log"
if ($text -notmatch '== SUMMARY:') { throw "No test summary within $TimeoutSec s (did the program run?)." }
if ($text -match '== SUMMARY:[^\r\n]*FAILED') { exit 1 }
exit 0
