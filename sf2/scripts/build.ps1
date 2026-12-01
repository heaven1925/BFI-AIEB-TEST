# Builds an application.
#   scripts\build.ps1                       -> blink, eSRAM
#   scripts\build.ps1 -App blink -Mem envm
#   scripts\build.ps1 -Clean                -> deletes the output folder first
# Output: build\<App>-<Mem>\<App>.elf (.hex, .map, .lst)
param(
    [string]$App = 'blink',
    [ValidateSet('esram', 'envm')][string]$Mem = 'esram',
    [switch]$Clean
)
. "$PSScriptRoot\env.ps1"

Push-Location $SF2.Firmware
try {
    $scDir = ConvertTo-UnixPath $SF2.SC
    if ($Clean) {
        & make.exe "APP=$App" "MEM=$Mem" "SC_INSTALL_DIR=$scDir" clean
    }
    & make.exe "APP=$App" "MEM=$Mem" "SC_INSTALL_DIR=$scDir" all
    if ($LASTEXITCODE -ne 0) { throw "Build failed (make exit code $LASTEXITCODE)" }
    "Done: $(Get-ElfPath $App $Mem)"
}
finally {
    Pop-Location
}
