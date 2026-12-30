<#
Fase 1: verifikasi dan ekstrak disc Kamen Rider Super Climax Heroes (SKHJAF) di Windows.

    powershell -ExecutionPolicy Bypass -File tools\extract-disc.ps1 `
        -Iso "C:\path\Kamen Rider Super Climax Heroes.iso" -Out output\switch\super-climax-heroes-nx

Mengunduh Dolphin portable (rilis 2609) ke output\dolphin bila belum ada, lalu:
  1. DolphinTool header  -> pastikan Game ID SKHJAF
  2. DolphinTool verify  -> cek hash tree partisi (catat CRC32/SHA-1)
  3. DolphinTool extract -g -> <Out>\disc (sys\main.dol, files\...)
Ruang kosong yang dibutuhkan: sekitar 1,1 GB untuk folder disc.
#>
param(
    [Parameter(Mandatory = $true)][string]$Iso,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Name = 'disc',
    [string]$Work = (Join-Path $PSScriptRoot '..\output'),
    [switch]$SkipVerify
)
$ErrorActionPreference = 'Stop'
# A relative -Out (output) is taken from the current PowerShell location.
$Out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)

$dolphinVersion = '2609'
$tool = Join-Path $Work 'dolphin\Dolphin-x64\DolphinTool.exe'
New-Item -ItemType Directory -Force $Out, $Work | Out-Null

if (-not (Test-Path $tool)) {
    $archive = Join-Path $Work "dolphin-$dolphinVersion-x64.7z"
    Write-Host "== unduh Dolphin $dolphinVersion"
    Invoke-WebRequest -Uri "https://dl.dolphin-emu.org/releases/$dolphinVersion/dolphin-$dolphinVersion-x64.7z" -OutFile $archive
    $sevenZip = (Get-Command 7z -ErrorAction SilentlyContinue).Source
    if (-not $sevenZip) { $sevenZip = 'C:\Program Files\7-Zip\7z.exe' }
    if (-not (Test-Path $sevenZip)) { throw '7-Zip tidak ditemukan: pasang 7-Zip lalu ulangi' }
    & $sevenZip x -y "-o$(Join-Path $Work 'dolphin')" $archive | Out-Null
}

Write-Host '== header'
$header = & $tool header -i $Iso
$header | ForEach-Object { Write-Host "   $_" }
if (-not ($header -match 'Game ID: SKHJAF')) { throw 'Ini bukan Kamen Rider Super Climax Heroes (SKHJAF)' }

if (-not $SkipVerify) {
    Write-Host '== verify (beberapa menit)'
    $verify = & $tool verify -u (Join-Path $Work 'dolphin-user') -i $Iso
    $verify | ForEach-Object { Write-Host "   $_" }
    $verify | Set-Content -Encoding utf8 (Join-Path $Work 'verify.txt')
    if (-not ($verify -match 'Problems Found: No')) { throw 'Dolphin menemukan masalah pada dump ini' }
    # Dump yang di-scrub (area kosong berisi nol) punya hash lain tapi tetap utuh.
}

$disc = Join-Path $Out $Name
if (Test-Path (Join-Path $disc 'sys\main.dol')) {
    Write-Host "== disc sudah diekstrak: $disc"
} else {
    Write-Host "== ekstrak partisi game ke $disc"
    & $tool extract -g -q -i $Iso -o $disc
    $data = Join-Path $disc 'DATA'
    if (Test-Path $data) {
        Get-ChildItem -Force $data | Move-Item -Destination $disc
        Remove-Item $data
    }
}

$sha = (Get-FileHash -Algorithm SHA256 (Join-Path $disc 'sys\main.dol')).Hash.ToLower()
Write-Host "   main.dol SHA-256: $sha"
if ($sha -ne '283f6fbafdebaa0c62a1cf00ff87a03185d0457f28e24bce85407e526d28e684') {
    Write-Warning 'main.dol berbeda dari versi yang sudah diuji'
}
Write-Host "Selesai. Di WSL: tools/build.sh"
