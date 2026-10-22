# Installs the packaged native game files into a SoHCraft Game folder. Saves, co-op saves, the extracted
# oot.o2r and OOTServer's data/config are never replaced. Files that are replaced go to -BackupDirectory first.
function Install-SoHCraftNativeFiles {
    param(
        [Parameter(Mandatory=$true)][string]$PackageRoot,
        [Parameter(Mandatory=$true)][string]$GameDirectory,
        [string]$BackupDirectory = ''
    )
    $bin = Join-Path $PackageRoot 'bin'
    foreach ($required in @('soh.exe', 'soh.o2r', 'assets', 'OOTServer/OOTServer.exe', 'OOTServer/config.json')) {
        if (!(Test-Path -LiteralPath (Join-Path $bin $required))) {
            throw "Package file missing: bin/$required. Extract the entire SoHCraft-Windows.zip before running Setup.cmd."
        }
    }
    $replaced = @('soh.exe', 'soh.o2r', 'assets', 'OOTServer/OOTServer.exe') +
        @(Get-ChildItem -LiteralPath $bin -Filter '*.dll' -File | ForEach-Object { $_.Name })
    if ($BackupDirectory) {
        New-Item -ItemType Directory -Path $BackupDirectory -Force | Out-Null
        foreach ($name in $replaced + @('shipofharkinian.json')) {
            $from = Join-Path $GameDirectory $name
            if (Test-Path -LiteralPath $from) {
                $to = Join-Path $BackupDirectory $name
                New-Item -ItemType Directory -Path (Split-Path -Parent $to) -Force | Out-Null
                Copy-Item -LiteralPath $from -Destination $to -Recurse -Force
            }
        }
    }
    foreach ($name in @('soh.exe', 'soh.o2r') + @(Get-ChildItem -LiteralPath $bin -Filter '*.dll' -File | ForEach-Object { $_.Name })) {
        Copy-Item -LiteralPath (Join-Path $bin $name) -Destination $GameDirectory -Force
    }
    # The extractor configs belong to this exact build.
    $assets = Join-Path $GameDirectory 'assets'
    if (Test-Path -LiteralPath $assets) { Remove-Item -LiteralPath $assets -Recurse -Force }
    Copy-Item -LiteralPath (Join-Path $bin 'assets') -Destination $GameDirectory -Recurse
    # The host's ShipwrightOnline server. Its config and team saves (data/) stay as they are.
    $server = Join-Path $GameDirectory 'OOTServer'
    New-Item -ItemType Directory -Path $server -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $bin 'OOTServer/OOTServer.exe') -Destination $server -Force
    if (!(Test-Path -LiteralPath (Join-Path $server 'config.json'))) {
        Copy-Item -LiteralPath (Join-Path $bin 'OOTServer/config.json') -Destination $server
    }
    Set-SoHCraftOpenGL -GameDirectory $GameDirectory
}

# This build only includes OpenGL; its libultraship numbers backends DX11 1, OpenGL 2 (SoH 9.2.3 used OpenGL 1).
function Set-SoHCraftOpenGL {
    param([Parameter(Mandatory=$true)][string]$GameDirectory)
    $configPath = Join-Path $GameDirectory 'shipofharkinian.json'
    if (Test-Path -LiteralPath $configPath) {
        $gameConfig = Get-Content -Raw -LiteralPath $configPath | ConvertFrom-Json
        if (!$gameConfig.Window) { $gameConfig | Add-Member -NotePropertyName Window -NotePropertyValue ([pscustomobject]@{}) }
        if (!$gameConfig.Window.Backend) { $gameConfig.Window | Add-Member -NotePropertyName Backend -NotePropertyValue ([pscustomobject]@{}) }
        if ($gameConfig.Window.Backend.Id -eq 2 -and $gameConfig.Window.Backend.Name -eq 'OpenGL') { return }
        $gameConfig.Window.Backend | Add-Member -NotePropertyName Id -NotePropertyValue 2 -Force
        $gameConfig.Window.Backend | Add-Member -NotePropertyName Name -NotePropertyValue 'OpenGL' -Force
        $gameConfig | ConvertTo-Json -Depth 50 | Set-Content -LiteralPath $configPath -Encoding UTF8
    } else {
        '{"Window":{"Backend":{"Id":2,"Name":"OpenGL"}}}' | Set-Content -LiteralPath $configPath -Encoding UTF8
    }
}
