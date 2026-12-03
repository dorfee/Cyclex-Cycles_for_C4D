# Cyclex worker (native Cycles)

`cyclex_worker.exe` links the pinned, unmodified Blender Cycles and uses its Session,
OutputDriver and shader/geometry/light APIs. It never reads Cinema 4D: the plugin sends
serialized scene data over IPC (envelope: `../shared/protocol_v1.md`).

Supported path: persistent scene with deltas, epoch/revision/SceneApplied ACK and progressive
RGBA32F frames through shared memory. Stop/cancel and Session release are part of the lifecycle.
`pass_buffer.*` reuses the attributed CCSycles accumulator.

## Build

The worker is added to the Cycles CMake project through `cmake-hook.cmake`
(`CMAKE_PROJECT_Cycles_INCLUDE`), so Cycles sources stay untouched. `scripts/build.ps1`
configures Cycles from `deps/cycles-source` with this hook and builds the `cinecycles_worker`
target; output name `cyclex_worker.exe`. An EXE without the Cycles runtime (DLLs, kernels)
from `build/cycles-install` is not a complete worker — use the packaged `worker\` folder.
