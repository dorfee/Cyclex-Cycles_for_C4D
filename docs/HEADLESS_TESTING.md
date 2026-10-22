# Early-stage headless testing (Windows x64)

`test_plugin.py` did not previously exist. It now uses the real `c4d` module in
`c4dpy` and Python's built-in `unittest`; pytest and pip are not required.
Cinema 4D initializes its native runtime and plugins before entering the Python
script. There is no manual SDK initializer and no GUI/event-loop bootstrap.
The tests create detached documents, not Script Manager `doc`/`op` globals.

## Run locally

Requires a licensed Cinema 4D installation containing `c4dpy.exe` and
`Commandline.exe`, plus a separate Python 3 installation (`py.exe -3`) for the
process runner. Set `CINECYCLES_PYTHON` to its full executable path if needed.
No credentials are accepted or written to command logs. Prepare the CLI license
outside the test job using your normal Maxon licensing workflow.

```bat
tools\run_tests.bat --c4d-home "C:\Program Files\Maxon Cinema 4D 2027" --plugin-path "C:\Program Files\Maxon Cinema 4D 2027\plugins\Cinecycles\Cinecycles.xdl64"
```

`--plugin-path` accepts a DLL or its folder (exactly one `.xdl64`). `C4D_HOME`
can replace `--c4d-home`. Python receives the module search path in its process
environment before startup (`g_additionalModulePath`), because setting it inside
the script would be too late. The native test verifies `BasePlugin.GetFilename`
matches the requested DLL; a different installed copy fails the test. Supplying a
search path adds to Cinema's default paths; it does not isolate all other plugins.

For a build that is not installed, pass its output folder. Avoid duplicate
installed Cinecycles modules that could shadow it. The runner never changes
the installation, removes plugins, or modifies global environment variables.

```bat
rem Python API checks only: fast local gate, no rendering.
tools\run_tests.bat --c4d-home "%C4D_HOME%" --plugin-path "build\c4d2026\bin\Release\plugins\plugin" --suite unit

rem Existing input scene. Repeat --scene to test more files. Expect a successful render.
tools\run_tests.bat --c4d-home "%C4D_HOME%" --plugin-path "path\to\Cinecycles.xdl64" --scene "tests\scenes\smoke.c4d" --timeout 120

rem A scene saved with the current Cinecycles prototype should explicitly refuse rendering.
tools\run_tests.bat --c4d-home "%C4D_HOME%" --plugin-path "path\to\Cinecycles.xdl64" --scene "tests\scenes\prototype.c4d" --expect-render-failure

rem Explicit executable override; -nogui remains the first Cinema CLI argument.
tools\run_tests.bat --c4d-home "%C4D_HOME%" --plugin-path "path\to\Cinecycles.xdl64" --commandline "%C4D_HOME%\Cinema 4D.exe"
```

`--suite all` (default) and `--suite render` first run the Python API preflight.
Without `--scene`, successful preflight generates two `.c4d` fixtures inside the
new log directory: Standard smoke (expect TIFF), Cinecycles prototype (expect
explicit refusal). No committed binary scene files are required. External scenes
are loaded without dialog flags; input files are never saved over. Render output
is forced to frame 0, 32×32 TIFF in a unique run directory, not the scene's Save
path (including a separate Multi-Pass override). This is a smoke check, not an
image-quality, color, or Cycles-render test.

## Checks and logs

Native Python tests check headless runtime/version, command and VideoPost
registration, the loaded DLL's origin, VideoPost allocation and `.c4d` persistence,
and loading any caller-supplied scenes. Each test gets a new detached document.
Modal status commands, viewports and Commander are outside this headless suite.
All current IDs are temporary development IDs in `plugin/source/plugin_ids.h`.

The existing build wrapper also supports the native suite:

```powershell
tools/check.ps1 -Target plugin -Suite host -C4DHome $env:C4D_HOME -PluginPath 'path/to/Cinecycles.xdl64'
```

`-Suite host` runs CLI checks without rebuilding. `-Suite all` builds/tests the
selected targets and then invokes the CLI suite. It does not silently skip host
checks when the installation or license is unavailable.

Each run has a unique `build/logs/headless/<UTC timestamp>-<id>/` folder:

- `summary.json`: commands, DLL SHA256, process codes, timings, status and reason.
- `python/stdout.log`, `python/stderr.log`: unittest output and tracebacks.
- `unit-result.json`: written only after Python tests actually complete.
- `c4dpy-native.log`: native startup output via process-local `g_logfile`.
- `render-NN/c4d-render.log`: Cinema render output using CLI `g_logfile=...`.
- `render-NN/stdout.log`, `stderr.log`, `frame*.tif`: per-scene artifacts.

Exit 0 means requested checks passed; 1 means a test failed; 2 means configuration
or runtime infrastructure failed (including timeout, native crash, or absent
Python completion report). Batch and PowerShell wrappers preserve these codes.
The renderer's `RENDERRESULT::FAILED` value 11 is not assumed to equal every
host's OS process exit code. Expected refusal additionally requires the exact
Cinecycles diagnostic and no output image. License failures, crashes and timeouts
cannot pass as expected refusals. A clean process exit without Python test
evidence cannot pass either. A native crash after successful Python tests still
fails the job. Render steps do not run when their Python preflight fails.

Each process has a timeout and closed standard input, so a license prompt cannot
wait for CI input indefinitely. The known `Enter the license method:` menu is
detected in stdout/stderr and stops the child early with `license_required: true`
and an ERROR result (exit 2), rather than waiting for the whole timeout. This is
a setup request, not a failed Python assertion or expected renderer refusal.
A timed-out process is killed by its own handle;
the runner does not stop an interactive Cinema 4D process. No shell interprets
scene/plugin paths, and no GUI automation or MCP service is involved.

## Diagnosing native startup independently

An optional `--exclude-module NAME` (repeatable) sets a process-local
`g_moduleNegatives` list. Names contain no directory or binary suffix;
`io_usd.module` is a valid module name. Existing inherited exclusions are
preserved and de-duplicated. The default excludes nothing. The runner records
the effective list and `scope: restricted_modules` in `summary.json`; a pass in
that configuration cannot certify the excluded module or the full installation.
`tools/check.ps1` forwards its `-ExcludeModule` array to this option.

On this workstation, Windows Application Error events identified `xzlib0.dll`
under the USD importer as the faulting module for the earlier c4dpy/Commandline
access violations. A diagnostic process with `io_usd` and `io_usd.module`
excluded reached c4dpy's licensing menu. This narrows the fault domain; it does
not prove an SDK/plugin fix or a successful native test. Installation files and
global settings were not changed. Do not use diagnostic exclusions to claim USD
support, or bypass the required normal licensing setup.

```bat
tools\run_tests.bat --c4d-home "%C4D_HOME%" --plugin-path "path\to\Cinecycles.xdl64" --suite unit --exclude-module io_usd --exclude-module io_usd.module
```

## When to use CLI and GUI checks

1. **Now, after each code change:** build and standalone shared/runner tests.
   These need neither a Cinema GUI nor a native Cinema license session.
2. **Now, once CLI startup/licensing works:** c4dpy registration/origin and
   save/load tests, then Commandline Standard smoke and prototype refusal.
   A build alone does not permit marking these checks passed.
3. **After stable host loading and persistence:** a short manual GUI smoke test
   can inspect the renderer dropdown, settings labels, selection and scene
   reopen. It need not wait for a finished Cycles renderer. This is separate
   from the automated CLI gate, with its own recorded results.
4. **After the worker produces a real CPU image and IPC delivers it:** test GUI
   Picture Viewer output, cancellation, document closure and repeated Start/Stop.
   A diagnostic command or refusal scene cannot verify these behaviors.
5. **At the viewport milestone, before completing materials:** manually verify
   navigation, selection, manipulators and Undo. CLI tests cannot certify the
   visible editor interaction; see the project plan's stage 3.

The current native startup/licensing blocker is recorded in `docs/STATE.md`.
No GUI automation is required to proceed with independent code/build work.

## Local CI and pre-commit

Runner-only regression tests do not import `c4d` and require no Cinema license:

```bat
py -3 -B -m unittest discover -s tests\runner -p "test_*.py" -v
```

A local CI job should build first, run the regression command above, then invoke
`run_tests.bat` with explicit version-specific paths. Archive the entire run
directory even on nonzero exit. Run licensed native jobs serially per workstation
unless enough independent licenses and resources are provisioned. Test 2026.3 and
2027.0 separately; a successful 2027 result does not certify 2026.3.

Optional `.pre-commit-config.yaml` entry (not installed automatically):

```yaml
repos:
  - repo: local
    hooks:
      - id: cinecycles-headless-unit
        name: Cinecycles native API smoke
        entry: tools/run_tests.bat --suite unit --plugin-path "build/c4d2026/bin/Release/plugins/plugin"
        language: system
        pass_filenames: false
        always_run: true
        stages: [pre-commit]
```

Set `C4D_HOME` and prepare a current build before using that hook. Keep render
tests in the local CI job/pre-push stage if native startup is too slow for each
commit. No hook or scheduled task is enabled by adding these files.

## References

- [Maxon c4dpy manual](https://developers.maxon.net/docs/py/2025_3_1/manuals/manual_py_c4dpy.html): startup, headless API limits, Python CLI arguments, licensing.
- [Cinema 4D 2026 CLI](https://help.maxon.net/c4d/2026/en-us/Content/html/52193.html): `-nogui` first, `-render`, frame/output overrides and `g_logfile`.
- [Environment variables](https://help.maxon.net/c4d/2026/en-us/Content/html/11083.html): `g_additionalModulePath` before plugin discovery.
- [BasePlugin](https://developers.maxon.net/docs/py/2026_2_0/modules/c4d.plugins/BasePlugin/index.html): loaded binary origin.
- [Document API](https://developers.maxon.net/docs/py/2026_2_0/modules/c4d.documents/index.html): detached documents and saving without dialogs.

Local execution evidence and remaining native startup problems are recorded in
`docs/STATE.md`; the existence of this procedure does not imply a green host run.
