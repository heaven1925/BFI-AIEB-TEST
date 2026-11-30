# Karti resetler: eSRAM'e yuklenen program gider, eNVM'deki uygulama bastan baslar.
. "$PSScriptRoot\env.ps1"

$null = Invoke-OpenOcdBatch @('-c', 'init', '-c', '"reset run"', '-c', 'shutdown') (Join-Path $SF2.Build '_log') 60
"Kart resetlendi (eNVM'deki uygulama calisiyor)."
