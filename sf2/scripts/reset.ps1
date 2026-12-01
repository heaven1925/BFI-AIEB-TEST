# Resets the board: the program loaded into eSRAM is lost, the eNVM application starts again.
. "$PSScriptRoot\env.ps1"

$null = Invoke-OpenOcdBatch @('-c', 'init', '-c', '"reset run"', '-c', 'shutdown') (Join-Path $SF2.Build '_log') 60
"Board reset (the eNVM application is running)."
