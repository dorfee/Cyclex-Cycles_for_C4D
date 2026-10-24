# SPDX-License-Identifier: GPL-3.0-or-later
# Uses the existing configured SDK/Cycles builds. Never installs or starts Cinema.
[CmdletBinding()]
param(
    [ValidateSet('All', 'Plugin', 'Worker')][string]$Target = 'All',
    [ValidateRange(1, 64)][int]$Jobs = 4,
    [string]$Repo = '',
    [switch]$CheckOnly
)
Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'
$lock = $null
$locked = $false
$exitCode = 0

function Read-CacheValue([string]$Cache, [string]$Name) {
    $pattern = '^' + [regex]::Escape($Name) + ':[^=]+=(.*)$'
    $match = Select-String -LiteralPath $Cache -Pattern $pattern | Select-Object -First 1
    if (!$match) { throw "Missing cache setting $Name in $Cache" }
    return $match.Matches[0].Groups[1].Value
}
function Require-File([string]$Path) {
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Required file not found: $Path" }
}
function Same-Path([string]$A, [string]$B) {
    return [IO.Path]::GetFullPath($A).TrimEnd('\', '/') -ieq [IO.Path]::GetFullPath($B).TrimEnd('\', '/')
}
function Invoke-Build([string]$BuildDirectory, [string]$BuildTarget, [string]$Log) {
    $arguments = @('--build', $BuildDirectory, '--config', 'Release', '--target', $BuildTarget, '--parallel', "$Jobs")
    Write-Host "`nBuilding $BuildTarget (Release, $Jobs jobs). Log: $Log"
    $previousPreference = $ErrorActionPreference
    try {
        # Windows PowerShell 5.1 wraps native stderr as ErrorRecord; preserve it
        # in the log and use the actual compiler exit code as the success signal.
        $ErrorActionPreference = 'Continue'
        & $cmake @arguments 2>&1 | Tee-Object -FilePath $Log | ForEach-Object { Write-Host $_ }
        $nativeExit = $LASTEXITCODE
    } finally { $ErrorActionPreference = $previousPreference }
    if ($nativeExit -ne 0) { throw "Build failed: $BuildTarget (exit $nativeExit). Read $Log" }
}
function Copy-Resources([string]$Source, [string]$Destination) {
    $root = [IO.Path]::GetFullPath($Source).TrimEnd('\')
    foreach ($file in Get-ChildItem -LiteralPath $root -Recurse -File -Force) {
        $relative = $file.FullName.Substring($root.Length).TrimStart('\')
        $targetPath = Join-Path $Destination $relative
        New-Item -ItemType Directory -Path (Split-Path -Parent $targetPath) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $targetPath -ErrorAction Stop
    }
}

try {
    if ([string]::IsNullOrWhiteSpace($Repo)) {
        $scriptDirectory = Split-Path -Parent $MyInvocation.MyCommand.Path
        $Repo = Split-Path -Parent $scriptDirectory
    }
    $Repo = (Resolve-Path -LiteralPath $Repo).Path
    $pluginBuild = Join-Path $Repo 'build\c4d2026'
    $workerBuild = Join-Path $Repo 'build\cycles-optix'
    $pluginCache = Join-Path $pluginBuild 'CMakeCache.txt'
    $workerCache = Join-Path $workerBuild 'CMakeCache.txt'
    $buildPlugin = $Target -in @('All', 'Plugin')
    $buildWorker = $Target -in @('All', 'Worker')
    $cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
    $cmake = if ($cmakeCommand) { $cmakeCommand.Source } else { 'C:\Program Files\CMake\bin\cmake.exe' }
    Require-File $cmake
    $versionFile = Join-Path $Repo 'plugin\source\build_version.h'
    Require-File $versionFile
    $versionText = [IO.File]::ReadAllText($versionFile)
    $versionPattern = '(?m)^#define CINECYCLES_BUILD_ID "[^"]+"'
    if ([regex]::Matches($versionText, $versionPattern).Count -ne 1) { throw 'Expected exactly one CINECYCLES_BUILD_ID definition.' }
    $checkedBuilds = @()
    if ($buildPlugin) {
        Require-File $pluginCache
        $sdk = Read-CacheValue $pluginCache 'CMAKE_HOME_DIRECTORY'
        Require-File (Join-Path $sdk 'CMakeLists.txt')
        $pathsFile = Read-CacheValue $pluginCache 'MAXON_SDK_CUSTOM_PATHS_FILE'
        Require-File $pathsFile
        $moduleLine = 'MODULE ' + ((Join-Path $Repo 'plugin').Replace('\', '/'))
        if (!((Get-Content -LiteralPath $pathsFile) | Where-Object { $_.Trim() -ieq $moduleLine })) {
            throw "SDK module list does not reference this plugin: $pathsFile"
        }
        Require-File (Join-Path $Repo 'plugin\res\c4d_symbols.h')
        $checkedBuilds += $pluginCache
        Write-Host "SDK source: $sdk"
    }
    if ($buildWorker) {
        Require-File $workerCache
        $cycles = Read-CacheValue $workerCache 'CMAKE_HOME_DIRECTORY'
        Require-File (Join-Path $cycles 'CMakeLists.txt')
        $hook = Read-CacheValue $workerCache 'CMAKE_PROJECT_Cycles_INCLUDE'
        Require-File $hook
        if (!(Same-Path $hook (Join-Path $Repo 'worker\cmake-hook.cmake'))) { throw "Unexpected Cycles worker hook: $hook" }
        $checkedBuilds += $workerCache
        Write-Host "Cycles source: $cycles"
    }
    foreach ($cache in $checkedBuilds) {
        if ((Read-CacheValue $cache 'CMAKE_GENERATOR') -ne 'Visual Studio 17 2022') {
            throw "This helper expects the existing Visual Studio 2022 build: $cache"
        }
        $instance = Read-CacheValue $cache 'CMAKE_GENERATOR_INSTANCE'
        Require-File (Join-Path $instance 'MSBuild\Current\Bin\MSBuild.exe')
    }
    Write-Host "CMake: $cmake"
    Write-Host "Repository: $Repo"
    if ($CheckOnly) {
        Write-Host 'SETUP OK. Paths and configured build tools exist. No build or install was run.' -ForegroundColor Green
    } else {
        $lock = [Threading.Mutex]::new($false, 'Local\CinecyclesManualBuild')
        try { $locked = $lock.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
        if (!$locked) { throw 'Another Cinecycles manual build is running. Wait for it to finish.' }
        $stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
        $runId = "$stamp-$($Target.ToLowerInvariant())"
        $package = Join-Path $Repo "build\manual\$runId"
        $logDir = Join-Path $Repo "build\logs\manual\$runId"
        New-Item -ItemType Directory -Path $package, $logDir -ErrorAction Stop | Out-Null
        $utf8 = [Text.UTF8Encoding]::new($false)
        $pluginId = $null
        $outputs = @()
        if ($buildPlugin) {
            $pluginId = "local-$stamp"
            Copy-Item -LiteralPath $versionFile -Destination (Join-Path $logDir 'build_version.before.h')
            $replacement = '#define CINECYCLES_BUILD_ID "' + $pluginId + '"'
            [IO.File]::WriteAllText($versionFile, [regex]::Replace($versionText, $versionPattern, $replacement), $utf8)
            Invoke-Build $pluginBuild 'plugin' (Join-Path $logDir 'plugin.log')
            $binary = Join-Path $pluginBuild 'bin\Release\plugins\plugin\plugin.xdl64'
            Require-File $binary
            $pluginPackage = Join-Path $package 'plugin\Cinecycles'
            New-Item -ItemType Directory -Path $pluginPackage -Force | Out-Null
            Copy-Item -LiteralPath $binary -Destination (Join-Path $pluginPackage 'Cinecycles.xdl64')
            Copy-Resources (Join-Path $Repo 'plugin\res') (Join-Path $pluginPackage 'res')
            $outputs += Get-ChildItem -LiteralPath $pluginPackage -Recurse -File
        }
        if ($buildWorker) {
            Invoke-Build $workerBuild 'cinecycles_worker' (Join-Path $logDir 'worker.log')
            $binary = Join-Path $workerBuild 'cinecycles-worker\Release\cinecycles_worker.exe'
            Require-File $binary
            $workerPackage = Join-Path $package 'worker'
            New-Item -ItemType Directory -Path $workerPackage -Force | Out-Null
            Copy-Item -LiteralPath $binary -Destination (Join-Path $workerPackage 'cinecycles_worker.exe')
            $outputs += Get-Item -LiteralPath (Join-Path $workerPackage 'cinecycles_worker.exe')
        }
        $files = @($outputs | ForEach-Object {
            [ordered]@{ file = $_.FullName.Substring($package.Length + 1); sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash }
        })
        $manifest = [ordered]@{
            complete = $true; target = $Target; configuration = 'Release'; jobs = $Jobs
            created = (Get-Date).ToString('o'); repository = $Repo; plugin_build_id = $pluginId
            package = $package; logs = $logDir; files = $files
            installed = $false; render_tested = $false
        }
        $manifestJson = $manifest | ConvertTo-Json -Depth 6
        [IO.File]::WriteAllText((Join-Path $package 'build-info.json'), $manifestJson, $utf8)
        [IO.File]::WriteAllText((Join-Path $Repo 'build\manual\latest.json'), $manifestJson, $utf8)
        Write-Host "`nBUILD OK ($Target). Not installed; render tests were not run." -ForegroundColor Green
        Write-Host "RESULT: $package"
        Write-Host "LOGS:   $logDir"
        if ($pluginId) { Write-Host "PREVIEW TITLE: Build $pluginId" }
    }
} catch {
    Write-Host "`nFAILED: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host 'Use only a package with build-info.json and complete=true. Installed files were not replaced.'
    $exitCode = 1
} finally {
    if ($locked) { $lock.ReleaseMutex() }
    if ($lock) { $lock.Dispose() }
}
exit $exitCode
