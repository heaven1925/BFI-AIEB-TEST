# Bu projenin .vscode ayarlarini UST klasore kopyalar.
#   scripts\vscode-sync.ps1
#
# Neden: VS Code'da bu klasor yerine ust klasor (BFI-AIEB-TestWS) aciksa, VS Code yalnizca
# ust klasordeki .vscode'u okur; buradaki gorevler (Ctrl+Shift+B, Run Task) ve F5 gorunmez.
# Bu betik tasks.json, launch.json ve c_cpp_properties.json dosyalarini, yollari
# "${workspaceFolder}/<bu klasor>" olacak sekilde ust klasorun .vscode'una uretir.
#
# Kaynak her zaman bu projedeki .vscode'dur: degisikligi burada yapip betigi yeniden calistirin.
# settings.json uretilmez; yalnizca eksikse "sf2.app" satiri eklenir (ust klasorde uygulama
# secimi oradaki settings.json'dan yapilir).
#
# Ust klasorde bu betigin uretmedigi bir dosya varsa uzerine yazmaz; yazmak icin -Force.
param(
    [switch]$Force
)
$ErrorActionPreference = 'Stop'

$project = Split-Path -Parent $PSScriptRoot
$name    = Split-Path -Leaf $project
$srcDir  = Join-Path $project '.vscode'
$dstDir  = Join-Path (Split-Path -Parent $project) '.vscode'
$marker  = '// URETILDI'
$utf8    = New-Object System.Text.UTF8Encoding($false)

New-Item -ItemType Directory -Force $dstDir | Out-Null

foreach ($file in 'tasks.json', 'launch.json', 'c_cpp_properties.json') {
    $dst = Join-Path $dstDir $file
    if ((Test-Path $dst) -and -not $Force) {
        $first = Get-Content $dst -TotalCount 1
        if ($first -notlike "$marker*") {
            throw "$dst bu betikle uretilmemis; uzerine yazilmadi. Yine de yazmak icin -Force."
        }
    }
    $text = [IO.File]::ReadAllText((Join-Path $srcDir $file))
    $text = $text.Replace('${workspaceFolder}', "`${workspaceFolder}/$name")
    $head = "$marker - elle duzenlemeyin. Kaynak: $name/.vscode/$file ; yenilemek icin: $name\scripts\vscode-sync.ps1`n"
    [IO.File]::WriteAllText($dst, $head + $text, $utf8)
    "yazildi : $dst"
}

# settings.json: yalnizca "sf2.app" eksikse eklenir; var olan deger ve diger ayarlar korunur.
$srcSettings = [IO.File]::ReadAllText((Join-Path $srcDir 'settings.json'))
if ($srcSettings -notmatch '"sf2\.app"\s*:\s*"([^"]+)"') { throw "$srcDir\settings.json icinde sf2.app yok" }
$app  = $Matches[1]
$line = "    // SF2: derlenecek / yuklenecek / debug edilecek uygulama ($name/firmware/apps altindaki klasor adi).`n" +
        "    `"sf2.app`": `"$app`""
$dst = Join-Path $dstDir 'settings.json'
if (-not (Test-Path $dst)) {
    [IO.File]::WriteAllText($dst, "{`n$line`n}`n", $utf8)
    "yazildi : $dst  (sf2.app = $app)"
}
else {
    $text = [IO.File]::ReadAllText($dst)
    if ($text -match '"sf2\.app"\s*:\s*"([^"]+)"') {
        "korundu : $dst  (sf2.app = $($Matches[1]))"
    }
    else {
        $open = $text.IndexOf('{')
        if ($open -lt 0) { throw "$dst gecerli bir JSON nesnesi degil" }
        $rest  = $text.Substring($open + 1)
        $comma = if ($rest -match '"') { ',' } else { '' }
        [IO.File]::WriteAllText($dst, $text.Substring(0, $open + 1) + "`n$line$comma" + $rest, $utf8)
        "eklendi : $dst  (sf2.app = $app)"
    }
}
