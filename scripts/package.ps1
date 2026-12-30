#requires -Version 5.1
<#
.SYNOPSIS
    打一个可上传到 GitHub Releases 的便携版 zip：
    dist/DesktopPet-<version>-win-x64.zip（含 exe、assets、README、LICENSE）
#>
[CmdletBinding()]
param(
    [string]$Version = '1.0.0'
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $ProjectRoot 'DesktopPet.exe'
if (-not (Test-Path $exe)) { throw "未找到 $exe，请先编译。" }

$stage = Join-Path $ProjectRoot ("build\package\DesktopPet-$Version-win-x64")
$dist = Join-Path $ProjectRoot 'dist'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null

Copy-Item $exe $stage -Force
Copy-Item (Join-Path $ProjectRoot 'assets') (Join-Path $stage 'assets') -Recurse -Force
foreach ($f in @('README.md', 'LICENSE')) {
    $p = Join-Path $ProjectRoot $f
    if (Test-Path $p) { Copy-Item $p $stage -Force }
}

New-Item -ItemType Directory -Path $dist -Force | Out-Null
$zip = Join-Path $dist ("DesktopPet-$Version-win-x64.zip")
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -CompressionLevel Optimal
Write-Host "打包完成：$zip" -ForegroundColor Green
Get-Item $zip | Select-Object Name, @{n = 'SizeKB'; e = { [math]::Round($_.Length / 1KB) } }, LastWriteTime
