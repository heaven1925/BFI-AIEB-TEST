# Common settings. The other scripts load this with ". $PSScriptRoot\env.ps1".
# If SoftConsole is installed elsewhere, set the SC_INSTALL_DIR environment variable.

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
    throw "SoftConsole not found: $($SF2.SC)  (set the SC_INSTALL_DIR environment variable)"
}

# Libero SoC (FPGA design). If installed elsewhere, set the LIBERO_INSTALL_DIR environment variable.
$SF2.LiberoDir = if ($env:LIBERO_INSTALL_DIR) { $env:LIBERO_INSTALL_DIR.TrimEnd('\', '/') } else { 'C:\Microchip\Libero_SoC_2025.2\Libero_SoC' }
$SF2.Libero    = Join-Path $SF2.LiberoDir 'Designer\bin\libero.exe'
$SF2.LiberoPrj = Join-Path $SF2.Root 'libero'
$SF2.FpgaOut   = Join-Path $SF2.Build 'fpga'

# Libero license: if LM_LICENSE_FILE is not set in this session it is taken from the user's
# persistent environment (so it also works when the variable was defined after VS Code / the
# terminal was started).
function Set-LiberoLicenseEnv {
    if ($env:LM_LICENSE_FILE) { return }
    foreach ($scope in 'User', 'Machine') {
        $v = [Environment]::GetEnvironmentVariable('LM_LICENSE_FILE', $scope)
        if ($v) {
            # Drop unexpanded parts such as a self reference ("...;%LM_LICENSE_FILE%")
            $parts = $v -split ';' | Where-Object { $_ -and $_ -notmatch '%' }
            $env:LM_LICENSE_FILE = $parts -join ';'
            return
        }
    }
    throw "LM_LICENSE_FILE is not defined (Libero license server, for example: 1702@server)."
}

# Compiler and make are taken from the SoftConsole installation.
$env:PATH = "$($SF2.GccBin);$($SF2.MakeBin);$env:PATH"
$env:SC_INSTALL_DIR = $SF2.SC

# Common OpenOCD arguments (board definition).
function Get-OpenOcdArgs {
    @('-c', "`"set DEVICE $($SF2.Device)`"", '-f', 'board/microsemi-cortex-m3.cfg')
}

# FlashPro5 (VID 1514, PID 2008) USB serial channels: letter -> COMx. MMUART_1 (console) is on D.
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
    if (-not $p) { throw "FlashPro5 console port (channel D) not found; pass -Port COMx." }
    $p
}

# Converts path separators for GDB / OpenOCD.
function ConvertTo-UnixPath([string]$Path) { $Path -replace '\\', '/' }

function Get-ElfPath([string]$App, [string]$Mem) {
    Join-Path $SF2.Build "$App-$Mem\$App.elf"
}

# Fails if another OpenOCD (for example a VS Code debug session) holds the FlashPro.
function Assert-NoOpenOcd {
    if (Get-Process -Name 'openocd' -ErrorAction SilentlyContinue) {
        throw "An openocd process is running (open debug session?). Close it first."
    }
}

# Starts OpenOCD as a GDB server in the background; returns the process object once it is ready.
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
    throw "OpenOCD could not connect to the board (board connected and powered? Details: $err)"
}

# Waits for OpenOCD to exit; kills it if it does not.
function Stop-OpenOcdServer($Process) {
    if ($null -eq $Process) { return }
    if (-not $Process.WaitForExit(5000)) { Stop-Process -Id $Process.Id -Force -Confirm:$false }
}

# Runs GDB in batch mode; returns its output (stdout + stderr) line by line.
# (Redirected to files because PowerShell 5.1 turns native stderr into errors with "2>&1".)
function Invoke-GdbBatch([string]$Script, [string]$Elf, [string]$LogDir, [int]$TimeoutSec = 600) {
    New-Item -ItemType Directory -Force $LogDir | Out-Null
    $out = Join-Path $LogDir 'gdb.out.txt'
    $err = Join-Path $LogDir 'gdb.err.txt'
    $gdbArgs = @('-batch', '-nx', '-x', "`"$Script`"", "`"$(ConvertTo-UnixPath $Elf)`"")
    $g = Start-Process -FilePath $SF2.Gdb -ArgumentList $gdbArgs `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    if (-not $g.WaitForExit($TimeoutSec * 1000)) {
        Stop-Process -Id $g.Id -Force -Confirm:$false
        throw "GDB timeout ($TimeoutSec s). Details: $LogDir"
    }
    @(Get-Content $out -ErrorAction SilentlyContinue) + @(Get-Content $err -ErrorAction SilentlyContinue)
}

# Runs OpenOCD once (with the given extra arguments); returns its output line by line.
# The extra arguments must end with "shutdown".
function Invoke-OpenOcdBatch([string[]]$ExtraArgs, [string]$LogDir, [int]$TimeoutSec = 600) {
    Assert-NoOpenOcd
    New-Item -ItemType Directory -Force $LogDir | Out-Null
    $out = Join-Path $LogDir 'openocd.out.txt'
    $err = Join-Path $LogDir 'openocd.log'
    $p = Start-Process -FilePath $SF2.OpenOcd -ArgumentList ((Get-OpenOcdArgs) + $ExtraArgs) `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit($TimeoutSec * 1000)) {
        Stop-Process -Id $p.Id -Force -Confirm:$false
        throw "OpenOCD timeout ($TimeoutSec s). Details: $err"
    }
    $lines = @(Get-Content $err -ErrorAction SilentlyContinue)
    if (-not ($lines -match 'tap/device found')) {
        $lines | Select-Object -Last 15 | ForEach-Object { "  $_" } | Write-Host
        throw "OpenOCD could not connect to the board (board connected and powered?)"
    }
    $lines
}
