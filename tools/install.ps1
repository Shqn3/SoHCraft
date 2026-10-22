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
if (!(Test-Path -LiteralPath (Join-Path $packageRoot 'bin/soh.exe'))) {
    throw 'The compiled SoHCraft soh.exe is missing from bin/.'
}
if (!(Test-Path -LiteralPath (Join-Path $sourcePath 'soh.o2r'))) {
    throw 'This requires a SoH 9.2.3 installation containing soh.o2r.'
}
$ootName = @('oot.o2r', 'oot.otr') | Where-Object { Test-Path -LiteralPath (Join-Path $sourcePath $_) } | Select-Object -First 1
if (!$ootName) { throw 'Your extracted oot.o2r or oot.otr is missing.' }
New-Item -ItemType Directory -Path $destinationPath | Out-Null
foreach ($name in @('soh.o2r', $ootName, 'gamecontrollerdb.txt', 'shipofharkinian.json')) {
    $from = Join-Path $sourcePath $name
    if (Test-Path -LiteralPath $from) { Copy-Item -LiteralPath $from -Destination $destinationPath }
}
foreach ($name in @('assets', 'Save')) {
    $from = Join-Path $sourcePath $name
    if (Test-Path -LiteralPath $from) { Copy-Item -LiteralPath $from -Destination $destinationPath -Recurse }
}
$configPath = Join-Path $destinationPath 'shipofharkinian.json'
if (Test-Path -LiteralPath $configPath) {
    $gameConfig = Get-Content -Raw -LiteralPath $configPath | ConvertFrom-Json
    if (!$gameConfig.Window) { $gameConfig | Add-Member -NotePropertyName Window -NotePropertyValue ([pscustomobject]@{}) }
    if (!$gameConfig.Window.Backend) { $gameConfig.Window | Add-Member -NotePropertyName Backend -NotePropertyValue ([pscustomobject]@{}) }
    # SoHCraft 0.3.0's libultraship numbers backends DX11 1, OpenGL 2 (9.2.3 used OpenGL 1). Only OpenGL is built.
    $gameConfig.Window.Backend | Add-Member -NotePropertyName Id -NotePropertyValue 2 -Force
    $gameConfig.Window.Backend | Add-Member -NotePropertyName Name -NotePropertyValue 'OpenGL' -Force
    $gameConfig | ConvertTo-Json -Depth 50 | Set-Content -LiteralPath $configPath -Encoding UTF8
} else {
    '{"Window":{"Backend":{"Id":2,"Name":"OpenGL"}}}' | Set-Content -LiteralPath $configPath -Encoding UTF8
}
# Existing asset mods are deliberately left to the user to add to this experimental build.
Get-ChildItem -LiteralPath (Join-Path $packageRoot 'bin') -File | Where-Object { $_.Extension -in '.exe', '.dll' } |
    ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $destinationPath }
Write-Host "Created isolated SoHCraft installation: $destinationPath"
Write-Host 'Run tools/configure-prism.ps1 once, then open this folder''s soh.exe to start both games.'
Write-Host 'Load a save, hide the SoH menu, and press F8 to switch to Minecraft control.'
