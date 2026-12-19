#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot 'dist\OptixBlur.ofx.bundle\Contents\Win64\OptixBlur.ofx'
$folder = Join-Path $env:CommonProgramFiles 'OFX\Plugins\OptixBlur.ofx.bundle\Contents\Win64'
if (-not (Test-Path -LiteralPath $source)) { throw "Missing $source" }
$dest = Join-Path $folder 'OptixBlur.ofx'
if (Test-Path -LiteralPath $dest) {
    if ((Get-FileHash -LiteralPath $dest).Hash -eq (Get-FileHash -LiteralPath $source).Hash) {
        Write-Output 'Optix Blur is already installed.'
        return
    }
    $backup = Join-Path $env:LOCALAPPDATA 'OptixBlur\Backup'
    New-Item -ItemType Directory -Force -Path $backup | Out-Null
    Copy-Item -LiteralPath $dest -Destination (Join-Path $backup ("OptixBlur-" + (Get-Date -Format yyyyMMdd-HHmmss) + '.ofx'))
}
New-Item -ItemType Directory -Path $folder -Force | Out-Null
Copy-Item -LiteralPath $source -Destination $dest -Force
if ((Get-FileHash -LiteralPath $dest).Hash -ne (Get-FileHash -LiteralPath $source).Hash) { throw 'Copy verification failed' }
Write-Output "Installed $dest"
