param(
    [Parameter(Mandatory=$true)][string]$SourceGame,
    [string]$Destination = (Join-Path (Split-Path -Parent $PSScriptRoot) 'Game')
)
$ErrorActionPreference = 'Stop'
$packageRoot = Split-Path -Parent $PSScriptRoot
$sourcePath = (Resolve-Path -LiteralPath $SourceGame).Path.TrimEnd('\')
$destinationPath = [IO.Path]::GetFullPath($Destination).TrimEnd('\')
if ($sourcePath.Equals($destinationPath, [StringComparison]::OrdinalIgnoreCase) -or
    $destinationPath.StartsWith($sourcePath + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Use a separate destination outside your original game folder.'
}
if (Test-Path -LiteralPath $destinationPath) {
    throw 'The destination already exists. Choose a new empty destination so no saves are overwritten.'
}
. (Join-Path $PSScriptRoot 'native-files.ps1')
$ootName = @('oot.o2r', 'oot.otr') | Where-Object { Test-Path -LiteralPath (Join-Path $sourcePath $_) } | Select-Object -First 1
if (!$ootName) { throw 'Your extracted oot.o2r or oot.otr is missing. Start your own SoH 9.2.3 once so it extracts your ROM.' }
New-Item -ItemType Directory -Path $destinationPath | Out-Null
# Only the player's own extracted game data, controller mappings, settings and saves come from their SoH 9.2.3.
# soh.o2r and the extractor assets belong to this build and come from the package.
foreach ($name in @($ootName, 'gamecontrollerdb.txt', 'shipofharkinian.json')) {
    $from = Join-Path $sourcePath $name
    if (Test-Path -LiteralPath $from) { Copy-Item -LiteralPath $from -Destination $destinationPath }
}
$from = Join-Path $sourcePath 'Save'
if (Test-Path -LiteralPath $from) { Copy-Item -LiteralPath $from -Destination $destinationPath -Recurse }
# Existing asset mods are deliberately left to the user to add to this experimental build.
Install-SoHCraftNativeFiles -PackageRoot $packageRoot -GameDirectory $destinationPath
Write-Host "Created isolated SoHCraft installation: $destinationPath"
Write-Host 'Run tools/configure-prism.ps1 once, then open this folder''s soh.exe to start both games.'
Write-Host 'Load a save, hide the SoH menu, and press F8 to switch to Minecraft control.'
