param(
    [string]$LauncherPath = '',
    [string]$DataDirectory = '',
    [string]$InstanceId = 'SoHCraft',
    [string]$GameDirectory = (Join-Path (Split-Path -Parent $PSScriptRoot) 'Game')
)
$ErrorActionPreference = 'Stop'
$packageRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'prism-paths.ps1')
if ($InstanceId -in '.', '..' -or $InstanceId.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0 -or !$InstanceId) {
    throw 'InstanceId must be a single Prism instance folder name.'
}
if (!$LauncherPath) {
    $LauncherPath = Find-SoHCraftPrismLauncher -PackageRoot $packageRoot
}
if (!$LauncherPath -or !(Test-Path -LiteralPath $LauncherPath -PathType Leaf)) {
    throw 'Prism Launcher was not found. Install it from https://prismlauncher.org/download/windows/ and open it once, then run Setup.cmd; or pass -LauncherPath with the path to prismlauncher.exe.'
}
$launcherAbsolute = (Resolve-Path -LiteralPath $LauncherPath).Path
if (!$DataDirectory) { $DataDirectory = Get-SoHCraftPrismDataDirectory -LauncherPath $launcherAbsolute }
$dataAbsolute = [IO.Path]::GetFullPath($DataDirectory)
$gameAbsolute = (Resolve-Path -LiteralPath $GameDirectory).Path
$prismConfig = Join-Path $dataAbsolute 'prismlauncher.cfg'
$instanceBase = 'instances'
if (Test-Path -LiteralPath $prismConfig) {
    $instanceLine = Get-Content -LiteralPath $prismConfig | Where-Object { $_ -like 'InstanceDir=*' } | Select-Object -First 1
    if ($instanceLine) { $instanceBase = $instanceLine.Substring('InstanceDir='.Length) }
}
if (![IO.Path]::IsPathRooted($instanceBase)) { $instanceBase = Join-Path $dataAbsolute $instanceBase }
$instancePath = Join-Path $instanceBase $InstanceId
$instanceConfig = Join-Path $instancePath 'instance.cfg'
$modsPath = Join-Path $instancePath 'minecraft\mods'
if (Test-Path -LiteralPath $instancePath) {
    $existingMod = Get-ChildItem -LiteralPath $modsPath -Filter 'sohcraft-*.jar' -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$existingMod) { throw "An unrelated instance already exists at $instancePath. Choose another -InstanceId." }
} else {
    $zip = Join-Path $packageRoot 'SoHCraft-Prism.zip'
    if (!(Test-Path -LiteralPath $zip)) { throw 'SoHCraft-Prism.zip is missing from the package.' }
    New-Item -ItemType Directory -Path $instancePath -Force | Out-Null
    Expand-Archive -LiteralPath $zip -DestinationPath $instancePath
}
# Update our mod/API and the packaged UI/multiplayer dependencies; keep saves, settings, resource packs and other mods intact.
$ourJar = Get-ChildItem -LiteralPath (Join-Path $packageRoot 'bin') -Filter 'sohcraft-*.jar' -File | Select-Object -First 1
$apiJar = Get-ChildItem -LiteralPath (Join-Path $packageRoot 'bin') -Filter 'fabric-api-*.jar' -File | Select-Object -First 1
$e4mcJar = Get-Item -LiteralPath (Join-Path $packageRoot 'bin/e4mc-fabric-6.2.3-modern.jar')
$viewJars = @((Get-Item -LiteralPath (Join-Path $packageRoot 'bin/modmenu-21.0.0.jar')), (Get-Item -LiteralPath (Join-Path $packageRoot 'bin/placeholder-api-3.2.0+26.3.jar')))
$managedDependencies = @{'e4mc'=$e4mcJar; 'e4mc_minecraft'=$e4mcJar; 'modmenu'=$viewJars[0]; 'placeholder-api'=$viewJars[1]}
if (!$ourJar -or !$apiJar -or !$e4mcJar) { throw 'The packaged SoHCraft or Fabric API JAR is missing.' }
New-Item -ItemType Directory -Path $modsPath -Force | Out-Null
foreach ($old in (Get-ChildItem -LiteralPath $modsPath -Filter 'sohcraft-*.jar' -File)) {
    if ($old.Name -ne $ourJar.Name) {
        $backup = Join-Path $instancePath 'sohcraft-mod-backup'
        New-Item -ItemType Directory -Path $backup -Force | Out-Null
        Move-Item -LiteralPath $old.FullName -Destination (Join-Path $backup ($old.Name + '.' + [DateTime]::UtcNow.Ticks))
    }
}
Copy-Item -LiteralPath $ourJar.FullName -Destination (Join-Path $modsPath $ourJar.Name) -Force
Copy-Item -LiteralPath $apiJar.FullName -Destination (Join-Path $modsPath $apiJar.Name) -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
foreach ($old in (Get-ChildItem -LiteralPath $modsPath -Filter '*.jar' -File)) {
    # Identify the mod inside the JAR, so similarly named add-ons and other mods are preserved.
    $archive = $null
    $desiredJar = $null
    try {
        $archive = [IO.Compression.ZipFile]::OpenRead($old.FullName)
        $entry = $archive.GetEntry('fabric.mod.json')
        if ($entry) {
            $reader = New-Object IO.StreamReader($entry.Open())
            try { $metadata = $reader.ReadToEnd() | ConvertFrom-Json }
            finally { $reader.Dispose() }
            $desiredJar = $managedDependencies[$metadata.id]
        }
    } catch {
        $desiredJar = $null
    } finally {
        if ($archive) { $archive.Dispose() }
    }
    if (!$desiredJar) { continue }
    if ($old.Name -eq $desiredJar.Name -and (Get-SoHCraftFileHash -LiteralPath $old.FullName) -eq (Get-SoHCraftFileHash -LiteralPath $desiredJar.FullName)) { continue }
    $backup = Join-Path $instancePath 'sohcraft-mod-backup'
    New-Item -ItemType Directory -Path $backup -Force | Out-Null
    Move-Item -LiteralPath $old.FullName -Destination (Join-Path $backup ($old.Name + '.' + [DateTime]::UtcNow.Ticks))
}
foreach ($dependency in @($e4mcJar) + $viewJars) { Copy-Item -LiteralPath $dependency.FullName -Destination (Join-Path $modsPath $dependency.Name) -Force }
# Explicit Java path on a new managed instance avoids Prism's first-run Java wizard.
# Existing instances retain their selected Java runtime and arguments.
$cfgText = Get-Content -LiteralPath $instanceConfig -Raw
$originalCfgText = $cfgText
if ($cfgText -notmatch '(?m)^JavaPath=') {
    $javaCommand = Get-Command java.exe -ErrorAction SilentlyContinue
    if ($javaCommand) {
        $probeInfo = New-Object System.Diagnostics.ProcessStartInfo
        $probeInfo.FileName = $javaCommand.Source
        $probeInfo.Arguments = '-version'
        $probeInfo.UseShellExecute = $false
        $probeInfo.CreateNoWindow = $true
        $probeInfo.RedirectStandardError = $true
        $probe = [Diagnostics.Process]::Start($probeInfo)
        $javaVersion = $probe.StandardError.ReadToEnd()
        $probe.WaitForExit()
        $probe.Dispose()
        if ($javaVersion -match 'version "(?<major>\d+)' -and [int]$Matches.major -eq 25) {
            $cfgText += "`nOverrideJavaLocation=true`nJavaPath=$($javaCommand.Source.Replace('\','/'))`n"
        }
    }
}
if ($cfgText -ne $originalCfgText) { $cfgText | Set-Content -LiteralPath $instanceConfig -Encoding UTF8 }
New-Item -ItemType Directory -Path $dataAbsolute -Force | Out-Null
if (!(Test-Path -LiteralPath $prismConfig)) {
    # Seed only first-run language. Prism creates its own defaults and manages accounts.
    "[General]`nLanguage=en_US`n" | Set-Content -LiteralPath $prismConfig -Encoding UTF8
}
# Packaged Windows applications can redirect AppData into a private folder.
# Fabric compares library paths; launching through the redirected alias makes
# its loader and Mixin libraries appear twice. Use the physical configuration
# file's directory, keeping Prism's account and instance data in the same place.
if (-not ('SoHCraft.NativePaths' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;
namespace SoHCraft {
    public static class NativePaths {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        public static extern uint GetFinalPathNameByHandleW(
            SafeFileHandle file, StringBuilder path, uint capacity, uint flags);
    }
}
'@
}
$configStream = [IO.File]::Open($prismConfig, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
try {
    $physicalPath = New-Object Text.StringBuilder 32768
    $pathLength = [SoHCraft.NativePaths]::GetFinalPathNameByHandleW($configStream.SafeFileHandle, $physicalPath, $physicalPath.Capacity, 0)
    if ($pathLength -eq 0 -or $pathLength -ge $physicalPath.Capacity) {
        throw 'Could not resolve the actual Prism data folder.'
    }
    $actualConfig = $physicalPath.ToString()
    if ($actualConfig.StartsWith('\\?\UNC\')) { $actualConfig = '\\' + $actualConfig.Substring(8) }
    elseif ($actualConfig.StartsWith('\\?\')) { $actualConfig = $actualConfig.Substring(4) }
    $dataAbsolute = Split-Path -Parent $actualConfig
} finally {
    $configStream.Dispose()
}
$config = [ordered]@{
    enabled = $true
    launcher = $launcherAbsolute
    dataDirectory = $dataAbsolute
    instance = $InstanceId
    profile = ''
}
$config | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $gameAbsolute 'sohcraft-launch.json') -Encoding UTF8
$gameConfigPath = Join-Path $gameAbsolute 'shipofharkinian.json'
if (Test-Path -LiteralPath $gameConfigPath) {
    $settings = Get-Content -LiteralPath $gameConfigPath -Raw | ConvertFrom-Json
    if (!$settings.CVars) { $settings | Add-Member -NotePropertyName CVars -NotePropertyValue ([pscustomobject]@{}) }
    if (!$settings.CVars.gMods) { $settings.CVars | Add-Member -NotePropertyName gMods -NotePropertyValue ([pscustomobject]@{}) }
    if (!$settings.CVars.gMods.SoHCraft) { $settings.CVars.gMods | Add-Member -NotePropertyName SoHCraft -NotePropertyValue ([pscustomobject]@{}) }
    if ($null -eq $settings.CVars.gMods.SoHCraft.Enabled) {
        $settings.CVars.gMods.SoHCraft | Add-Member -NotePropertyName Enabled -NotePropertyValue 1
        $settings | ConvertTo-Json -Depth 50 | Set-Content -LiteralPath $gameConfigPath -Encoding UTF8
    }
}
Write-Host "Configured automatic launch: $instancePath"
Write-Host "Open $gameAbsolute\soh.exe. Prism uses its selected Minecraft account."
Write-Host 'If no account is saved, sign in once in Prism; no Minecraft password is stored by SoHCraft.'
