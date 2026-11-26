param([int]$Jobs = 4, [string]$ExecutableName = 'cyclex_worker.exe')
if ($ExecutableName -notmatch '^cyclex_worker(?:_[a-z0-9-]+)?\.exe$') { throw 'Invalid worker executable name.' }
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo 'build/cycles-optix'
$log = Join-Path $repo 'build/logs/worker-build.log'
if (!(Test-Path (Join-Path $build 'CMakeCache.txt'))) { throw 'Run build_cycles.ps1 first.' }
$source = Join-Path $repo 'build/deps/cycles-source'
$sha = & git -c "safe.directory=$($source.Replace('\','/'))" -C $source rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $sha -ne 'a456b761034dda42c32eef9f4aae0fa5a5c9f604') { throw 'Unexpected Cycles SHA.' }
$hook = (Join-Path $repo 'worker/cmake-hook.cmake').Replace('\','/')
# V2/G3b: an older cache without OpenVDB/NanoVDB/OpenSubdiv is switched on here (rebuilds Cycles once).
& cmake -S $source -B $build "-DCMAKE_PROJECT_Cycles_INCLUDE=$hook" -DWITH_CYCLES_OPENVDB=ON -DWITH_CYCLES_NANOVDB=ON -DWITH_CYCLES_OPENSUBDIV=ON *> $log
if ($LASTEXITCODE -ne 0) { Get-Content $log -Tail 35; exit 1 }
& cmake --build $build --config Release --target cinecycles_worker --parallel $Jobs *>> $log
if ($LASTEXITCODE -ne 0) { Get-Content $log -Tail 40; exit 1 }
$exe = Join-Path $build 'cinecycles-worker/Release/cyclex_worker.exe'
Copy-Item -LiteralPath $exe -Destination (Join-Path $repo "build/cycles-install/$ExecutableName")
Get-Content $log -Tail 8
Write-Output 'BUILT worker. IPC/render tests are separate.'
