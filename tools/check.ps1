param(
    [ValidateSet('plugin', 'shared', 'all')][string]$Target = 'all',
    [ValidateSet('unit', 'host', 'all')][string]$Suite = 'unit',
    [string]$C4DSdkDir = $env:C4D_SDK_DIR,
    [string]$C4DHome = $env:C4D_HOME,
    [string]$PluginPath,
    [string[]]$Scene = @(),
    [string]$Commandline,
    [string[]]$ExcludeModule = @(),
    [int]$Timeout = 120,
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$logs = Join-Path $repo 'build\logs'
New-Item -ItemType Directory -Path $logs -Force | Out-Null

function Invoke-HeadlessChecks {
    $hostArguments = @('--suite', 'all', '--timeout', "$Timeout")
    if ($C4DHome) { $hostArguments += @('--c4d-home', $C4DHome) }
    $modulePath = $PluginPath
    if (!$modulePath) { $modulePath = Join-Path $repo 'build\c4d2026\bin\Release\plugins\plugin' }
    $hostArguments += @('--plugin-path', $modulePath)
    if ($Commandline) { $hostArguments += @('--commandline', $Commandline) }
    foreach ($file in $Scene) { $hostArguments += @('--scene', $file) }
    foreach ($module in $ExcludeModule) { $hostArguments += @('--exclude-module', $module) }
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'run_tests.ps1') @hostArguments
    if ($LASTEXITCODE -ne 0) { throw "Headless host checks failed (exit $LASTEXITCODE). See build/logs/headless." }
}

function Invoke-Logged([string]$Name, [string[]]$Arguments) {
    $log = Join-Path $logs ($Name + '.log')
    & $cmake @Arguments *> $log
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        Get-Content -LiteralPath $log -Tail 24
        throw "$Name failed (exit $code). Full log: $log"
    }
    $warnings = @(Select-String -LiteralPath $log -Pattern 'warning(?:\s+[A-Z]+[0-9]+|\s*:)' | Select-Object -ExpandProperty Line -Unique)
    $warnings | Select-Object -First 6 | Write-Output
    Write-Output "$Name OK (exit $code). Log: $log"
}

try {
    if ($Suite -eq 'host') {
        Invoke-HeadlessChecks
        exit 0
    }
    $cmake = (Get-Command cmake -ErrorAction Stop).Source
    if ($Target -in @('plugin', 'all')) {
        # A DLL can load while its settings description fails at runtime.
        # Include even empty global resource files in every installed package.
        foreach ($resource in @('c4d_symbols.h', 'strings_en-US/c4d_strings.str',
            'description/vpcinecycles.h', 'description/vpcinecycles.res',
            'strings_en-US/description/vpcinecycles.str', 'description/cc_tag_ids.h', 'description/cc_future_ids.h',
            'description/tcccamera.h', 'description/tcccamera.res', 'strings_en-US/description/tcccamera.str',
            'description/tcclight.h', 'description/tcclight.res', 'strings_en-US/description/tcclight.str',
            'description/tccobject.h', 'description/tccobject.res', 'strings_en-US/description/tccobject.str', 'nodes/org.cinecycles.nodes.module.db.json',
            'nodes/org.cinecycles.nodes.module.db.en-US.json', 'nodes/org.cinecycles.nodes.module.db.ru-RU.json')) {
            if (!(Test-Path -LiteralPath (Join-Path $repo "plugin/res/$resource") -PathType Leaf)) {
                throw "Missing required plugin resource: $resource"
            }
        }
        $build = Join-Path $repo 'build\c4d2026'
        if (!$C4DSdkDir) {
            $cache = Join-Path $build 'CMakeCache.txt'
            if (Test-Path -LiteralPath $cache) {
                $line = Select-String -LiteralPath $cache -Pattern '^CMAKE_HOME_DIRECTORY:INTERNAL=(.+)$'
                if ($line) { $C4DSdkDir = $line.Matches[0].Groups[1].Value }
            }
        }
        if (!$C4DSdkDir -or !(Test-Path -LiteralPath (Join-Path $C4DSdkDir 'CMakeLists.txt'))) {
            throw 'Set C4D_SDK_DIR or pass -C4DSdkDir pointing to the official SDK 2026.3.'
        }
        $paths = Join-Path $repo 'CMakeUserPaths.txt'
        Set-Content -LiteralPath $paths -Value ('MODULE ' + ($repo.Replace('\', '/') + '/plugin')) -Encoding utf8
        Invoke-Logged 'plugin-configure' @('-S', $C4DSdkDir, '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143', "-DMAXON_SDK_CUSTOM_PATHS_FILE=$paths")
        Invoke-Logged 'plugin-build' @('--build', $build, '--config', $Configuration, '--target', 'plugin', '--parallel', '4')
        Write-Output 'BUILT plugin. Loading and render behavior require separate host checks.'
    }
    if ($Target -in @('shared', 'all')) {
        $build = Join-Path $repo 'build\shared'
        Invoke-Logged 'shared-configure' @('-S', $repo, '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143')
        Invoke-Logged 'shared-build' @('--build', $build, '--config', $Configuration, '--parallel', '4')
        $ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
        $testLog = Join-Path $logs 'shared-unit.log'
        & $ctest --test-dir $build -C $Configuration --output-on-failure *> $testLog
        if ($LASTEXITCODE -ne 0) { Get-Content $testLog -Tail 24; throw "Shared unit tests failed. Log: $testLog" }
        Get-Content $testLog | Select-String 'tests passed|Total Test time' | ForEach-Object { $_.Line }
        Write-Output "PASSED shared unit tests. Log: $testLog"
    }
    if ($Suite -eq 'all') { Invoke-HeadlessChecks }
    Write-Output 'Worker: build separately with tools/build_worker.ps1; IPC checks: tools/test_worker.py. These are not run by this shared/plugin suite.'
    exit 0
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
}
