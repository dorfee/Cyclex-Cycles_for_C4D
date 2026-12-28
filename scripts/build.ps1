# SPDX-License-Identifier: GPL-3.0-or-later
# Full Windows build of Cyclex: dependencies -> Cycles + worker -> C4D plugin -> package.
#   deps\   third-party downloads (Cycles, Blender libs, OptiX, CUDA)   - not in the repository
#   build\  CMake build trees                                           - disposable
#   dist\   ready plugin folder Cyclex-<version>-win-<gpu>\ to copy into a Cinema 4D plugins folder
# Settings come from .env in the repository root (see .env.example). Never installs and
# never starts Cinema 4D.
# In a git worktree deps\ and a missing .env come from the main checkout, build\ and dist\ stay
# in the worktree. One build at a time per repository, whatever worktree it starts in.
# Windows builds are always universal (BUILD_ALL_RTX.bat): one package for every NVIDIA GPU
# from GeForce GTX 10xx on, cubins for each generation plus a compute_75 PTX the driver
# compiles for newer GPUs. Plugin folder: dist\Cyclex-<version>-win-rtx\. Single-GPU packages
# were removed on purpose: never reintroduce them.
[CmdletBinding()]
param(
    [ValidateSet('All', 'Deps', 'Worker', 'Plugin')][string]$Target = 'All',
    [ValidateRange(1, 64)][int]$Jobs = 0,
    [ValidateSet('all')][string]$CudaArch = 'all'
)
Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$Root  = Split-Path -Parent $PSScriptRoot
$Build = Join-Path $Root 'build'
$Dist  = Join-Path $Root 'dist'
$Logs  = Join-Path $Build 'logs'

# Folder of the main checkout; the repository root itself outside a linked git worktree.
function Get-MainCheckout {
    $previous = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $common = & git -C $Root rev-parse --path-format=absolute --git-common-dir 2>$null
        if ($LASTEXITCODE -ne 0 -or !$common) { return $Root }
    } catch { return $Root } finally { $ErrorActionPreference = $previous }
    $common = [IO.Path]::GetFullPath([string]$common)
    if ((Split-Path -Leaf $common) -ne '.git') { return $Root }
    return (Split-Path -Parent $common)
}
# The open handle is the lock: Windows releases it even if the build is killed.
function Enter-BuildLock([string]$MainCheckout) {
    $directory = Join-Path $MainCheckout '.git'
    if (!(Test-Path -LiteralPath $directory -PathType Container)) { return $null }
    $path = Join-Path $directory 'cyclex-build.lock'
    try { $stream = [IO.File]::Open($path, 'OpenOrCreate', 'ReadWrite', 'Read') }
    catch [IO.IOException] { throw "Another Cyclex build is running in this repository or its worktrees ($path). Wait for it to finish." }
    $stream.SetLength(0)
    $text = [Text.Encoding]::UTF8.GetBytes("pid $PID, $Root, $(Get-Date -Format 'yyyy-MM-dd HH:mm')`r`n")
    $stream.Write($text, 0, $text.Length)
    $stream.Flush()
    return $stream
}

$CyclesSha = 'b3f6262640f1a2f2d10b55b6ffccbf310ce0f981'

function Read-Config {
    $config = @{ C4D_SDK_DIR = ''; CUDA_ARCH = 'all'; CYCLEX_DEPS_DIR = ''; JOBS = '4'; PYTHON = 'python' }
    $file = Join-Path $Root '.env'
    if (!(Test-Path -LiteralPath $file)) { $file = Join-Path $script:MainCheckout '.env' }
    if (Test-Path -LiteralPath $file) {
        foreach ($line in Get-Content -LiteralPath $file) {
            if ($line -match '^\s*([A-Z0-9_]+)\s*=\s*(.*?)\s*$') { $config[$Matches[1]] = $Matches[2].Trim('"') }
        }
    }
    foreach ($name in @($config.Keys)) {
        $fromEnvironment = [Environment]::GetEnvironmentVariable($name)
        if ($fromEnvironment) { $config[$name] = $fromEnvironment }
    }
    return $config
}
function Require-Tool([string]$Name, [string]$Hint) {
    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if (!$command) { throw "$Name not found. $Hint" }
    return $command.Source
}
function Invoke-Logged([string]$Title, [string]$Log, [string[]]$Arguments) {
    Write-Host "`n== $Title  (log: $Log)" -ForegroundColor Cyan
    $previous = $ErrorActionPreference
    try {
        # PowerShell 5.1 wraps native stderr as errors; the exit code is the real signal.
        $ErrorActionPreference = 'Continue'
        & $script:Cmake @Arguments 2>&1 | Tee-Object -FilePath $Log | ForEach-Object { Write-Host $_ }
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $previous }
    if ($code -ne 0) { throw "$Title failed (exit $code). See $Log" }
}
function Copy-Tree([string]$Source, [string]$Destination, [scriptblock]$Skip) {
    $base = [IO.Path]::GetFullPath($Source).TrimEnd('\')
    foreach ($file in Get-ChildItem -LiteralPath $base -Recurse -File -Force) {
        if ($Skip -and (& $Skip $file)) { continue }
        $target = Join-Path $Destination $file.FullName.Substring($base.Length).TrimStart('\')
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
    }
}

$MainCheckout = Get-MainCheckout
$buildLock = $null
try {
    $config = Read-Config
    $Deps = if ($config.CYCLEX_DEPS_DIR) { $config.CYCLEX_DEPS_DIR } else { Join-Path $MainCheckout 'deps' }
    if ($config.CUDA_ARCH -ne 'all') { throw "CUDA_ARCH in .env must be 'all' (universal package only), got '$($config.CUDA_ARCH)'" }
    # Pascal (GTX 10xx), Turing (RTX 20xx, GTX 16xx), Ampere, Ada, Blackwell. CUDA 12.8 still
    # compiles sm_61. Cycles takes the cubin of the same major version with the closest lower
    # minor, otherwise the PTX.
    $kernelArchs = @('sm_61', 'sm_75', 'sm_86', 'sm_89', 'sm_120', 'compute_75')
    $gpuText = "NVIDIA GeForce GTX 10xx and newer (CUDA $($kernelArchs -join ', '))"
    $packageName = 'win-rtx'
    $kernelFiles = @($kernelArchs | ForEach-Object {
        if ($_ -like 'compute_*') { "kernel_$_.ptx.zst" } else { "kernel_$_.cubin.zst" } })
    Write-Host "Cyclex Windows build for $gpuText" -ForegroundColor Cyan
    if ($Jobs -eq 0) { $Jobs = [int]$config.JOBS }
    $doDeps   = $Target -in @('All', 'Deps', 'Worker')
    $doWorker = $Target -in @('All', 'Worker')
    $doPlugin = $Target -in @('All', 'Plugin')
    $buildLock = Enter-BuildLock $MainCheckout
    New-Item -ItemType Directory -Force -Path $Logs | Out-Null

    Require-Tool 'git.exe' 'Install Git for Windows.' | Out-Null
    $script:Cmake = Require-Tool 'cmake.exe' 'Install CMake 3.30+ and add it to PATH.'
    if ($doDeps) {
        & git lfs version *> $null
        if ($LASTEXITCODE -ne 0) { throw 'Git LFS not found. Install it (git lfs install).' }
        Require-Tool $config.PYTHON 'Install Python 3.11+ or set PYTHON in .env.' | Out-Null
    }
    $sdk = $null
    if ($doPlugin) {
        $sdk = $config.C4D_SDK_DIR
        if (!$sdk -or !(Test-Path -LiteralPath (Join-Path $sdk 'CMakeLists.txt'))) {
            throw 'Cinema 4D C++ SDK 2026.3 not found. Copy .env.example to .env and set C4D_SDK_DIR.'
        }
    }

    # 1. Third-party downloads.
    if ($doDeps) {
        Write-Host "`n== Dependencies -> $Deps" -ForegroundColor Cyan
        & (Join-Path $PSScriptRoot 'fetch_deps.ps1') -Deps $Deps -Python $config.PYTHON
    }

    # 2. Cycles (unmodified, pinned) + our worker, added through a CMake project hook.
    if ($doWorker) {
        $cyclesSource = Join-Path $Deps 'cycles-source'
        $actual = & git -c "safe.directory=$($cyclesSource.Replace('\','/'))" -C $cyclesSource rev-parse HEAD
        if ($actual -ne $CyclesSha) { throw "deps\cycles-source is not at the pinned Cycles SHA $CyclesSha" }
        $workerBuild = Join-Path $Build 'cycles'
        $install = Join-Path $Build 'cycles-install'
        # Build trees of another Cycles revision keep stale cache entries, DLLs and kernels
        # that would reach the package: start clean when the pin changes.
        $stamp = Join-Path $workerBuild 'cyclex-cycles-sha.txt'
        $builtSha = if (Test-Path -LiteralPath $stamp) { ([IO.File]::ReadAllText($stamp)).Trim() } else { '' }
        if ($builtSha -ne $CyclesSha) {
            foreach ($tree in @($workerBuild, $install)) {
                if (Test-Path -LiteralPath $tree) {
                    Write-Host "Removing build tree of another Cycles revision: $tree"
                    Remove-Item -LiteralPath $tree -Recurse -Force
                }
            }
            New-Item -ItemType Directory -Force -Path $workerBuild | Out-Null
            [IO.File]::WriteAllText($stamp, $CyclesSha)
        }
        $hook = (Join-Path $Root 'src\worker\cmake-hook.cmake').Replace('\', '/')
        $configure = @('-S', $cyclesSource, '-B', $workerBuild, '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143',
            "-DCMAKE_PROJECT_Cycles_INCLUDE=$hook",
            "-DCMAKE_INSTALL_PREFIX=$($install.Replace('\', '/'))",
            '-DCMAKE_POLICY_VERSION_MINIMUM=3.5', '-DCMAKE_POLICY_DEFAULT_CMP0146=OLD',
            "-DCUDA_TOOLKIT_ROOT_DIR=$((Join-Path $Deps 'cuda-12.8').Replace('\', '/'))",
            "-DOPTIX_ROOT_DIR=$((Join-Path $Deps 'optix-9.0.0').Replace('\', '/'))",
            '-DWITH_CYCLES_DEVICE_CUDA=ON', '-DWITH_CYCLES_DEVICE_OPTIX=ON',
            '-DWITH_CYCLES_CUDA_BINARIES=ON', "-DCYCLES_CUDA_BINARIES_ARCH=$($kernelArchs -join ';')",
            '-DWITH_CYCLES_CUDA_BUILD_SERIAL=ON', '-DWITH_CYCLES_NATIVE_ONLY=ON',
            '-DWITH_STRICT_BUILD_OPTIONS=ON', '-DBUILD_TESTING=OFF',
            '-DWITH_CYCLES_OPENVDB=ON', '-DWITH_CYCLES_NANOVDB=ON', '-DWITH_CYCLES_OPENSUBDIV=ON')
        foreach ($feature in @('ALEMBIC', 'EMBREE', 'OPENIMAGEDENOISE', 'OSL', 'USD', 'HYDRA_RENDER_DELEGATE',
                'DEVICE_HIP', 'DEVICE_ONEAPI', 'STANDALONE_GUI')) { $configure += "-DWITH_CYCLES_$feature=OFF" }
        Invoke-Logged 'Configure Cycles + worker' (Join-Path $Logs 'cycles-configure.log') $configure
        Invoke-Logged 'Build Cycles runtime and kernels (first run takes long)' (Join-Path $Logs 'cycles-build.log') `
            @('--build', $workerBuild, '--config', 'Release', '--target', 'install', '--parallel', "$Jobs")
        Invoke-Logged 'Build cyclex_worker' (Join-Path $Logs 'worker-build.log') `
            @('--build', $workerBuild, '--config', 'Release', '--target', 'cinecycles_worker', '--parallel', "$Jobs")
    }

    # 3. Cinema 4D plugin through the official SDK CMake project.
    if ($doPlugin) {
        $pluginBuild = Join-Path $Build 'c4d'
        New-Item -ItemType Directory -Force -Path $pluginBuild | Out-Null
        $paths = Join-Path $pluginBuild 'module-paths.txt'
        [IO.File]::WriteAllText($paths, 'MODULE ' + (Join-Path $Root 'src\plugin').Replace('\', '/') + "`n", [Text.UTF8Encoding]::new($false))
        Invoke-Logged 'Configure Cinema 4D SDK project' (Join-Path $Logs 'plugin-configure.log') `
            @('-S', $sdk, '-B', $pluginBuild, '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143',
              "-DMAXON_SDK_CUSTOM_PATHS_FILE=$($paths.Replace('\', '/'))")
        Invoke-Logged 'Build plugin' (Join-Path $Logs 'plugin-build.log') `
            @('--build', $pluginBuild, '--config', 'Release', '--target', 'plugin', '--parallel', "$Jobs")
    }

    # 4. Package: one self-contained folder (Cyclex.xdl64, res\, worker\, licenses\).
    if ($Target -eq 'All') {
        $version = Get-Date -Format 'yyyy.MM.dd-HHmm'
        $package = Join-Path $Dist "Cyclex-$version-$packageName"
        if (Test-Path -LiteralPath $package) { throw "Package already exists: $package" }
        $plugin = Join-Path $Build 'c4d\bin\Release\plugins\plugin\plugin.xdl64'
        $worker = Join-Path $Build 'cycles\cinecycles-worker\Release\cyclex_worker.exe'
        $openvdb = Join-Path $Deps 'windows_x64\openvdb\bin\openvdb.dll'
        $kernels = @($kernelFiles | ForEach-Object { Join-Path $Build "cycles-install\lib\$_" })
        foreach ($file in @($plugin, $worker, $openvdb, (Join-Path $Build 'cycles-install\OpenImageIO.dll'), (Join-Path $Build 'cycles-install\ktx.dll')) + $kernels) {
            if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Build output missing: $file" }
        }
        New-Item -ItemType Directory -Force -Path $package | Out-Null
        Copy-Item -LiteralPath $plugin -Destination (Join-Path $package 'Cyclex.xdl64')
        Copy-Tree (Join-Path $Root 'src\plugin\res') (Join-Path $package 'res') $null
        # Python commands (prototypes), e.g. Import *.blend (early); Cinema loads the .pyp files.
        Copy-Tree (Join-Path $Root 'src\plugin\python') (Join-Path $package 'python') $null
        $workerDir = Join-Path $package 'worker'
        Copy-Tree (Join-Path $Build 'cycles-install') $workerDir {
            param($f) $f.Name -like 'cyclex_worker*.exe' -or $f.Name -like 'cinecycles_worker*.exe' -or $f.Extension -in @('.pdb', '.ilk') -or
                      (($f.Name -like 'kernel_sm_*' -or $f.Name -like 'kernel_compute_*') -and $f.Name -notin $kernelFiles)
        }
        Copy-Item -LiteralPath $worker -Destination (Join-Path $workerDir 'cyclex_worker.exe')
        Copy-Item -LiteralPath $openvdb -Destination (Join-Path $workerDir 'openvdb.dll') -Force
        Copy-Tree (Join-Path $Root 'licenses') (Join-Path $package 'licenses') $null
        Copy-Item -LiteralPath (Join-Path $Root 'LICENSE') -Destination (Join-Path $package 'LICENSE')
        foreach ($language in @('en', 'ru')) {
            Copy-Item -LiteralPath (Join-Path $Root "docs\user\README.$language.md") -Destination (Join-Path $package "README.$language.md")
        }
        $about = "Cyclex $version`r`nPlatform: Windows x64, $gpuText`r`n" +
                 "Install: close Cinema 4D, copy this folder into its plugins folder " +
                 "(replace an older Cyclex folder), start Cinema 4D.`r`n"
        [IO.File]::WriteAllText((Join-Path $package 'VERSION.txt'), $about, [Text.UTF8Encoding]::new($false))
        Write-Host "`nBUILD OK. Plugin folder: $package" -ForegroundColor Green
        Write-Host 'Not installed and not tested.'
    } else {
        Write-Host "`nDONE ($Target)." -ForegroundColor Green
    }
    exit 0
} catch {
    Write-Host "`nFAILED: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
} finally {
    if ($buildLock) { $buildLock.Dispose() }
}
