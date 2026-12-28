# SPDX-License-Identifier: GPL-3.0-or-later
# Downloads the pinned third-party sources/libraries into deps\ (not part of this repository):
#   cycles-source  - Blender Cycles (Apache-2.0), pinned SHA
#   windows_x64    - Blender precompiled Windows libraries (Git LFS, needed subset only)
#   optix-9.0.0    - NVIDIA OptiX headers
#   cuda-12.8      - NVIDIA CUDA redistributables (scripts\prepare_cuda.py, SHA-256 verified)
# Idempotent: an existing checkout at the expected SHA is reused. A checkout at the previous pin
# is moved to the new one if it has no local changes; any other revision is refused.
param(
    [Parameter(Mandatory = $true)][string]$Deps,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'

$Pins = [ordered]@{
    'cycles-source' = @('https://github.com/blender/cycles.git',                 'b3f6262640f1a2f2d10b55b6ffccbf310ce0f981')
    'windows_x64'   = @('https://projects.blender.org/blender/lib-windows_x64.git', '4d0478217fd7f53e785cdbac95de8f726f35cd55')
    'optix-9.0.0'   = @('https://github.com/NVIDIA/optix-dev.git',               'fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd')
}
# The pins before the current ones: the only revisions that are upgraded in place.
$Previous = @{
    'cycles-source' = 'a456b761034dda42c32eef9f4aae0fa5a5c9f604'
    'windows_x64'   = '60d6e96b917568278d400a4024c98da0fb777338'
}
$LfsInclude = 'openimageio/**,openexr/**,imath/**,opencolorio/**,openjph/**,tbb/**,pthreads/**,pugixml/**,zlib/**,zstd/**,fmt/**,aom/**,jpeg/**,png/**,tiff/**,openvdb/**,opensubdiv/**,ktx/**'

function Invoke-Git([string]$Directory, [string[]]$Arguments) {
    $out = & git -c "safe.directory=$($Directory.Replace('\','/'))" -C $Directory @Arguments
    if ($LASTEXITCODE -ne 0) { throw "git $($Arguments -join ' ') failed in $Directory" }
    return $out
}
function Get-Pinned([string]$Name, [string]$Remote, [string]$Commit) {
    $destination = Join-Path $Deps $Name
    if (!(Test-Path -LiteralPath (Join-Path $destination '.git'))) {
        Write-Host "Fetching $Name @ $($Commit.Substring(0, 10))"
        & git init --quiet $destination
        if ($LASTEXITCODE -ne 0) { throw "Cannot initialize $destination" }
        Invoke-Git $destination @('remote', 'add', 'origin', $Remote) | Out-Null
        Invoke-Git $destination @('fetch', '--depth', '1', 'origin', $Commit) | Out-Null
        Invoke-Git $destination @('checkout', '--quiet', '--detach', 'FETCH_HEAD') | Out-Null
    }
    $actual = Invoke-Git $destination @('rev-parse', 'HEAD')
    if ($actual -ne $Commit -and $actual -eq $Previous[$Name]) {
        # numstat compares content, so LFS files already pulled do not count as changes.
        if ((Invoke-Git $destination @('diff', '--numstat', '--ignore-submodules=all', 'HEAD'))) {
            throw "Refusing to update $destination to $Commit`: it has local changes"
        }
        Write-Host "Updating $Name $($actual.Substring(0, 10)) -> $($Commit.Substring(0, 10))"
        & git -c "safe.directory=$($destination.Replace('\','/'))" -C $destination rev-parse --verify --quiet "$Commit^{commit}" | Out-Null
        if ($LASTEXITCODE -ne 0) { Invoke-Git $destination @('fetch', '--depth', '1', $Remote, $Commit) | Out-Null }
        Invoke-Git $destination @('checkout', '--quiet', '--force', '--detach', $Commit) | Out-Null
        $actual = Invoke-Git $destination @('rev-parse', 'HEAD')
    }
    if ($actual -ne $Commit) { throw "Refusing to change existing checkout $destination ($actual, expected $Commit)" }
    Write-Host "OK $Name"
}

New-Item -ItemType Directory -Force -Path $Deps | Out-Null
$oldSmudge = $env:GIT_LFS_SKIP_SMUDGE
try {
    $env:GIT_LFS_SKIP_SMUDGE = '1'
    foreach ($pin in $Pins.GetEnumerator()) { Get-Pinned $pin.Key $pin.Value[0] $pin.Value[1] }

    $libraries = Join-Path $Deps 'windows_x64'
    Write-Host 'Pulling required Git LFS libraries (large download on first run)'
    Invoke-Git $libraries @('lfs', 'pull', "--include=$LfsInclude", '--exclude=') | Out-Null

    # Cycles expects its precompiled libraries at cycles-source\lib\windows_x64.
    $link = Join-Path $Deps 'cycles-source\lib\windows_x64'
    if (Test-Path -LiteralPath $link) {
        $item = Get-Item -LiteralPath $link -Force
        if ($item.LinkType) {
            if ([IO.Path]::GetFullPath([string]@($item.Target)[0]) -ne [IO.Path]::GetFullPath($libraries)) { throw "Unexpected library link target: $link" }
        } elseif (@(Get-ChildItem -LiteralPath $link -Force).Count -eq 0) {
            Remove-Item -LiteralPath $link
            New-Item -ItemType Junction -Path $link -Target $libraries | Out-Null
        } else { throw "Refusing to overwrite populated library directory: $link" }
    } else {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $link) | Out-Null
        New-Item -ItemType Junction -Path $link -Target $libraries | Out-Null
    }

    if (!(Test-Path -LiteralPath (Join-Path $Deps 'cuda-12.8\bin\nvcc.exe'))) {
        & $Python (Join-Path $PSScriptRoot 'prepare_cuda.py') --directory $Deps
        if ($LASTEXITCODE -ne 0) { throw 'CUDA preparation failed' }
    }
    Write-Host 'OK cuda-12.8'
} finally {
    $env:GIT_LFS_SKIP_SMUDGE = $oldSmudge
}
Write-Host "Dependencies ready in $Deps"
