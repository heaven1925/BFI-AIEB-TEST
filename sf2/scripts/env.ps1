# Ortak ayarlar. Diger betikler bunu ". $PSScriptRoot\env.ps1" ile yukler.
# SoftConsole baska bir yere kuruluysa SC_INSTALL_DIR ortam degiskenini ayarlayin.

$ErrorActionPreference = 'Stop'

$SF2 = @{}
$SF2.Root     = Split-Path -Parent $PSScriptRoot
$SF2.SC       = if ($env:SC_INSTALL_DIR) { $env:SC_INSTALL_DIR.TrimEnd('\', '/') } else { 'C:\Microchip\SoftConsole-v2021.1' }
$SF2.Device   = 'M2S090'
$SF2.GdbPort  = 3333
$SF2.Firmware = Join-Path $SF2.Root 'firmware'
$SF2.Build    = Join-Path $SF2.Root 'build'
$SF2.GccBin   = Join-Path $SF2.SC 'arm-none-eabi-gcc\bin'
$SF2.MakeBin  = Join-Path $SF2.SC 'build_tools\bin'
$SF2.OpenOcd  = Join-Path $SF2.SC 'openocd\bin\openocd.exe'
$SF2.Gdb      = Join-Path $SF2.GccBin 'arm-none-eabi-gdb.exe'

if (-not (Test-Path $SF2.OpenOcd)) {
    throw "SoftConsole bulunamadi: $($SF2.SC)  (SC_INSTALL_DIR ortam degiskenini ayarlayin)"
}

# Libero SoC (FPGA tasarimi). Baska bir yere kuruluysa LIBERO_INSTALL_DIR ortam degiskenini ayarlayin.
$SF2.LiberoDir = if ($env:LIBERO_INSTALL_DIR) { $env:LIBERO_INSTALL_DIR.TrimEnd('\', '/') } else { 'C:\Microchip\Libero_SoC_2025.2\Libero_SoC' }
$SF2.Libero    = Join-Path $SF2.LiberoDir 'Designer\bin\libero.exe'
$SF2.LiberoPrj = Join-Path $SF2.Root 'libero'
$SF2.FpgaOut   = Join-Path $SF2.Build 'fpga'

# Libero lisansi: LM_LICENSE_FILE bu oturumda yoksa kullanicinin kalici ortam degiskeninden alinir
# (degisken, VS Code / terminal acildiktan sonra tanimlandiysa da calissin diye).
function Set-LiberoLicenseEnv {
    if ($env:LM_LICENSE_FILE) { return }
    foreach ($scope in 'User', 'Machine') {
        $v = [Environment]::GetEnvironmentVariable('LM_LICENSE_FILE', $scope)
        if ($v) {
            # Kendine atif ("...;%LM_LICENSE_FILE%") gibi acilmamis parcalari at
            $parts = $v -split ';' | Where-Object { $_ -and $_ -notmatch '%' }
            $env:LM_LICENSE_FILE = $parts -join ';'
            return
        }
    }
    throw "LM_LICENSE_FILE tanimli degil (Libero lisans sunucusu, ornek: 1702@sunucu)."
}

# Derleyici ve make, SoftConsole kurulumundan kullanilir.
$env:PATH = "$($SF2.GccBin);$($SF2.MakeBin);$env:PATH"
$env:SC_INSTALL_DIR = $SF2.SC

# OpenOCD'ye verilecek ortak argumanlar (kart tanimi).
function Get-OpenOcdArgs {
    @('-c', "`"set DEVICE $($SF2.Device)`"", '-f', 'board/microsemi-cortex-m3.cfg')
}

# FlashPro5 (VID 1514, PID 2008) USB-seri kanallari: harf -> COMx. Kartta MMUART_1 (konsol) D'de.
function Get-FlashProPorts {
    $map = [ordered]@{}
    Get-PnpDevice -Class Ports -PresentOnly -ErrorAction SilentlyContinue |
        Where-Object { $_.InstanceId -match 'VID_1514\+PID_2008\+\w+([A-D])\\' } |
        ForEach-Object {
            $null = $_.InstanceId -match 'VID_1514\+PID_2008\+\w+([A-D])\\'
            $letter = $Matches[1]
            if ($_.FriendlyName -match '\((COM\d+)\)') { $map[$letter] = $Matches[1] }
        }
    $map
}

function Get-ConsolePort {
    $p = (Get-FlashProPorts)['D']
    if (-not $p) { throw "FlashPro5 konsol portu (D kanali) bulunamadi; -Port COMx verin." }
    $p
}

# Yol ayracini GDB / OpenOCD icin duzeltir.
function ConvertTo-UnixPath([string]$Path) { $Path -replace '\\', '/' }

function Get-ElfPath([string]$App, [string]$Mem) {
    Join-Path $SF2.Build "$App-$Mem\$App.elf"
}

# Baska bir OpenOCD (ornegin VS Code debug oturumu) FlashPro'yu tutuyorsa uyarir.
function Assert-NoOpenOcd {
    if (Get-Process -Name 'openocd' -ErrorAction SilentlyContinue) {
        throw "Calisan bir openocd var (acik debug oturumu?). Once onu kapatin."
    }
}

# OpenOCD'yi GDB sunucusu olarak arka planda baslatir; hazir olunca surec nesnesini dondurur.
function Start-OpenOcdServer([string]$LogDir) {
    Assert-NoOpenOcd
    New-Item -ItemType Directory -Force $LogDir | Out-Null
    $out = Join-Path $LogDir 'openocd.out.txt'
    $err = Join-Path $LogDir 'openocd.log'
    Remove-Item $out, $err -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath $SF2.OpenOcd -ArgumentList (Get-OpenOcdArgs) `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    $deadline = (Get-Date).AddSeconds(30)
    while ((Get-Date) -lt $deadline) {
        if ($p.HasExited) { break }
        if ((Test-Path $err) -and (Select-String -Path $err -Pattern 'Listening on port \d+ for gdb' -Quiet)) {
            return $p
        }
        Start-Sleep -Milliseconds 200
    }
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force -Confirm:$false }
    if (Test-Path $err) { Get-Content $err | Select-Object -Last 15 | ForEach-Object { "  $_" } | Write-Host }
    throw "OpenOCD karta baglanamadi (kart takili mi, guc acik mi? Ayrinti: $err)"
}

# OpenOCD'nin kapanmasini bekler; kapanmadiysa zorla sonlandirir.
function Stop-OpenOcdServer($Process) {
    if ($null -eq $Process) { return }
    if (-not $Process.WaitForExit(5000)) { Stop-Process -Id $Process.Id -Force -Confirm:$false }
}

# GDB'yi toplu (batch) modda calistirir; ciktisini (stdout + stderr) satir satir dondurur.
# (PowerShell 5.1'de yerel programlarin stderr'i "2>&1" ile hataya donustugu icin dosyaya alinir.)
function Invoke-GdbBatch([string]$Script, [string]$Elf, [string]$LogDir, [int]$TimeoutSec = 600) {
    New-Item -ItemType Directory -Force $LogDir | Out-Null
    $out = Join-Path $LogDir 'gdb.out.txt'
    $err = Join-Path $LogDir 'gdb.err.txt'
    $gdbArgs = @('-batch', '-nx', '-x', "`"$Script`"", "`"$(ConvertTo-UnixPath $Elf)`"")
    $g = Start-Process -FilePath $SF2.Gdb -ArgumentList $gdbArgs `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    if (-not $g.WaitForExit($TimeoutSec * 1000)) {
        Stop-Process -Id $g.Id -Force -Confirm:$false
        throw "GDB zaman asimi ($TimeoutSec s). Ayrinti: $LogDir"
    }
    @(Get-Content $out -ErrorAction SilentlyContinue) + @(Get-Content $err -ErrorAction SilentlyContinue)
}

# OpenOCD'yi tek seferlik calistirir (verilen ek argumanlarla); ciktisini satir satir dondurur.
# Ek argumanlar "shutdown" ile bitmelidir.
function Invoke-OpenOcdBatch([string[]]$ExtraArgs, [string]$LogDir, [int]$TimeoutSec = 600) {
    Assert-NoOpenOcd
    New-Item -ItemType Directory -Force $LogDir | Out-Null
    $out = Join-Path $LogDir 'openocd.out.txt'
    $err = Join-Path $LogDir 'openocd.log'
    $p = Start-Process -FilePath $SF2.OpenOcd -ArgumentList ((Get-OpenOcdArgs) + $ExtraArgs) `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit($TimeoutSec * 1000)) {
        Stop-Process -Id $p.Id -Force -Confirm:$false
        throw "OpenOCD zaman asimi ($TimeoutSec s). Ayrinti: $err"
    }
    $lines = @(Get-Content $err -ErrorAction SilentlyContinue)
    if (-not ($lines -match 'tap/device found')) {
        $lines | Select-Object -Last 15 | ForEach-Object { "  $_" } | Write-Host
        throw "OpenOCD karta baglanamadi (kart takili mi, guc acik mi?)"
    }
    $lines
}
