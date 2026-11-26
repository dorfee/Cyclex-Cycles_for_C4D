# Build the unmodified, pinned official standalone renderer separately from C4D.
# Local CI: run this, then tools/test_cycles.py against the resulting cycles.exe.
# Full GPU builds do not belong in pre-commit; run shared unit tests there.
param(
    [string]$Repo = (Split-Path -Parent $PSScriptRoot),
    [int]$Jobs = 4
)
$ErrorActionPreference = 'Stop'
$deps = Join-Path $Repo 'build/deps'
$source = Join-Path $deps 'cycles-source'
$build = Join-Path $Repo 'build/cycles-optix'
$install = Join-Path $Repo 'build/cycles-install'
$logs = Join-Path $Repo 'build/logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$expected = @{
    'cycles-source' = 'a456b761034dda42c32eef9f4aae0fa5a5c9f604'
    'windows_x64' = '60d6e96b917568278d400a4024c98da0fb777338'
    'optix-9.0.0' = 'fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd'
}
foreach ($item in $expected.GetEnumerator()) {
    $checkout = Join-Path $deps $item.Key
    $actual = & git -c "safe.directory=$($checkout.Replace('\','/'))" -C $checkout rev-parse HEAD
    if ($LASTEXITCODE -ne 0 -or $actual -ne $item.Value) { throw "Unexpected revision: $checkout" }
}
$cuda = (Join-Path $deps 'cuda-12.8').Replace('\', '/')
if (!(Test-Path -LiteralPath (Join-Path $cuda 'bin/nvcc.exe'))) { throw 'Run prepare_cuda.py first' }
$configure = @('-S', $source, '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143',
    "-DCMAKE_INSTALL_PREFIX=$($install.Replace('\', '/'))", '-DCMAKE_POLICY_VERSION_MINIMUM=3.5',
    '-DCMAKE_POLICY_DEFAULT_CMP0146=OLD',
    "-DCUDA_TOOLKIT_ROOT_DIR=$cuda", "-DOPTIX_ROOT_DIR=$((Join-Path $deps 'optix-9.0.0').Replace('\', '/'))",
    '-DWITH_CYCLES_DEVICE_CUDA=ON', '-DWITH_CYCLES_DEVICE_OPTIX=ON',
    '-DWITH_CYCLES_CUDA_BINARIES=ON', '-DCYCLES_CUDA_BINARIES_ARCH=sm_89',
    '-DWITH_CYCLES_CUDA_BUILD_SERIAL=ON', '-DWITH_CYCLES_NATIVE_ONLY=ON',
    '-DWITH_STRICT_BUILD_OPTIONS=ON', '-DBUILD_TESTING=OFF')
# OpenVDB + NanoVDB stay ON (V2 volume grids, VolumeDesc=1); bundled dlls come from the pinned deps.
# G3b: OpenSubdiv ON for Catmull-Clark adaptive subdivision (static osdCPU from the pinned deps).
$configure += '-DWITH_CYCLES_OPENVDB=ON', '-DWITH_CYCLES_NANOVDB=ON', '-DWITH_CYCLES_OPENSUBDIV=ON'
foreach ($feature in @('ALEMBIC', 'EMBREE', 'OPENIMAGEDENOISE',
    'OSL', 'USD', 'HYDRA_RENDER_DELEGATE', 'DEVICE_HIP', 'DEVICE_ONEAPI', 'STANDALONE_GUI')) {
    $configure += "-DWITH_CYCLES_$feature=OFF"
}
& cmake @configure *> (Join-Path $logs 'cycles-configure.log')
if ($LASTEXITCODE -ne 0) {
    Get-Content (Join-Path $logs 'cycles-configure.log') -Tail 45
    exit 1
}
Write-Output 'Configured official Cycles with CUDA/OptiX and precompiled sm_89 kernels.'
& cmake --build $build --config Release --target install --parallel $Jobs *> (Join-Path $logs 'cycles-build.log')
$buildExit = $LASTEXITCODE
Get-Content (Join-Path $logs 'cycles-build.log') -Tail 20
if ($buildExit -ne 0) { exit $buildExit }
Write-Output "BUILT standalone Cycles: $install (render verification is separate)."
