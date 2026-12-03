# Cyclex — Cinema 4D module

C++20 module for Cinema 4D 2026.3 / 2027, built by the official Maxon C++ SDK 2026.3
CMake project (`scripts/build.ps1` passes this folder to the SDK as a custom module).

- `project/` — SDK project definition (frameworks, module ID `org.cinecycles.renderer`).
- `source/` — plugin code: scene reader, material converter, IPR/RenderView, worker bridge.
- `res/` — descriptions, strings, icons, node assets, OCIO config, preview scenes.

The plugin does not render itself: it reads the scene in allowed SDK contexts and sends it
to `cyclex_worker.exe` (see `../worker`) over IPC/shared memory. The package places the worker
in the `worker\` subfolder next to `Cyclex.xdl64`.

Technical plugin/module/node/port IDs and IPC names (`org.cinecycles.*`) keep their values so
saved scenes stay compatible. Public names are Cyclex and Cycles (Blender names).
