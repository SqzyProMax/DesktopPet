#requires -Version 5.1
<#
.SYNOPSIS
    一键把桌面宠物部署到本机并创建桌面快捷方式。
.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\deploy.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\deploy.ps1 -NoLaunch
    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\deploy.ps1 -Uninstall
#>
[CmdletBinding()]
param(
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA 'DesktopPet'),
    [string]$ShortcutName = '小女仆桌宠',
    [switch]$NoLaunch,
    [switch]$Uninstall
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$DesktopDir = [Environment]::GetFolderPath('Desktop')
$ShortcutPath = Join-Path $DesktopDir ($ShortcutName + '.lnk')

function Stop-Pet {
    Get-Process -Name 'DesktopPet' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
}

if ($Uninstall) {
    Stop-Pet
    if (Test-Path $ShortcutPath) { Remove-Item $ShortcutPath -Force; Write-Host "已删除桌面快捷方式：$ShortcutPath" }
    if (Test-Path $InstallDir) { Remove-Item $InstallDir -Recurse -Force; Write-Host "已删除安装目录：$InstallDir" }
    Write-Host '卸载完成。' -ForegroundColor Green
    return
}

$exeSrc = Join-Path $ProjectRoot 'DesktopPet.exe'
$assetsSrc = Join-Path $ProjectRoot 'assets'
if (-not (Test-Path $exeSrc)) { throw "未找到 $exeSrc，请先在项目根目录编译出 DesktopPet.exe" }
if (-not (Test-Path $assetsSrc)) { throw "未找到 $assetsSrc" }

Write-Host '1/3 复制程序文件...'
Stop-Pet
New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
Copy-Item $exeSrc $InstallDir -Force
if (Test-Path (Join-Path $InstallDir 'assets')) {
    Remove-Item (Join-Path $InstallDir 'assets') -Recurse -Force
}
Copy-Item $assetsSrc (Join-Path $InstallDir 'assets') -Recurse -Force
foreach ($extra in @('README.md', 'LICENSE')) {
    $p = Join-Path $ProjectRoot $extra
    if (Test-Path $p) { Copy-Item $p $InstallDir -Force }
}
# 独立 .ico（不依赖 exe 图标缓存，换图标后快捷方式能立刻刷新）
$icoSrc = Join-Path $ProjectRoot 'resources\app.ico'
$icoDst = Join-Path $InstallDir 'DesktopPet.ico'
if (Test-Path $icoSrc) { Copy-Item $icoSrc $icoDst -Force }

$exeDst = Join-Path $InstallDir 'DesktopPet.exe'
Write-Host '2/3 创建桌面快捷方式...'
$shell = New-Object -ComObject WScript.Shell
$sc = $shell.CreateShortcut($ShortcutPath)
$sc.TargetPath = $exeDst
$sc.WorkingDirectory = $InstallDir
if (Test-Path $icoDst) { $sc.IconLocation = $icoDst } else { $sc.IconLocation = "$exeDst,0" }
$sc.Description = '蓝发小女仆桌面宠物'
$sc.Save()
Write-Host "    快捷方式已创建：$ShortcutPath"

Write-Host '3/3 完成'
Write-Host "    程序目录：$InstallDir" -ForegroundColor Green
if (-not $NoLaunch) {
    Start-Process -FilePath $exeDst -WorkingDirectory $InstallDir
    Write-Host '    已启动桌面宠物' -ForegroundColor Green
} else {
    Write-Host '    已跳过启动（-NoLaunch），双击桌面的「小女仆桌宠」即可运行。'
}
