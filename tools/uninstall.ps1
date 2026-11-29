[CmdletBinding()]
param(
    [string]$GamePath = '',
    [switch]$Force
)

# SnowRunner MiniMap uninstaller. Removes only files recorded by install.ps1,
# restores any backups and keeps unrelated mods intact.
$ErrorActionPreference = 'Stop'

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
    if (${env:ProgramFiles(x86)}) {
        [void]$candidates.Add((Join-Path ${env:ProgramFiles(x86)} 'Steam\steamapps\common\SnowRunner'))
        [void]$candidates.Add((Join-Path ${env:ProgramFiles(x86)} 'Epic Games\SnowRunner'))
    }
    if ($env:ProgramFiles) {
        [void]$candidates.Add((Join-Path $env:ProgramFiles 'Steam\steamapps\common\SnowRunner'))
        [void]$candidates.Add((Join-Path $env:ProgramFiles 'Epic Games\SnowRunner'))
    }

    foreach ($candidate in $candidates) {
        if (-not $candidate -or -not (Test-Path -LiteralPath $candidate)) { continue }
        if (Test-Path -LiteralPath (Join-Path $candidate 'SnowRunner.exe')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'Sources\Bin\SnowRunner.exe')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'en_us\Sources\Bin\SnowRunner.exe')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'preload\paks\client')) { return $candidate }
        if (Test-Path -LiteralPath (Join-Path $candidate 'en_us\preload\paks\client')) { return $candidate }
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

if (-not (Test-Path -LiteralPath $statePath)) {
    if (-not $GamePath -or -not $Force) {
        throw 'No install record found. Run uninstall.ps1 -GamePath "C:\Path\To\SnowRunner" -Force to remove the known files, or delete them manually (see INSTALL.md).'
    }

    $root = Find-GameRoot -Explicit $GamePath
    $bin = if ($root) { Get-BinDir -Root $root } else { $null }
    if (-not $bin) { throw "SnowRunner.exe not found under '$GamePath'." }

    $known = @(
        'MiniMapLauncher.exe',
        'SnowLoader.asi',
        'SnowLoader\imgui.dll',
        'SnowLoader\DejaVuSans.ttf',
        'SnowLoader\offsets.cache'
    )
    foreach ($relative in $known) {
        $target = Join-Path $bin $relative
        if (Test-Path -LiteralPath $target) {
            Remove-Item -LiteralPath $target -Force
            Write-Step "Removed $relative"
        }
    }
    $mapDir = Join-Path $bin 'SnowLoader\maps'
    if (Test-Path -LiteralPath $mapDir) {
        Get-ChildItem -LiteralPath $mapDir -Filter '*.jpg' -File | ForEach-Object {
            Remove-Item -LiteralPath $_.FullName -Force
        }
        Write-Step 'Removed map images'
    }
    Write-Step 'Done. No backups existed for this fallback cleanup.'
    return
}

$state = Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json
$binDir = $state.BinDir
if ($GamePath) {
    $root = Find-GameRoot -Explicit $GamePath
    $detected = if ($root) { Get-BinDir -Root $root } else { $null }
    if ($detected) { $binDir = $detected }
}
if (-not (Test-Path -LiteralPath $binDir)) {
    throw "Recorded game folder no longer exists: $binDir. Use -GamePath to point at the current installation."
}

$removed = 0
foreach ($entry in $state.Installed) {
    $target = Join-Path $binDir $entry.Relative
    if (-not (Test-Path -LiteralPath $target)) { continue }

    if (-not $Force) {
        $hash = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
        if ($hash -ne $entry.Hash) {
            Write-Warning "File changed since install, left untouched: $target"
            continue
        }
    }

    Remove-Item -LiteralPath $target -Force
    ++$removed
    Write-Step "Removed $($entry.Relative)"
}

$restored = 0
foreach ($backup in $state.Backups) {
    if (-not (Test-Path -LiteralPath $backup.Backup)) { continue }
    $parent = Split-Path -Parent $backup.Target
    if (-not (Test-Path -LiteralPath $parent)) {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }
    Copy-Item -LiteralPath $backup.Backup -Destination $backup.Target -Force
    ++$restored
    Write-Step "Restored $($backup.Target)"
}

$cache = Join-Path $binDir 'SnowLoader\offsets.cache'
if (Test-Path -LiteralPath $cache) {
    Remove-Item -LiteralPath $cache -Force -ErrorAction SilentlyContinue
    Write-Step 'Removed offsets.cache'
}

foreach ($relative in @('SnowLoader\scripts', 'SnowLoader')) {
    $dir = Join-Path $binDir $relative
    if ((Test-Path -LiteralPath $dir) -and -not (Get-ChildItem -LiteralPath $dir -Force | Select-Object -First 1)) {
        Remove-Item -LiteralPath $dir -Force -ErrorAction SilentlyContinue
    }
}

Remove-Item -LiteralPath $statePath -Force -ErrorAction SilentlyContinue
if (Test-Path -LiteralPath $backupDir) {
    Remove-Item -LiteralPath $backupDir -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Step "Done. Removed $removed file(s), restored $restored backup(s)."
Write-Step 'Restart SnowRunner to unload the ASI loader.'
