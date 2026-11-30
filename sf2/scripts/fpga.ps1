# FPGA (Libero SoC) islemleri. Libero GUI acmadan, Tcl betikleriyle calisir.
#
#   scripts\fpga.ps1 create     Libero projesini sifirdan olusturur (libero\work\sf2_aieb)
#   scripts\fpga.ps1 build      Sentez, yerlesim, zamanlama, bitstream, pin raporu, firmware aktarimi
#                               + pin denetimi (Libero pin raporu <-> libero\pins\aieb_sf2_pins.csv)
#   scripts\fpga.ps1 all        create + build
#   scripts\fpga.ps1 info       Karttaki FPGA tasariminin bilgisini okur (DEVICE_INFO; yazmaz)
#   scripts\fpga.ps1 program    Son derlenen bitstream'i karta yazar (onay sorar; -Force ile sormaz)
#   scripts\fpga.ps1 verify     Karttaki FPGA icerigini projeyle karsilastirir
#   scripts\fpga.ps1 gui        Projeyi Libero arayuzunde acar
#
# Ciktilar: build\fpga\  (son derleme: build\fpga\latest\, gunlukler: build\fpga\_log\)
# Proje tanimi (surum kontrolune girer): libero\scripts\*.tcl, libero\pins\aieb_sf2_pins.csv
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('cores', 'create', 'build', 'all', 'firmware', 'info', 'program', 'verify', 'gui')]
    [string]$Command,
    [switch]$Force
)
. "$PSScriptRoot\env.ps1"

if (-not (Test-Path $SF2.Libero)) {
    throw "Libero bulunamadi: $($SF2.Libero)  (LIBERO_INSTALL_DIR ortam degiskenini ayarlayin)"
}
Set-LiberoLicenseEnv

$tclDir  = Join-Path $SF2.LiberoPrj 'scripts'
$prjFile = Join-Path $SF2.LiberoPrj 'work\sf2_aieb\sf2_aieb.prjx'
$logDir  = Join-Path $SF2.FpgaOut '_log'
New-Item -ItemType Directory -Force $logDir | Out-Null

# Libero'yu toplu (batch) modda calistirir. Gunluk: build\fpga\_log\<Name>.log
function Invoke-Libero([string]$Tcl, [string[]]$TclArgs, [string]$Name, [int]$TimeoutMin = 60) {
    $log = Join-Path $logDir "$Name.log"
    Remove-Item $log -ErrorAction SilentlyContinue
    $argList = @("SCRIPT:$(ConvertTo-UnixPath (Join-Path $tclDir $Tcl))")
    if ($TclArgs) { $argList += "`"SCRIPT_ARGS:$($TclArgs -join ' ')`"" }
    $argList += "LOGFILE:$(ConvertTo-UnixPath $log)"
    Write-Host "Libero: $Tcl $($TclArgs -join ' ')  (gunluk: $log)"
    $t0 = Get-Date
    $p = Start-Process -FilePath $SF2.Libero -ArgumentList $argList -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput (Join-Path $logDir "$Name.out.txt") -RedirectStandardError (Join-Path $logDir "$Name.err.txt")
    if (-not $p.WaitForExit($TimeoutMin * 60000)) {
        Stop-Process -Id $p.Id -Force -Confirm:$false
        throw "Libero zaman asimi ($TimeoutMin dk). Gunluk: $log"
    }
    $src = if (Test-Path $log) { $log } else { Join-Path $logDir "$Name.out.txt" }
    $lines = @(Get-Content $src -ErrorAction SilentlyContinue)
    $lines | Where-Object { $_ -match '^(=== ADIM|HATA|UYARI|Error:|  \S)|License|PROGRAM|IDCODE|USERCODE|Silicon|Design Name|Checksum|Design Version|EXPORT|exit|succeeded|failed' -and $_ -notmatch '^Reading file' } |
        ForEach-Object { "  $_" } | Write-Host
    Write-Host ("  sure: {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds)
    if (-not ($lines -match '^SCRIPT_TAMAM')) { throw "Libero betigi tamamlanmadi: $Tcl. Gunluk: $log" }
    $lines
}

function Assert-Project {
    if (-not (Test-Path $prjFile)) { throw "Libero projesi yok. Once: scripts\fpga.ps1 create" }
}

# FlashPro5 ayni anda tek programda kullanilabilir (OpenOCD / debug oturumu kapali olmali).
function Assert-FlashProFree {
    if (Get-Process -Name 'openocd', 'fpServer' -ErrorAction SilentlyContinue) {
        throw "FlashPro5 kullanimda (openocd/fpServer calisiyor: VS Code debug oturumu acik mi?). Once kapatin."
    }
}

function Invoke-Create { Invoke-Libero 'create_project.tcl' @() 'create' 30 | Out-Null }

function Invoke-Build {
    Assert-Project
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    # Imza: Unix zamani (8 hex). Programlamadan sonra karttan okunup karsilastirilir.
    $sig = '{0:X8}' -f [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
    $out = Join-Path $SF2.FpgaOut $stamp
    Invoke-Libero 'build.tcl' @((ConvertTo-UnixPath $out), $sig) 'build' 90 | Out-Null

    $rpt = Get-ChildItem (Join-Path $out 'reports') -Filter '*_pinrpt_name.rpt' | Select-Object -First 1
    if (-not $rpt) { throw "Pin raporu bulunamadi: $out\reports" }
    $csv = Join-Path $SF2.LiberoPrj 'pins\aieb_sf2_pins.csv'
    Write-Host "Pin denetimi: $($rpt.Name) <-> aieb_sf2_pins.csv"
    & python (Join-Path $SF2.LiberoPrj 'scripts\check_pins.py') --csv $csv --report $rpt.FullName
    if ($LASTEXITCODE -ne 0) { throw "Pin denetimi BASARISIZ (bitstream kullanilmamali)." }

    @{ signature = $sig; built = $stamp; out = $out } | ConvertTo-Json | Set-Content (Join-Path $out 'build_info.json') -Encoding utf8
    $latest = Join-Path $SF2.FpgaOut 'latest'
    if (Test-Path $latest) { Remove-Item $latest -Recurse -Force }
    Copy-Item $out $latest -Recurse
    "Derleme tamam. Imza (USERCODE): $sig   Cikti: $out"
}

switch ($Command) {
    'cores'  { Invoke-Libero 'download_cores.tcl' @() 'cores' 30 | Out-Null }
    'firmware' {
        Assert-Project
        $fw = Join-Path $SF2.FpgaOut 'firmware'
        if (Test-Path $fw) { Remove-Item $fw -Recurse -Force }
        Invoke-Libero 'export_firmware.tcl' @((ConvertTo-UnixPath $fw)) 'firmware' 15 | Out-Null
        "Firmware aktarildi: $fw"
        Get-ChildItem $fw -Recurse -Directory | Where-Object { $_.Parent.Name -eq 'drivers' } | ForEach-Object { "  surucu: $($_.Name)" }
    }
    'create' { Invoke-Create; "Proje olusturuldu: $prjFile" }
    'build'  { Invoke-Build }
    'all'    { Invoke-Create; Invoke-Build }
    'info'   { Assert-Project; Assert-FlashProFree; Invoke-Libero 'program.tcl' @('DEVICE_INFO') 'info' 10 | Out-Null }
    'verify' { Assert-Project; Assert-FlashProFree; Invoke-Libero 'program.tcl' @('VERIFY') 'verify' 20 | Out-Null }
    'program' {
        Assert-Project; Assert-FlashProFree
        $info = Join-Path $SF2.FpgaOut 'latest\build_info.json'
        if (-not (Test-Path $info)) { throw "Derlenmis bitstream yok. Once: scripts\fpga.ps1 build" }
        $bi = Get-Content $info -Raw | ConvertFrom-Json
        if (-not $Force) {
            Write-Host "Karttaki FPGA tasariminin uzerine yazilacak (derleme $($bi.built), imza $($bi.signature))."
            Write-Host "eNVM'ye dokunulmaz; MSS uzerindeki eski eNVM uygulamasi yeni tasarimla acilir."
            $a = Read-Host "Devam? (evet/hayir)"
            if ($a -ne 'evet') { "Vazgecildi."; return }
        }
        Invoke-Libero 'program.tcl' @('PROGRAM') 'program' 30 | Out-Null
        "Programlandi. Dogrulamak icin: scripts\fpga.ps1 info  (USERCODE = $($bi.signature) olmali)"
    }
    'gui' {
        Assert-Project
        Start-Process -FilePath $SF2.Libero -ArgumentList "`"$prjFile`""
        "Libero acildi: $prjFile"
    }
}
