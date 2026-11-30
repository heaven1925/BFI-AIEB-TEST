# Karta baglanir ve durumunu dokup islemci saatini olcer (yalnizca okuma).
#   scripts\probe.ps1                -> o an calisan programin durumunu gosterir
#   scripts\probe.ps1 -Reset         -> once karti resetler (eNVM'deki uygulama baslar), sonra yoklar
#   scripts\probe.ps1 -Save dosya    -> ciktiyi ayrica dosyaya yazar
param(
    [switch]$Reset,
    [string]$Save
)
. "$PSScriptRoot\env.ps1"

$tcl = ConvertTo-UnixPath (Join-Path $PSScriptRoot 'openocd\probe.tcl')
$extra = @()
if ($Reset) { $extra += @('-c', '"set DO_RESET 1"') }
$extra += @('-f', "`"$tcl`"")

$lines = Invoke-OpenOcdBatch $extra (Join-Path $SF2.Build '_log') 120
$shown = $lines | Where-Object {
    $_ -notmatch '^(Info : (only one|Listening|No Embedded|clock speed)|Licensed|For bug|\s+http|xPack|do_board|shutdown command|M2S\d+$|\d+$)'
}
$shown
if ($Save) {
    $shown | Set-Content -Path $Save -Encoding utf8
    "(kaydedildi: $Save)"
}
