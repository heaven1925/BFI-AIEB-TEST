# eNVM'nin tamamini (512 KB) dosyaya yedekler. Yalnizca okur; yaklasik 3 dakika surer.
#   scripts\envm-backup.ps1                  -> backup\envm-<tarih>.bin
#   scripts\envm-backup.ps1 -Out dosya.bin
param(
    [string]$Out
)
. "$PSScriptRoot\env.ps1"

if (-not $Out) {
    $dir = Join-Path $SF2.Root 'backup'
    New-Item -ItemType Directory -Force $dir | Out-Null
    $Out = Join-Path $dir ("envm-{0:yyyy-MM-dd_HHmm}.bin" -f (Get-Date))
}
$file = ConvertTo-UnixPath $Out
"eNVM okunuyor (0x60000000, 512 KB) -> $Out"
$lines = Invoke-OpenOcdBatch @('-c', 'init', '-c', 'halt',
    '-c', "`"dump_image $file 0x60000000 0x80000`"", '-c', 'resume', '-c', 'shutdown') (Join-Path $SF2.Build '_log') 900
$lines | Where-Object { $_ -match '^dumped|rror' }
if (-not (Test-Path $Out) -or (Get-Item $Out).Length -ne 0x80000) { throw "Yedek alinamadi." }
"Tamam."
