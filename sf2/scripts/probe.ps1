# Connects to the board, dumps its state and measures the CPU clock (read only).
#   scripts\probe.ps1                -> shows the state of the program currently running
#   scripts\probe.ps1 -Reset         -> resets the board first (the eNVM application starts), then probes
#   scripts\probe.ps1 -Save file     -> also writes the output to a file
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
    "(saved: $Save)"
}
