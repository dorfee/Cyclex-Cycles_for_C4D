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
$package = $null
$packageCreated = $false
$logDir = $null
$utf8 = [Text.UTF8Encoding]::new($false)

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


# This is an observed input receipt, not an isolated/hermetic build. Never archive
# .git, local scenes, prefs, runtime binaries, external SDK or dependency sources.
function Get-SourceInputs([string]$Root) {
    $extensions = @('.h', '.hpp', '.hh', '.hxx', '.c', '.cpp', '.cc', '.cxx', '.inc', '.inl', '.cmake', '.txt', '.ps1', '.psm1', '.psd1', '.py', '.bat', '.cmd', '.res', '.str', '.json', '.md', '.def', '.rc', '.xml', '.props', '.targets', '.vcxproj', '.yml', '.yaml')
    $files = @()
    foreach ($relative in @('plugin\source', 'plugin\res', 'plugin\project', 'core', 'shared', 'worker', 'tools', 'licenses')) {
        $directory = Join-Path $Root $relative
        if (!(Test-Path -LiteralPath $directory -PathType Container)) { throw "Missing source directory: $directory" }
        $pending = [Collections.Generic.Stack[string]]::new()
        $pending.Push($directory)
        while ($pending.Count) {
            $current = Get-Item -LiteralPath $pending.Pop() -Force
            if ($current.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source receipt refuses reparse point: $($current.FullName)" }
            foreach ($entry in Get-ChildItem -LiteralPath $current.FullName -Force) {
                if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source receipt refuses reparse point: $($entry.FullName)" }
                if ($entry.PSIsContainer) { $pending.Push($entry.FullName); continue }
                if ($relative -eq 'plugin\res' -or $relative -eq 'licenses' -or $entry.Extension.ToLowerInvariant() -in $extensions) {
                    $files += $entry.FullName
                }
            }
        }
    }
    foreach ($name in @('AGENTS.md', 'CMakeLists.txt', 'README.md', 'CMakeUserPaths.txt', 'CMakePresets.json', 'CMakeUserPresets.json')) {
        $path = Join-Path $Root $name
        if (Test-Path -LiteralPath $path -PathType Leaf) {
            if ((Get-Item -LiteralPath $path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source receipt refuses reparse point: $path" }
            $files += $path
        }
    }
    $files += @(Get-ChildItem -LiteralPath $Root -File -Filter '*.bat' | ForEach-Object {
        if ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source receipt refuses reparse point: $($_.FullName)" }
        $_.FullName
    })
    return $files | Sort-Object -Unique
}
function Save-SourceReceipt([string]$Root, [string]$Destination) {
    Add-Type -AssemblyName System.IO.Compression
    $stream = [IO.File]::Open((Join-Path $Destination 'source.zip'), [IO.FileMode]::CreateNew)
    $archive = $null
    $sha = [Security.Cryptography.SHA256]::Create()
    $records = @()
    try {
        $archive = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create, $true)
        foreach ($path in Get-SourceInputs $Root) {
            $relative = $path.Substring($Root.Length + 1).Replace('\', '/')
            $bytes = [IO.File]::ReadAllBytes($path)
            $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-', '').ToLowerInvariant()
            $entry = $archive.CreateEntry($relative, [IO.Compression.CompressionLevel]::Optimal)
            $output = $entry.Open()
            try { $output.Write($bytes, 0, $bytes.Length) } finally { $output.Dispose() }
            $records += [ordered]@{ file = $relative; bytes = $bytes.Length; sha256 = $hash }
        }
    } finally {
        if ($archive) { $archive.Dispose() }
        $stream.Dispose(); $sha.Dispose()
    }
    [IO.File]::WriteAllText((Join-Path $Destination 'source-manifest.json'), (ConvertTo-Json -InputObject @($records) -Depth 4), $utf8)
    return $records
}
function Assert-InputsUnchanged([string]$Root, [object[]]$Before) {
    $remaining = @{}
    foreach ($record in $Before) { $remaining[$record.file] = $record.sha256 }
    foreach ($path in Get-SourceInputs $Root) {
        $relative = $path.Substring($Root.Length + 1).Replace('\', '/')
        if (!$remaining.ContainsKey($relative) -or $remaining[$relative] -ne (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()) {
            throw "Source input changed during build: $relative. Package is incomplete; retry explicitly with stable inputs."
        }
        $remaining.Remove($relative)
    }
    if ($remaining.Count) { throw "Source inputs were removed during build: $($remaining.Keys -join ', '). Package is incomplete." }
}
function Write-Receipt([string]$Path, [string]$Json) {
    # Publish a complete receipt in one filesystem replacement, retaining the
    # previous latest.json on failure. No recursive delete/move or shell dispatch.
    $temporary = $Path + '.' + [Guid]::NewGuid().ToString('N') + '.tmp'
    $previous = $Path + '.' + [Guid]::NewGuid().ToString('N') + '.previous'
    try {
        [IO.File]::WriteAllText($temporary, $Json, $utf8)
        if (Test-Path -LiteralPath $Path -PathType Leaf) { [IO.File]::Replace($temporary, $Path, $previous) }
        else { [IO.File]::Move($temporary, $Path) }
    } finally {
        foreach ($owned in @($temporary, $previous)) {
            try { if (Test-Path -LiteralPath $owned -PathType Leaf) { [IO.File]::Delete($owned) } }
            catch { Write-Warning "Receipt side file retained: $owned" }
        }
    }
}
function Read-GitHead([string]$Root) {
    $head = & $git -c "safe.directory=$($Root.Replace('\', '/'))" -C $Root rev-parse HEAD
    if ($LASTEXITCODE -ne 0 -or @($head).Count -ne 1 -or $head -notmatch '^[0-9a-f]{40}$') { throw "Cannot read Git HEAD: $Root" }
    return [string]$head
}
function Assert-CyclesPin([string]$Root, [string]$Expected) {
    $head = Read-GitHead $Root
    if ($head -ne $Expected) { throw "Configured Cycles checkout does not match pinned SHA: $head != $Expected" }
    & $git -c "safe.directory=$($Root.Replace('\', '/'))" -C $Root diff --quiet --ignore-submodules=all HEAD --
    if ($LASTEXITCODE -ne 0) { throw "Configured Cycles tracked core sources are modified/unreadable: $Root" }
    return $head
}

try {
    if ([string]::IsNullOrWhiteSpace($Repo)) {
        $scriptDirectory = Split-Path -Parent $MyInvocation.MyCommand.Path
        $Repo = Split-Path -Parent $scriptDirectory
    }
    $Repo = (Resolve-Path -LiteralPath $Repo).Path.TrimEnd('\', '/')
    $git = (Get-Command git.exe -ErrorAction Stop).Source
    $repoHead = Read-GitHead $Repo
    $identityFile = Join-Path $Repo 'shared\build_identity.h'
    Require-File $identityFile
    $identityText = [IO.File]::ReadAllText($identityFile)
    $pin = [regex]::Match($identityText, '(?m)^#define CINECYCLES_CYCLES_SHA "([0-9a-f]{40})"')
    $workerIdentity = [regex]::Match($identityText, '(?m)^#define CINECYCLES_WORKER_BUILD_ID "([^"]+)"')
    if (!$pin.Success -or !$workerIdentity.Success -or [regex]::Matches($identityText, '(?m)^#define CINECYCLES_WORKER_BUILD_ID ').Count -ne 1) { throw 'Missing/ambiguous pinned Cycles / worker identity.' }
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
    $configurationFiles = @($cmake)
    $cyclesHead = $null
    $sdk = $null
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
        $configurationFiles += $pathsFile
        Write-Host "SDK source: $sdk"
    }
    if ($buildWorker) {
        Require-File $workerCache
        $cycles = Read-CacheValue $workerCache 'CMAKE_HOME_DIRECTORY'
        Require-File (Join-Path $cycles 'CMakeLists.txt')
        $hook = Read-CacheValue $workerCache 'CMAKE_PROJECT_Cycles_INCLUDE'
        Require-File $hook
        if (!(Same-Path $hook (Join-Path $Repo 'worker\cmake-hook.cmake'))) { throw "Unexpected Cycles worker hook: $hook" }
        $cyclesHead = Assert-CyclesPin $cycles $pin.Groups[1].Value
        # V2 volume grids (VolumeDesc=1) need Cycles with OpenVDB + NanoVDB. An older cache is
        # switched once here, before configuration hashes; this rebuilds Cycles and its kernels.
        $vdbOn = (Read-CacheValue $workerCache 'WITH_CYCLES_OPENVDB') -eq 'ON' -and (Read-CacheValue $workerCache 'WITH_CYCLES_NANOVDB') -eq 'ON'
        if (!$vdbOn -and $CheckOnly) { Write-Host 'Worker cache has OpenVDB/NanoVDB OFF; a real build reconfigures it ON (long Cycles/kernel rebuild).' -ForegroundColor Yellow }
        elseif (!$vdbOn) {
            Write-Host 'Reconfiguring Cycles worker cache with OpenVDB/NanoVDB ON (V2 volumes)...'
            & $cmake -S $cycles -B $workerBuild "-DCMAKE_PROJECT_Cycles_INCLUDE=$hook" -DWITH_CYCLES_OPENVDB=ON -DWITH_CYCLES_NANOVDB=ON | Out-Host
            if ($LASTEXITCODE -ne 0) { throw 'Cycles reconfigure with OpenVDB/NanoVDB failed.' }
        }
        $checkedBuilds += $workerCache
        $configurationFiles += $hook
        Write-Host "Cycles source: $cycles"
    }
    foreach ($cache in $checkedBuilds) {
        if ((Read-CacheValue $cache 'CMAKE_GENERATOR') -ne 'Visual Studio 17 2022') {
            throw "This helper expects the existing Visual Studio 2022 build: $cache"
        }
        $instance = Read-CacheValue $cache 'CMAKE_GENERATOR_INSTANCE'
        $msbuild = Join-Path $instance 'MSBuild\Current\Bin\MSBuild.exe'
        Require-File $msbuild
        $configurationFiles += $msbuild
    }
    $configurationFiles += $checkedBuilds
    $configurationBefore = @($configurationFiles | Sort-Object -Unique | ForEach-Object {
        [ordered]@{ file = $_; sha256 = (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash }
    })
    Write-Host "CMake: $cmake"
    Write-Host "Repository: $Repo"
    if ($CheckOnly) {
        Write-Host 'SETUP OK. Paths/tools and selected Cycles core pin checked. No source snapshot, build or install was run.' -ForegroundColor Green
    } else {
        $lock = [Threading.Mutex]::new($false, 'Local\CinecyclesManualBuild')
        try { $locked = $lock.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
        if (!$locked) { throw 'Another Cyclex manual build is running. Wait for it to finish.' }
        $stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
        $runId = "$stamp-$($Target.ToLowerInvariant())"
        $package = Join-Path $Repo "build\manual\$runId"
        $logDir = Join-Path $Repo "build\logs\manual\$runId"
        New-Item -ItemType Directory -Path $package -ErrorAction Stop | Out-Null
        $packageCreated = $true
        New-Item -ItemType Directory -Path $logDir -ErrorAction Stop | Out-Null
        $pluginId = $null
        $workerId = $null
        $outputs = @()
        if ($buildPlugin) {
            if ([IO.File]::ReadAllText($versionFile) -cne $versionText) { throw 'Plugin identity changed after preflight; refusing to overwrite it.' }
            $pluginId = "local-$stamp"
            Copy-Item -LiteralPath $versionFile -Destination (Join-Path $logDir 'build_version.before.h')
            $replacement = '#define CINECYCLES_BUILD_ID "' + $pluginId + '"'
            [IO.File]::WriteAllText($versionFile, [regex]::Replace($versionText, $versionPattern, $replacement), $utf8)
        }
        if ($buildWorker) {
            if ([IO.File]::ReadAllText($identityFile) -cne $identityText) { throw 'Worker identity changed after preflight; refusing to overwrite it.' }
            $workerId = "local-worker-$stamp"
            Copy-Item -LiteralPath $identityFile -Destination (Join-Path $logDir 'build_identity.before.h')
            $workerReplacement = '#define CINECYCLES_WORKER_BUILD_ID "' + $workerId + '"'
            $workerPattern = '(?m)^#define CINECYCLES_WORKER_BUILD_ID "[^"]+"'
            [IO.File]::WriteAllText($identityFile, [regex]::Replace($identityText, $workerPattern, $workerReplacement), $utf8)
        }
        $sourceBefore = @(Save-SourceReceipt $Repo $package)
        $sourceArchiveHash = (Get-FileHash -LiteralPath (Join-Path $package 'source.zip') -Algorithm SHA256).Hash
        $sourceManifestHash = (Get-FileHash -LiteralPath (Join-Path $package 'source-manifest.json') -Algorithm SHA256).Hash
        foreach ($record in $configurationBefore) {
            # Build ID is generated before the source snapshot; other configurations must remain stable.
            if ($record.sha256 -ne (Get-FileHash -LiteralPath $record.file -Algorithm SHA256).Hash) { throw "Configuration changed before build: $($record.file)" }
        }
        if ($buildPlugin) {
            Invoke-Build $pluginBuild 'plugin' (Join-Path $logDir 'plugin.log')
            $binary = Join-Path $pluginBuild 'bin\Release\plugins\plugin\plugin.xdl64'
            Require-File $binary
            $pluginPackage = Join-Path $package 'plugin\Cyclex'
            New-Item -ItemType Directory -Path $pluginPackage -Force | Out-Null
            Copy-Item -LiteralPath $binary -Destination (Join-Path $pluginPackage 'Cyclex.xdl64')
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
            # The worker now links OpenVDB; ship its runtime next to the executable (MPL-2.0, pinned deps).
            $openvdb = Join-Path $Repo 'build\deps\windows_x64\openvdb\bin\openvdb.dll'
            Require-File $openvdb
            Copy-Item -LiteralPath $openvdb -Destination (Join-Path $workerPackage 'openvdb.dll')
            $outputs += Get-Item -LiteralPath (Join-Path $workerPackage 'openvdb.dll')
        }
        Assert-InputsUnchanged $Repo $sourceBefore
        if ($sourceArchiveHash -ne (Get-FileHash -LiteralPath (Join-Path $package 'source.zip') -Algorithm SHA256).Hash -or
            $sourceManifestHash -ne (Get-FileHash -LiteralPath (Join-Path $package 'source-manifest.json') -Algorithm SHA256).Hash) {
            throw 'Source receipt/archive changed during build; package is incomplete.'
        }
        foreach ($record in $configurationBefore) {
            if ($record.sha256 -ne (Get-FileHash -LiteralPath $record.file -Algorithm SHA256).Hash) { throw "Configuration changed during build: $($record.file)" }
        }
        if ($buildWorker) { [void](Assert-CyclesPin $cycles $pin.Groups[1].Value) }
        if ((Read-GitHead $Repo) -ne $repoHead) { throw 'Repository HEAD changed during build; package is incomplete.' }
        $files = @($outputs | ForEach-Object {
            [ordered]@{ file = $_.FullName.Substring($package.Length + 1); sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash }
        })
        $manifest = [ordered]@{
            complete = $true; target = $Target; configuration = 'Release'; jobs = $Jobs
            created = (Get-Date).ToString('o'); repository = $Repo; plugin_build_id = $pluginId
            plugin_name = 'Cyclex'; plugin_binary = 'Cyclex.xdl64'
            repository_head = $repoHead; source_receipt = 'source-manifest.json'; source_archive = 'source.zip'
            source_archive_sha256 = $sourceArchiveHash; source_manifest_sha256 = $sourceManifestHash
            working_tree_snapshot = $true; observed_source_inputs_unchanged = $true
            isolated_build = $false; external_headers_frozen = $false; symbols_collected = $false
            cycles_expected_sha = $pin.Groups[1].Value; cycles_observed_sha = $cyclesHead
            worker_build_id = $workerId
            sdk_source = $sdk; configuration_inputs = $configurationBefore
            worker_package_kind = $(if ($buildWorker) { 'executable-only; requires separate compatible Cycles runtime' } else { $null })
            package = $package; logs = $logDir; files = $files
            installed = $false; render_tested = $false
        }
        $manifestJson = $manifest | ConvertTo-Json -Depth 6
        Write-Receipt (Join-Path $package 'build-info.json') $manifestJson
        Write-Receipt (Join-Path $Repo 'build\manual\latest.json') $manifestJson
        Write-Host "`nBUILD OK ($Target). Not installed; render tests were not run." -ForegroundColor Green
        Write-Host "RESULT: $package"
        Write-Host "LOGS:   $logDir"
        if ($pluginId) { Write-Host "PREVIEW TITLE: Build $pluginId" }
    }
} catch {
    $failureMessage = $_.Exception.Message
    if ($packageCreated -and (Test-Path -LiteralPath $package -PathType Container)) {
        # A partial package is retained for diagnosis, never advertised as complete/latest.
        $failure = [ordered]@{ complete = $false; target = $Target; error = $failureMessage; package = $package; logs = $logDir; installed = $false; render_tested = $false }
        try { Write-Receipt (Join-Path $package 'build-info.json') ($failure | ConvertTo-Json -Depth 4) } catch {}
    }
    Write-Host "`nFAILED: $failureMessage" -ForegroundColor Red
    Write-Host 'Use only a package with build-info.json and complete=true. Installed files were not replaced.'
    $exitCode = 1
} finally {
    if ($locked) { $lock.ReleaseMutex() }
    if ($lock) { $lock.Dispose() }
}
exit $exitCode
