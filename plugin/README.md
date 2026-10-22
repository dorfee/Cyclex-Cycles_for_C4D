# Cinecycles — Cinema 4D module

The official Cinema 4D 2026.3 SDK CMake project builds this module with C++20.
SDK frameworks remain external and unchanged. Run from the repository root:

```powershell
tools/check.ps1 -Target plugin -C4DSdkDir $env:C4D_SDK_DIR
tools/check.ps1 -Target shared
```

Without `-C4DSdkDir`, the wrapper uses `C4D_SDK_DIR` or an existing SDK build cache.
Build output is `build/c4d2026/bin/Release/plugins/plugin/plugin.xdl64`.
Install as `Cinecycles.xdl64` with this directory's `res/` beside it.
The current local installation is `C:\Program Files\Maxon Cinema 4D 2027\plugins\Cinecycles`.

The module registers `Cinecycles Status`, which prints its status to Console,
and a VideoPost render engine named `Cinecycles (Prototype)`. Commander (Shift+C)
can search for the command. IDs in `source/plugin_ids.h` are temporary; replace
both with Maxon-issued IDs before distribution.

The engine deliberately returns FAILED on render startup because no Cycles
worker exists yet. It does not produce an image. Registration, persistence and
safe refusal are checked separately from compilation. The default early-stage
workflow is headless: `tools/run_tests.bat` uses c4dpy and Commandline.exe.
See `docs/HEADLESS_TESTING.md` for arguments/CI and `docs/STATE.md` for actual
execution evidence. No GUI automation or running MCP service is required.

Standalone protocol tests use the root CMake project and do not load Cinema 4D.
`shared/protocol_v1.h` currently uses `std` and is therefore not included in the
SDK plugin. Before integrating IPC, reconcile it with the plugin's Maxon code
rules through an explicit boundary; a passing shared test does not resolve this.
