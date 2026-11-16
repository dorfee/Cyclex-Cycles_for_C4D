# Cyclex — Cinema 4D module

The official Cinema 4D 2026.3 SDK CMake project builds this module with C++20
for Cinema 4D 2026.3/2027. SDK frameworks remain external and unchanged.

After an explicit build command, use the repository's `BUILD_PLUGIN.bat` or
`tools/manual_build.ps1 -Target Plugin`. Builds, tests, and installation each
require the permissions described in [AGENTS.md](../AGENTS.md).

The SDK's internal build output remains
`build/c4d2026/bin/Release/plugins/plugin/plugin.xdl64`. The packaging helper
publishes it as `build/manual/<run>/plugin/Cyclex/Cyclex.xdl64`, with `res/`
beside it. Install that folder flat as `plugins/Cyclex/`; remove the previous
`plugins/Cinecycles/` installation after preserving it outside the plugin paths.
The local Cinema 2027 target is the user preferences `plugins/Cyclex` directory.

Keep `cinecycles.ini` and its `[Cinecycles]` section when migrating an existing
installation. It points to the existing `cinecycles_worker.exe` runtime.
Technical plugin/module/node/port IDs and IPC names keep their existing values
so saved scenes retain their identities. Public names are Cyclex and
Cycles (Blender names).

The external Cycles worker serves IPR and the implemented final/NET adapters.
Runtime support and remaining limitations are recorded in
[STATE](../docs/STATE.md), [the compatibility matrix](../docs/reference/render-compatibility.json)
and [the current installation receipt](../docs/releases/current.md).
Compilation and file hashes do not establish host or visual acceptance.
