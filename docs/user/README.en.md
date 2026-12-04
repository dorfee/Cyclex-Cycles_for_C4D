# Cyclex for Cinema 4D — user guide

Cyclex renders Cinema 4D scenes with Blender Cycles. The plugin reads your scene and sends it to a
separate render process (the *worker*) that runs the unmodified Cycles engine.

> **Pre-release.** Cyclex is under active development. Keep backups of your scenes and check
> `KNOWN_ISSUES` in the repository before production use.

## Requirements

| | Windows | macOS |
|---|---|---|
| Cinema 4D | 2026.3 or 2027, x64 | 2026.3 or 2027, Apple Silicon (arm64) |
| GPU rendering | NVIDIA, CUDA / OptiX | Apple GPU, Metal |
| CPU rendering | yes | yes |
| Denoiser | OptiX | OpenImageDenoise |

Windows packages contain precompiled CUDA kernels. The all-GPU package (`-win-nvidia-all`, plugin folder
named `Cyclex`) works on every NVIDIA GPU from GeForce GTX 10xx on: kernels `sm_61`, `sm_75`, `sm_86`,
`sm_89`, `sm_120`, plus a kernel the driver compiles once on newer GPUs. Single-generation packages carry
one kernel: `sm_89` (GeForce RTX 40xx), `sm_86` (RTX 30xx) or `sm_120` (RTX 50xx).
GTX 10xx and 16xx cards have no ray tracing cores: choose CUDA rather than OptiX for them.
On macOS the first Metal render compiles GPU kernels; this can take a few minutes once.

## Install

1. Close Cinema 4D.
2. Copy the package folder (`Cyclex-<version>`) into a Cinema 4D `plugins` folder. On Windows the name
   contains the GPU generation (`-win-rtx30-sm_86`, `-win-rtx40-sm_89` or `-win-rtx50-sm_120`): take the package that matches
   your NVIDIA card. From the all-GPU package (`-win-nvidia-all`) copy the `Cyclex` folder inside it. For example
   the user plugins folder (Cinema 4D → Preferences → *Open Preferences Folder…* → `plugins`).
   Keep the folder structure as is: `Cyclex.xdl64` (Windows) or `Cyclex.xlib` (macOS),
   `res/`, `worker/`, `licenses/`.
3. On macOS, if the system blocks the plugin, remove the quarantine flag:
   `xattr -dr com.apple.quarantine <path-to>/Cyclex-<version>`.
4. Start Cinema 4D.

The plugin finds its render worker only in its own `worker` subfolder. Plugin and worker always
come as a pair — do not mix files from different versions.

## Update

Close Cinema 4D, delete (or move away) the old Cyclex folder from `plugins`, copy the new one.
Do not keep two Cyclex folders in plugin search paths at the same time.

## First render

1. Open *Render Settings* and choose **Cyclex** as the renderer.
2. Pick the device (CPU, OptiX on Windows, Metal on macOS) in the Cyclex settings.
3. Use the Cyclex IPR window for interactive rendering, or *Render to Picture Viewer* for a final frame.
4. Cyclex and Cycles (Blender names) materials and node assets are available in the Node Editor
   and Asset Browser; the Scene Converter can convert existing materials, lights and cameras.

Your existing scenes, materials and assignments are not changed unless you run the converter.

## Uninstall

Close Cinema 4D and delete the Cyclex folder from `plugins`. Scenes keep their Cyclex settings;
without the plugin Cinema 4D reports them as missing plugin data.

## Reporting a problem

Please include: Cyclex version (`VERSION.txt` in the package), Cinema 4D version, OS, GPU and
driver, what you did, what you expected, a minimal scene if possible, and the Cinema 4D console
output. On macOS worker logs are in `~/Library/Logs/Cyclex`.

## License

Cyclex is free software under GPL-3.0-or-later (`LICENSE`). Third-party components and their
licenses are listed in `licenses/README.md`.
