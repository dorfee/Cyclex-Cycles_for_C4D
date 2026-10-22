# A stock Python 3 installation runs the orchestrator; only c4dpy imports c4d.
# Suitable for a local CI job/pre-commit hook: nonzero exit blocks the job/commit.
# Set CINECYCLES_PYTHON to an explicit Python executable if py.exe is unavailable.
$runner = Join-Path $PSScriptRoot 'run_headless_tests.py'
$ErrorActionPreference = 'Stop'
try {
    if ($env:CINECYCLES_PYTHON) {
        & $env:CINECYCLES_PYTHON $runner @args
    } else {
        & py.exe -3 $runner @args
    }
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 2
}
if ($null -eq $LASTEXITCODE) { exit 2 }
exit $LASTEXITCODE
