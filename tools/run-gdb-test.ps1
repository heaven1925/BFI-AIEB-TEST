# Bir GDB test betigini ST-LINK uzerinden calistirir ve sonuc satirlarini yazdirir.
# Kullanim:  powershell -File tools\run-gdb-test.ps1 tools\gdb\pair_test.gdb
#
# Betikler "monitor reset -> break UartLive_Poll -> continue -> finish -> delete" akisiyla baslar.
# ST-LINK_gdbserver'i --attach ile baslatip GDB "interrupt" KULLANMAYIN: oturumu bozar ve
# sahte SPI hatalari uretir.
param(
    [Parameter(Mandatory = $true)][string]$Script,
    [int]$Port = 0,
    [int]$TimeoutSec = 300
)

if (Get-Process -Name 'ST-LINK_gdbserver' -ErrorAction SilentlyContinue) {
    "UYARI: acik bir ST-LINK_gdbserver var (VS Code debug oturumu?). Once kapatin."
    exit 1
}
if ($Port -eq 0) { $Port = Get-Random -Minimum 61400 -Maximum 61999 }

$root = Split-Path -Parent $PSScriptRoot
$b    = "$env:LOCALAPPDATA\stm32cube\bundles"
$srv  = "$b\stlink-gdbserver\7.14.0+st.2\bin\ST-LINK_gdbserver.exe"
$gdb  = "$b\gnu-gdb-for-stm32\15.3.1+st.1\bin\arm-none-eabi-gdb.exe"
$cp   = "$b\programmer\2.24.0+st.1\bin"
$elf  = ("$root\firmware\aieb_test\build\Debug\aieb_test.elf") -replace '\\', '/'

$tmp = Join-Path $env:TEMP "aieb_gdb_$Port"
New-Item -ItemType Directory -Force $tmp | Out-Null
$run = "$tmp\run.gdb"
(Get-Content $Script -Raw) -replace 'localhost:\d+', "localhost:$Port" | Set-Content $run -Encoding ascii

$s = Start-Process -FilePath $srv -ArgumentList '-p', "$Port", '-d', '-cp', "`"$cp`"", '-k' `
    -RedirectStandardOutput "$tmp\srv.txt" -RedirectStandardError "$tmp\srv_err.txt" -PassThru -WindowStyle Hidden
Start-Sleep 4
$g = Start-Process -FilePath $gdb -ArgumentList '-batch', '-nx', '-x', "`"$run`"", $elf `
    -RedirectStandardOutput "$tmp\out.txt" -RedirectStandardError "$tmp\err.txt" -PassThru -WindowStyle Hidden
if (-not $g.WaitForExit($TimeoutSec * 1000)) { "GDB ZAMAN ASIMI"; Stop-Process -Id $g.Id -Force -Confirm:$false }
Start-Sleep 1
if (-not $s.HasExited) { Stop-Process -Id $s.Id -Force -Confirm:$false }

Get-Content "$tmp\out.txt" | Select-String -Pattern '^(===|  )' | ForEach-Object { $_.Line }
$errs = Get-Content "$tmp\err.txt" | Select-String -Pattern 'rror|nvalid|could not connect'
if ($errs) { "--- GDB hatalari ---"; $errs | ForEach-Object { $_.Line } }
"(ham cikti: $tmp)"
