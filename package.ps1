$ErrorActionPreference = "Stop"

$version    = "1.0.0"
$root       = $PSScriptRoot
$exeSrc     = Join-Path $root "build\KeyGlow.exe"
$licenseSrc = Join-Path $root "LICENSE"
$docsDir    = Join-Path $root "docs"
$relDir     = Join-Path $root "release"
$stage      = Join-Path $relDir "stage"
$zipName    = "KeyGlow_v${version}_Portable.zip"
$zipPath    = Join-Path $relDir $zipName

if (-not (Test-Path $exeSrc)) {
    Write-Host "[HATA] build\KeyGlow.exe bulunamadi. Once build.bat calistirin." -ForegroundColor Red
    exit 1
}

if (-not (Test-Path $licenseSrc)) {
    Write-Host "[HATA] Depo kokunde LICENSE (GPL-3.0) dosyasi bulunamadi." -ForegroundColor Red
    exit 1
}

$requiredDocs = @("BeniOku_TR.txt", "README_EN.txt")
foreach ($doc in $requiredDocs) {
    if (-not (Test-Path (Join-Path $docsDir $doc))) {
        Write-Host "[HATA] Eksik sablon dosyasi: docs\$doc" -ForegroundColor Red
        exit 1
    }
}

$sha256    = (Get-FileHash -Path $exeSrc -Algorithm SHA256).Hash.ToLowerInvariant()
$sizeBytes = (Get-Item $exeSrc).Length
$buildDate = (Get-Date).ToString("yyyy-MM-dd")
$vtUrl     = "https://www.virustotal.com/gui/file/$sha256"

Write-Host "=================================================="
Write-Host "  KeyGlow v$version - Yayin Paketi Olusturucu"
Write-Host "=================================================="
Write-Host "KeyGlow.exe Boyut : $sizeBytes bayt"
Write-Host "KeyGlow.exe SHA256: $sha256"
Write-Host "VirusTotal Linki  : $vtUrl"
Write-Host ""
Write-Host "Not: Once build\KeyGlow.exe dosyasini virustotal.com adresinde taratin."
$vtScore = Read-Host "VirusTotal sonucunu girin (ornek: 3/68) [bos birakirsaniz rapora yonlendirir]"
if ([string]::IsNullOrWhiteSpace($vtScore)) {
    $vtScore = "See report URL below / Asagidaki rapor linkine bakiniz"
}

if (Test-Path $stage) {
    Remove-Item -Path $stage -Recurse -Force
}
New-Item -ItemType Directory -Path $stage -Force | Out-Null

Copy-Item -Path $exeSrc     -Destination (Join-Path $stage "KeyGlow.exe") -Force
Copy-Item -Path $licenseSrc -Destination (Join-Path $stage "LICENSE.txt") -Force

$utf8Bom = New-Object System.Text.UTF8Encoding($true)
$utf8Raw = New-Object System.Text.UTF8Encoding($false)

foreach ($doc in $requiredDocs) {
    $srcFile = Join-Path $docsDir $doc
    $dstFile = Join-Path $stage $doc
    $text = [System.IO.File]::ReadAllText($srcFile, [System.Text.Encoding]::UTF8)
    $text = $text.Replace("{{SHA256}}",     $sha256)
    $text = $text.Replace("{{SIZE_BYTES}}", $sizeBytes.ToString())
    $text = $text.Replace("{{DATE}}",       $buildDate)
    $text = $text.Replace("{{VT_URL}}",     $vtUrl)
    $text = $text.Replace("{{VT_SCORE}}",   $vtScore)
    [System.IO.File]::WriteAllText($dstFile, $text, $utf8Bom)
}

$sumContent = "$sha256  KeyGlow.exe`r`n"
[System.IO.File]::WriteAllText((Join-Path $stage "SHA256SUMS.txt"), $sumContent, $utf8Raw)

if (Test-Path $zipPath) {
    Remove-Item -Path $zipPath -Force
}
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zipPath -CompressionLevel Optimal

$zipSha256 = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$zipSize   = (Get-Item $zipPath).Length

Remove-Item -Path $stage -Recurse -Force

Write-Host ""
Write-Host "[OK] Yayin paketi hazir: release\$zipName ($zipSize bayt)" -ForegroundColor Green
Write-Host "     ZIP SHA-256       : $zipSha256"
Write-Host ""
Write-Host "--- ZIP Icerigi Dogrulamasi ---"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    foreach ($entry in $archive.Entries) {
        Write-Host ("  - {0} ({1} bayt)" -f $entry.FullName, $entry.Length)
    }
} finally {
    $archive.Dispose()
}
Write-Host "-------------------------------"