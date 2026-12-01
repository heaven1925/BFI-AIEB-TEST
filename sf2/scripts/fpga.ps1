# FPGA (Libero SoC) operations. Runs the Tcl scripts without opening the Libero GUI.
#
#   scripts\fpga.ps1 create     Creates the Libero project from scratch (libero\work\sf2_aieb)
#   scripts\fpga.ps1 build      Synthesis, place and route, timing, bitstream, pin report, firmware
#                               export + pin check (Libero pin report <-> libero\pins\aieb_sf2_pins.csv)
#   scripts\fpga.ps1 all        create + build
#   scripts\fpga.ps1 info       Reads the FPGA design information from the board (DEVICE_INFO; read only)
#   scripts\fpga.ps1 program    Writes the last built bitstream to the board (asks first; -Force skips)
#   scripts\fpga.ps1 verify     Compares the FPGA contents of the board with the project
#   scripts\fpga.ps1 gui        Opens the project in the Libero GUI
#
# Outputs: build\fpga\  (last build: build\fpga\latest\, logs: build\fpga\_log\)
# Project definition (version controlled): libero\scripts\*.tcl, libero\pins\aieb_sf2_pins.csv
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('cores', 'create', 'build', 'all', 'firmware', 'info', 'program', 'verify', 'gui')]
    [string]$Command,
    [switch]$Force
)
. "$PSScriptRoot\env.ps1"

if (-not (Test-Path $SF2.Libero)) {
    throw "Libero not found: $($SF2.Libero)  (set the LIBERO_INSTALL_DIR environment variable)"
}
Set-LiberoLicenseEnv

$tclDir  = Join-Path $SF2.LiberoPrj 'scripts'
$prjFile = Join-Path $SF2.LiberoPrj 'work\sf2_aieb\sf2_aieb.prjx'
$logDir  = Join-Path $SF2.FpgaOut '_log'
New-Item -ItemType Directory -Force $logDir | Out-Null

# Runs Libero in batch mode. Log: build\fpga\_log\<Name>.log
function Invoke-Libero([string]$Tcl, [string[]]$TclArgs, [string]$Name, [int]$TimeoutMin = 60) {
    $log = Join-Path $logDir "$Name.log"
    Remove-Item $log -ErrorAction SilentlyContinue
    $argList = @("SCRIPT:$(ConvertTo-UnixPath (Join-Path $tclDir $Tcl))")
    if ($TclArgs) { $argList += "`"SCRIPT_ARGS:$($TclArgs -join ' ')`"" }
    $argList += "LOGFILE:$(ConvertTo-UnixPath $log)"
    Write-Host "Libero: $Tcl $($TclArgs -join ' ')  (log: $log)"
    $t0 = Get-Date
    $p = Start-Process -FilePath $SF2.Libero -ArgumentList $argList -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput (Join-Path $logDir "$Name.out.txt") -RedirectStandardError (Join-Path $logDir "$Name.err.txt")
    if (-not $p.WaitForExit($TimeoutMin * 60000)) {
        Stop-Process -Id $p.Id -Force -Confirm:$false
        throw "Libero timeout ($TimeoutMin min). Log: $log"
    }
    $src = if (Test-Path $log) { $log } else { Join-Path $logDir "$Name.out.txt" }
    $lines = @(Get-Content $src -ErrorAction SilentlyContinue)
    $lines | Where-Object { $_ -match '^(=== STEP|ERROR|WARNING|Error:|  \S)|License|PROGRAM|IDCODE|USERCODE|Silicon|Design Name|Checksum|Design Version|EXPORT|exit|succeeded|failed' -and $_ -notmatch '^Reading file' } |
        ForEach-Object { "  $_" } | Write-Host
    Write-Host ("  duration: {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds)
    if (-not ($lines -match '^SCRIPT_DONE')) { throw "Libero script did not complete: $Tcl. Log: $log" }
    $lines
}

function Assert-Project {
    if (-not (Test-Path $prjFile)) { throw "No Libero project. Run first: scripts\fpga.ps1 create" }
}

# FlashPro5 can be used by one program at a time (OpenOCD / debug session must be closed).
function Assert-FlashProFree {
    if (Get-Process -Name 'openocd', 'fpServer' -ErrorAction SilentlyContinue) {
        throw "FlashPro5 is in use (openocd/fpServer running: VS Code debug session open?). Close it first."
    }
}

function Invoke-Create { Invoke-Libero 'create_project.tcl' @() 'create' 30 | Out-Null }

function Invoke-Build {
    Assert-Project
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    # Signature: Unix time (8 hex digits). Read back from the board after programming and compared.
    $sig = '{0:X8}' -f [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
    $out = Join-Path $SF2.FpgaOut $stamp
    Invoke-Libero 'build.tcl' @((ConvertTo-UnixPath $out), $sig) 'build' 90 | Out-Null

    $rpt = Get-ChildItem (Join-Path $out 'reports') -Filter '*_pinrpt_name.rpt' | Select-Object -First 1
    if (-not $rpt) { throw "Pin report not found: $out\reports" }
    $csv = Join-Path $SF2.LiberoPrj 'pins\aieb_sf2_pins.csv'
    Write-Host "Pin check: $($rpt.Name) <-> aieb_sf2_pins.csv"
    & python (Join-Path $SF2.LiberoPrj 'scripts\check_pins.py') --csv $csv --report $rpt.FullName
    if ($LASTEXITCODE -ne 0) { throw "Pin check FAILED (do not use this bitstream)." }

    @{ signature = $sig; built = $stamp; out = $out } | ConvertTo-Json | Set-Content (Join-Path $out 'build_info.json') -Encoding utf8
    $latest = Join-Path $SF2.FpgaOut 'latest'
    if (Test-Path $latest) { Remove-Item $latest -Recurse -Force }
    Copy-Item $out $latest -Recurse
    "Build complete. Signature (USERCODE): $sig   Output: $out"
}

switch ($Command) {
    'cores'  { Invoke-Libero 'download_cores.tcl' @() 'cores' 30 | Out-Null }
    'firmware' {
        Assert-Project
        $fw = Join-Path $SF2.FpgaOut 'firmware'
        if (Test-Path $fw) { Remove-Item $fw -Recurse -Force }
        Invoke-Libero 'export_firmware.tcl' @((ConvertTo-UnixPath $fw)) 'firmware' 15 | Out-Null
        "Firmware exported: $fw"
        Get-ChildItem $fw -Recurse -Directory | Where-Object { $_.Parent.Name -eq 'drivers' } | ForEach-Object { "  driver: $($_.Name)" }
    }
    'create' { Invoke-Create; "Project created: $prjFile" }
    'build'  { Invoke-Build }
    'all'    { Invoke-Create; Invoke-Build }
    'info'   { Assert-Project; Assert-FlashProFree; Invoke-Libero 'program.tcl' @('DEVICE_INFO') 'info' 10 | Out-Null }
    'verify' { Assert-Project; Assert-FlashProFree; Invoke-Libero 'program.tcl' @('VERIFY') 'verify' 20 | Out-Null }
    'program' {
        Assert-Project; Assert-FlashProFree
        $info = Join-Path $SF2.FpgaOut 'latest\build_info.json'
        if (-not (Test-Path $info)) { throw "No built bitstream. Run first: scripts\fpga.ps1 build" }
        $bi = Get-Content $info -Raw | ConvertFrom-Json
        if (-not $Force) {
            Write-Host "The FPGA design on the board will be overwritten (build $($bi.built), signature $($bi.signature))."
            Write-Host "eNVM is not touched; the existing eNVM application of the MSS boots with the new design."
            $a = Read-Host "Continue? (yes/no)"
            if ($a -ne 'yes') { "Cancelled."; return }
        }
        Invoke-Libero 'program.tcl' @('PROGRAM') 'program' 30 | Out-Null
        "Programmed. To verify: scripts\fpga.ps1 info  (USERCODE must be $($bi.signature))"
    }
    'gui' {
        Assert-Project
        Start-Process -FilePath $SF2.Libero -ArgumentList "`"$prjFile`""
        "Libero opened: $prjFile"
    }
}
