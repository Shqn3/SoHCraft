# Shared by the command-line installer and the friend setup wizard.
function Get-SoHCraftFileHash {
    param([Parameter(Mandatory=$true)][string]$LiteralPath)
    # Use .NET directly so setup also works in Windows PowerShell launched from
    # hosts whose inherited module paths omit its Get-FileHash script module.
    $stream = [IO.File]::OpenRead([IO.Path]::GetFullPath($LiteralPath))
    $algorithm = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($algorithm.ComputeHash($stream)).Replace('-', '') }
    finally { $algorithm.Dispose(); $stream.Dispose() }
}

function Find-SoHCraftPrismLauncher {
    param([string]$PackageRoot)
    $candidates = @()
    # A running Prism is useful for portable installations. Only its executable
    # path is inspected; account files and game process arguments are not read.
    foreach ($process in (Get-Process -Name prismlauncher -ErrorAction SilentlyContinue)) {
        try { if ($process.Path) { $candidates += $process.Path } } catch { }
    }
    $command = Get-Command prismlauncher.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($command) { $candidates += $command.Source }
    if ($env:LOCALAPPDATA) { $candidates += Join-Path $env:LOCALAPPDATA 'Programs\PrismLauncher\prismlauncher.exe' }
    foreach ($base in @($env:ProgramFiles, ${env:ProgramFiles(x86)})) {
        if ($base) {
            $candidates += Join-Path $base 'PrismLauncher\prismlauncher.exe'
            $candidates += Join-Path $base 'Prism Launcher\prismlauncher.exe'
        }
    }
    if ($PackageRoot) {
        $candidates += Join-Path $PackageRoot 'Prism\prismlauncher.exe'
        $candidates += Join-Path $PackageRoot 'Game\Prism\prismlauncher.exe'
    }
    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    return ''
}

function Get-SoHCraftPrismDataDirectory {
    param([Parameter(Mandatory=$true)][string]$LauncherPath)
    $launcherDirectory = Split-Path -Parent ([IO.Path]::GetFullPath($LauncherPath))
    # Prism's portable root is next to the executable. An explicitly supplied
    # -DataDirectory always overrides this default in the calling script.
    if ((Test-Path -LiteralPath (Join-Path $launcherDirectory 'portable.txt') -PathType Leaf) -or
        (Test-Path -LiteralPath (Join-Path $launcherDirectory 'prismlauncher.cfg') -PathType Leaf)) {
        return $launcherDirectory
    }
    return (Join-Path $env:APPDATA 'PrismLauncher')
}
