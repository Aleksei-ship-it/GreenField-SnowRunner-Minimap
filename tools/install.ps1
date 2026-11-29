[CmdletBinding()]
param(
    [string]$GamePath = '',
    [switch]$NoBackup
)

# SnowRunner MiniMap installer. Copies only its own files into SnowRunner's binary
# folder. Anything it overwrites is backed up outside the game directory.
$ErrorActionPreference = 'Stop'

$payloadRoot = Split-Path -Parent $MyInvocation.MyCommand.Definition
# Allow running the script from tools/ as well as from the payload folder.
if (-not (Test-Path -LiteralPath (Join-Path $payloadRoot 'SnowLoader.asi'))) {
    $parent = Split-Path -Parent $payloadRoot
    if (Test-Path -LiteralPath (Join-Path $parent 'SnowLoader.asi')) {
        $payloadRoot = $parent
    }
}
$stateDir = Join-Path $env:LOCALAPPDATA 'GreenField\SnowRunnerMiniMap'
$statePath = Join-Path $stateDir 'install-state.json'
$backupDir = Join-Path $stateDir 'backup'

function Write-Step([string]$Message) {
    Write-Host "[MiniMap] $Message"
}

function Find-GameRoot([string]$Explicit) {
    $candidates = New-Object 'System.Collections.Generic.List[string]'

    if ($Explicit) { [void]$candidates.Add($Explicit) }
    foreach ($name in @('SNOWRUNNER_PATH', 'SNOWRUNNER_DIR')) {
        $value = [Environment]::GetEnvironmentVariable($name)
        if ($value) { [void]$candidates.Add($value) }
    }

    $pf86 = ${env:ProgramFiles(x86)}
    $pf = $env:ProgramFiles
    if ($pf86) {
        [void]$candidates.Add((Join-Path $pf86 'Steam\steamapps\common\SnowRunner'))
        [void]$candidates.Add((Join-Path $pf86 'Epic Games\SnowRunner'))
    }
    if ($pf) {
        [void]$candidates.Add((Join-Path $pf 'Steam\steamapps\common\SnowRunner'))
        [void]$candidates.Add((Join-Path $pf 'Epic Games\SnowRunner'))
    }

    if ($pf86) {
        $vdf86 = Join-Path $pf86 'Steam\steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf86) {
            $text = Get-Content -LiteralPath $vdf86 -Raw
            foreach ($m in [regex]::Matches($text, '"path"\s+"([^"]+)"')) {
                [void]$candidates.Add((Join-Path ($m.Groups[1].Value -replace '\\\\', '\') 'steamapps\common\SnowRunner'))
            }
        }
    }
    if ($pf) {
        $vdf = Join-Path $pf 'Steam\steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf) {
            $text = Get-Content -LiteralPath $vdf -Raw
            foreach ($m in [regex]::Matches($text, '"path"\s+"([^"]+)"')) {
                [void]$candidates.Add((Join-Path ($m.Groups[1].Value -replace '\\\\', '\') 'steamapps\common\SnowRunner'))
            }
        }
    }

    $manifests = Join-Path $env:ProgramData 'Epic\EpicGamesLauncher\Data\Manifests'
    if (Test-Path -LiteralPath $manifests) {
        Get-ChildItem -LiteralPath $manifests -Filter '*.item' -File | ForEach-Object {
            try {
                $item = Get-Content -LiteralPath $_.FullName -Raw | ConvertFrom-Json
                if ($item.DisplayName -match 'SnowRunner' -and $item.InstallLocation) {
                    [void]$candidates.Add($item.InstallLocation)
                }
            } catch { }
        }
    }

    foreach ($candidate in $candidates) {
        if (-not $candidate -or -not (Test-Path -LiteralPath $candidate)) { continue }
        if (Test-Path -LiteralPath (Join-Path $candidate 'en_us\preload\paks\client')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'preload\paks\client')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'SnowRunner.exe')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'Sources\Bin\SnowRunner.exe')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'en_us\Sources\Bin\SnowRunner.exe')) { return $candidate }
    }
    return $null
}

function Get-BinDir([string]$Root) {
    foreach ($relative in @('en_us\Sources\Bin', 'Sources\Bin', '')) {
        $candidate = if ($relative) { Join-Path $Root $relative } else { $Root }
        if (Test-Path -LiteralPath (Join-Path $candidate 'SnowRunner.exe')) { return $candidate }
    }
    return $null
}

function Restore-PreviousInstall {
    if (-not (Test-Path -LiteralPath $statePath)) { return }

    Write-Step 'Previous installation found - removing it first.'
    try {
        $old = Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json
        foreach ($entry in $old.Installed) {
            $target = Join-Path $old.BinDir $entry.Relative
            if (Test-Path -LiteralPath $target) {
                Remove-Item -LiteralPath $target -Force -ErrorAction SilentlyContinue
            }
        }
        foreach ($backup in $old.Backups) {
            if (Test-Path -LiteralPath $backup.Backup) {
                $parent = Split-Path -Parent $backup.Target
                if (-not (Test-Path -LiteralPath $parent)) {
                    New-Item -ItemType Directory -Path $parent -Force | Out-Null
                }
                Copy-Item -LiteralPath $backup.Backup -Destination $backup.Target -Force
            }
        }
    } catch {
        Write-Warning "Could not cleanly restore the previous install: $($_.Exception.Message)"
    }

    Remove-Item -LiteralPath $statePath -Force -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $backupDir) {
        Remove-Item -LiteralPath $backupDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}

Restore-PreviousInstall

$gameRoot = Find-GameRoot -Explicit $GamePath
if (-not $gameRoot) {
    throw 'SnowRunner not found. Pass -GamePath with the exact folder that contains SnowRunner.exe (for example D:\Games\SnowRunner). Copy the full path from Explorer.'
}
$binDir = Get-BinDir -Root $gameRoot
if (-not $binDir) {
    throw "SnowRunner.exe not found under '$gameRoot'. Point -GamePath at the game root or its Bin folder."
}

$payload = @(
    @{ Src = 'MiniMapLauncher.exe';         Rel = 'MiniMapLauncher.exe' },
    @{ Src = 'SnowLoader.asi';              Rel = 'SnowLoader.asi' },
    @{ Src = 'SnowLoader\imgui.dll';        Rel = 'SnowLoader\imgui.dll' },
    @{ Src = 'SnowLoader\DejaVuSans.ttf';   Rel = 'SnowLoader\DejaVuSans.ttf' }
)
$mapDir = Join-Path $payloadRoot 'SnowLoader\maps'
if (-not (Test-Path -LiteralPath $mapDir)) {
    throw 'Missing payload folder: SnowLoader\maps. Keep all files from the archive together.'
}
Get-ChildItem -LiteralPath $mapDir -Filter '*.jpg' -File | ForEach-Object {
    $payload += @{
        Src = "SnowLoader\maps\$($_.Name)"
        Rel = "SnowLoader\maps\$($_.Name)"
    }
}

foreach ($entry in $payload) {
    if (-not (Test-Path -LiteralPath (Join-Path $payloadRoot $entry.Src))) {
        throw "Missing payload file: $($entry.Src). Keep all files from the archive together."
    }
}

New-Item -ItemType Directory -Path $stateDir -Force | Out-Null
if (-not $NoBackup) {
    New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
}

# The abandoned Factory Intel mod used DLL proxies. Even with the new launcher
# they would still be loaded by the game and could bring back the black screen.
# Move them into the backup folder instead of asking the user to delete them.
$legacy = @(
    'dxgi.dll',
    'dinput8.dll',
    'global.ini',
    'FactoryIntelLauncher.exe',
    'SnowLoader\scripts\factory_intel.dll'
)
$legacyMoved = @()
foreach ($relative in $legacy) {
    $target = Join-Path $binDir $relative
    if (-not (Test-Path -LiteralPath $target)) { continue }
    if (-not $NoBackup) {
        $backup = Join-Path $backupDir ('legacy__' + ($relative -replace '[\\/]', '__'))
        Copy-Item -LiteralPath $target -Destination $backup -Force
        $legacyMoved += @{ Relative = $relative; Backup = $backup }
    }
    Remove-Item -LiteralPath $target -Force
    Write-Step "Quarantined old mod file $relative"
}

$installed = @()
$backups = @()
foreach ($entry in $payload) {
    $source = Join-Path $payloadRoot $entry.Src
    $target = Join-Path $binDir $entry.Rel
    $parent = Split-Path -Parent $target
    if (-not (Test-Path -LiteralPath $parent)) {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }

    if ((Test-Path -LiteralPath $target) -and -not $NoBackup) {
        $backupName = ($entry.Rel -replace '[\\/]', '__')
        $backup = Join-Path $backupDir $backupName
        Copy-Item -LiteralPath $target -Destination $backup -Force
        $backups += @{ Target = $target; Backup = $backup }
        Write-Step "Backed up existing $($entry.Rel)"
    }

    Copy-Item -LiteralPath $source -Destination $target -Force
    $installed += @{
        Relative = $entry.Rel
        Hash     = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
    }
    Write-Step "Installed $($entry.Rel)"
}

$state = @{
    Version    = '1.0.0'
    GameRoot   = $gameRoot
    BinDir     = $binDir
    Installed  = $installed
    Backups    = $backups
    Legacy     = $legacyMoved
    InstalledAt = (Get-Date).ToString('o')
}
$state | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $statePath -Encoding UTF8

Write-Step "Done. Game folder: $binDir"
Write-Step "Uninstall with uninstall.bat (or uninstall.ps1). State: $statePath"
