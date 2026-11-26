# Reproducible local dependency preparation. Does not edit third_party/reference repos.
# Requires Git LFS, Python 3.11+, CMake, and VS 2022 C++ Build Tools.
param(
    [string]$Repo = (Split-Path -Parent $PSScriptRoot),
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$deps = Join-Path $Repo 'build/deps'
New-Item -ItemType Directory -Force -Path $deps | Out-Null
function Invoke-LocalGit([string]$Directory, [string[]]$GitArguments) {
    & git -c "safe.directory=$($Directory.Replace('\','/'))" -C $Directory @GitArguments
    if ($LASTEXITCODE -ne 0) { throw "Git failed in $Directory" }
}
function Ensure-Checkout([string]$Name, [string]$Remote, [string]$Commit) {
    $destination = Join-Path $deps $Name
    if (!(Test-Path -LiteralPath (Join-Path $destination '.git'))) {
        & git init $destination
        if ($LASTEXITCODE -ne 0) { throw "Cannot initialize $destination" }
        Invoke-LocalGit $destination @('remote', 'add', 'origin', $Remote)
        Invoke-LocalGit $destination @('fetch', '--depth', '1', 'origin', $Commit)
        Invoke-LocalGit $destination @('checkout', '--detach', 'FETCH_HEAD')
    }
    $actual = Invoke-LocalGit $destination @('rev-parse', 'HEAD')
    if ($actual -ne $Commit) { throw "Refusing to change existing checkout at $destination ($actual)" }
}
$oldSmudge = $env:GIT_LFS_SKIP_SMUDGE
try {
    $env:GIT_LFS_SKIP_SMUDGE = '1'
    Ensure-Checkout 'cycles-source' 'https://github.com/blender/cycles.git' 'a456b761034dda42c32eef9f4aae0fa5a5c9f604'
    Ensure-Checkout 'windows_x64' 'https://projects.blender.org/blender/lib-windows_x64.git' '60d6e96b917568278d400a4024c98da0fb777338'
    Ensure-Checkout 'optix-9.0.0' 'https://github.com/NVIDIA/optix-dev.git' 'fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd'
    Invoke-LocalGit (Join-Path $deps 'windows_x64') @('lfs', 'pull',
        '--include=openimageio/**,openexr/**,imath/**,opencolorio/**,openjph/**,tbb/**,pthreads/**,pugixml/**,zlib/**,zstd/**,fmt/**,aom/**,jpeg/**,png/**,tiff/**,openvdb/**,opensubdiv/**', '--exclude=')
    $link = Join-Path $deps 'cycles-source/lib/windows_x64'
    $libraries = Join-Path $deps 'windows_x64'
    if (Test-Path -LiteralPath $link) {
        $item = Get-Item -LiteralPath $link -Force
        if ($item.LinkType) {
            if (@($item.Target).Count -ne 1 -or [IO.Path]::GetFullPath([string]@($item.Target)[0]) -ne [IO.Path]::GetFullPath($libraries)) {
                throw "Unexpected library link target: $link"
            }
        } elseif (@(Get-ChildItem -LiteralPath $link -Force).Count -eq 0) {
            # Non-recursive removal of the known empty directory in the build copy.
            Remove-Item -LiteralPath $link
            New-Item -ItemType Junction -Path $link -Target $libraries | Out-Null
        } else { throw "Refusing to overwrite populated library directory: $link" }
    } else { New-Item -ItemType Junction -Path $link -Target $libraries | Out-Null }
    & $Python (Join-Path $PSScriptRoot 'prepare_cuda.py') --directory $deps
    if ($LASTEXITCODE -ne 0) { throw 'CUDA preparation failed' }
} finally {
    $env:GIT_LFS_SKIP_SMUDGE = $oldSmudge
}
Write-Output "Prepared pinned Cycles / libraries / CUDA / OptiX in $deps"
