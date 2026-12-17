param(
    [string]$SourceGame = '',
    [string]$LauncherPath = '',
    [string]$DataDirectory = '',
    [string]$InstanceId = 'SoHCraft',
    [switch]$NonInteractive
)
$ErrorActionPreference = 'Stop'
$packageRoot = Split-Path -Parent $PSScriptRoot
$gameDirectory = Join-Path $packageRoot 'Game'
. (Join-Path $PSScriptRoot 'prism-paths.ps1')

function Read-SetupPath {
    param([string]$Prompt, [string]$Default = '')
    if ($NonInteractive) { return $Default }
    if ($Default) { Write-Host "Suggested: $Default" }
    $answer = Read-Host $Prompt
    if (!$answer.Trim()) { return $Default }
    return [Environment]::ExpandEnvironmentVariables($answer.Trim().Trim('"'))
}

Write-Host 'SoHCraft 0.3.6 - Windows setup'
Write-Host 'Close both games before setup. Open Prism once and sign in with your own Minecraft account.'
Write-Host 'Prism download: https://prismlauncher.org/download/windows/'
foreach ($relative in @('bin/soh.exe', 'SoHCraft-Prism.zip', 'tools/install.ps1', 'tools/configure-prism.ps1')) {
    if (!(Test-Path -LiteralPath (Join-Path $packageRoot $relative) -PathType Leaf)) {
        throw "Package file missing: $relative. Extract the entire SoHCraft-Windows.zip before running Setup.cmd."
    }
}
if ($InstanceId -in '.', '..' -or $InstanceId.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0 -or !$InstanceId) {
    throw 'InstanceId must be a single Prism instance folder name.'
}
if (!$LauncherPath) {
    $detected = Find-SoHCraftPrismLauncher -PackageRoot $packageRoot
    $LauncherPath = Read-SetupPath 'Prism executable (Enter accepts the suggestion; otherwise paste the path to prismlauncher.exe)' $detected
}
if (!$LauncherPath -or !(Test-Path -LiteralPath $LauncherPath -PathType Leaf)) {
    throw 'Prism Launcher was not found. Install/open Prism, then run Setup.cmd again and select prismlauncher.exe. See START-HERE.txt.'
}
$LauncherPath = (Resolve-Path -LiteralPath $LauncherPath).Path
if (!$DataDirectory) {
    $suggestedData = Get-SoHCraftPrismDataDirectory -LauncherPath $LauncherPath
    Write-Host 'Choose the Prism data folder containing prismlauncher.cfg, not its instances subfolder.'
    Write-Host 'For custom data locations, Prism''s Folders > Launcher Root shows the folder.'
    $DataDirectory = Read-SetupPath 'Prism data folder (Enter accepts the suggestion)' $suggestedData
}
if (!$DataDirectory -or !(Test-Path -LiteralPath (Join-Path $DataDirectory 'prismlauncher.cfg') -PathType Leaf)) {
    throw 'Prism data folder is not initialized. Open Prism and finish its first-run setup, then rerun Setup.cmd using the folder containing prismlauncher.cfg.'
}
$DataDirectory = (Resolve-Path -LiteralPath $DataDirectory).Path

# Preflight an existing instance before copying any game files.
$instanceBase = 'instances'
$line = Get-Content -LiteralPath (Join-Path $DataDirectory 'prismlauncher.cfg') | Where-Object { $_ -like 'InstanceDir=*' } | Select-Object -First 1
if ($line) { $instanceBase = $line.Substring('InstanceDir='.Length) }
if (![IO.Path]::IsPathRooted($instanceBase)) { $instanceBase = Join-Path $DataDirectory $instanceBase }
$instancePath = Join-Path $instanceBase $InstanceId
if (Test-Path -LiteralPath $instancePath) {
    $mod = Get-ChildItem -LiteralPath (Join-Path $instancePath 'minecraft/mods') -Filter 'sohcraft-*.jar' -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$mod) { throw "An unrelated Prism instance already exists at $instancePath. Use a different -InstanceId; its files have not been changed." }
}

if (Test-Path -LiteralPath $gameDirectory) {
    # Rerunning setup repairs launcher paths and updates an older SoHCraft Game without importing saves again.
    # Refuse to touch a folder that is not a SoHCraft installation.
    . (Join-Path $PSScriptRoot 'native-files.ps1')
    if (!(Test-Path -LiteralPath (Join-Path $gameDirectory 'soh.exe') -PathType Leaf) -or
        !(Test-Path -LiteralPath (Join-Path $gameDirectory 'sohcraft-launch.json') -PathType Leaf)) {
        throw 'Game already exists and is not a SoHCraft installation. Extract this ZIP into a new folder. Existing files have not been replaced.'
    }
    if (!(Test-Path -LiteralPath (Join-Path $gameDirectory 'oot.o2r') -PathType Leaf) -and
        !(Test-Path -LiteralPath (Join-Path $gameDirectory 'oot.otr') -PathType Leaf)) {
        throw 'Game is missing its extracted Zelda assets. Extract this ZIP into a new folder and run Setup.cmd using your own complete SoH 9.2.3 installation.'
    }
    $packagedExe = Join-Path $packageRoot 'bin/soh.exe'
    if ((Get-SoHCraftFileHash -LiteralPath (Join-Path $gameDirectory 'soh.exe')) -eq (Get-SoHCraftFileHash -LiteralPath $packagedExe)) {
        Write-Host 'Using the existing matching Game installation; repairing its files and Prism configuration.'
        Install-SoHCraftNativeFiles -PackageRoot $packageRoot -GameDirectory $gameDirectory
    } else {
        $backup = Join-Path $gameDirectory ('update-backups/' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
        Write-Host 'Updating the existing SoHCraft Game installation. Saves, co-op saves and your Zelda assets are kept.'
        Write-Host "Replaced game files are backed up in $backup"
        Install-SoHCraftNativeFiles -PackageRoot $packageRoot -GameDirectory $gameDirectory -BackupDirectory $backup
    }
} else {
    if (!$SourceGame) {
        Write-Host 'Use your own SoH 9.2.3 folder containing soh.o2r and oot.o2r (or oot.otr).'
        $SourceGame = Read-SetupPath 'Source SoH 9.2.3 folder'
    }
    if (!$SourceGame) { throw 'A source SoH 9.2.3 folder is required. Your original installation will be preserved.' }
    & (Join-Path $PSScriptRoot 'install.ps1') -SourceGame $SourceGame -Destination $gameDirectory
}
& (Join-Path $PSScriptRoot 'configure-prism.ps1') -LauncherPath $LauncherPath -DataDirectory $DataDirectory -InstanceId $InstanceId -GameDirectory $gameDirectory
Write-Host ''
Write-Host 'Setup complete. Open Play.cmd (or Game\soh.exe) to start both games.'
Write-Host 'On the first launch, let Prism download Minecraft/Fabric and Java 25; finish any Prism prompts yourself.'
Write-Host 'Load a Zelda save, close the SoH menu, and wait for Minecraft terrain. F8 changes control modes.'
Write-Host 'Multiplayer: host uses /sohcraft host (or /sohcraft host mmo); friend uses /join <the e4mc address> in Minecraft chat.'
