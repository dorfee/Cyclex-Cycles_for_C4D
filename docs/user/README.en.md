# Cyclex for Cinema 4D — user guide

Cyclex renders Cinema 4D scenes with Blender Cycles. The plugin reads your scene and sends it to a
separate render process (the *worker*) that runs the unmodified Cycles engine.

> **Pre-release.** Cyclex is under active development. Keep backups of your scenes and check
> `KNOWN_ISSUES` in the repository before production use.

## Requirements

| | Windows | macOS |
|---|---|---|
| Cinema 4D | 2026.3 or 2027, x64 | 2026.3 or 2027, macOS 14 Sonoma or later |
| Processor | x64 | Apple Silicon only (M1 or newer); Intel Macs are not supported |
| GPU rendering | NVIDIA, CUDA / OptiX | Apple GPU, Metal |
| CPU rendering | yes | yes |
| Denoiser | OptiX | OpenImageDenoise |

Windows packages contain CUDA kernels precompiled for one GPU generation: `sm_89` (GeForce RTX 40xx),
`sm_86` (RTX 30xx) or `sm_120` (RTX 50xx). Other NVIDIA GPUs may need a package built for their architecture.
On macOS the first Metal render compiles GPU kernels; this can take a few minutes once.

## Install

### Windows

1. Close Cinema 4D.
2. Copy the package folder (`Cyclex-<version>-win-<gpu>-<arch>`) into a Cinema 4D `plugins` folder.
   The name contains the GPU generation (`-win-rtx30-sm_86`, `-win-rtx40-sm_89` or `-win-rtx50-sm_120`): take the package
   that matches your NVIDIA card. For example the user plugins folder (Cinema 4D → Preferences →
   *Open Preferences Folder…* → `plugins`). Keep the folder structure as is: `Cyclex.xdl64`, `res/`,
   `worker/`, `licenses/`.
3. Start Cinema 4D.

### macOS (Apple Silicon)

The package is the archive `Cyclex-macos-<version>.zip`. Inside: the `Cyclex` folder (the plugin
itself: `Cyclex.xlib`, `res/`, `worker/`, `licenses/`) and `Install.command`.

1. Close Cinema 4D. Start it once beforehand if it was never started on this Mac (this creates the
   preferences folder).
2. Unpack the archive, e.g. in `Downloads`.
3. Remove the download quarantine. The plugin is not signed with an Apple certificate, so without this
   step macOS blocks `Install.command` and the render worker. In Terminal:
   `xattr -dr com.apple.quarantine ~/Downloads/Cyclex-macos-<version>`
   (or type `xattr -dr com.apple.quarantine ` and drag the unpacked folder into the Terminal window).
4. Double-click `Install.command`. It copies `Cyclex` into
   `~/Library/Preferences/Maxon/Maxon Cinema 4D <version>_<id>/plugins/Cyclex`; with several Cinema 4D
   versions it asks which one. An older Cyclex is moved next to `plugins` as `Cyclex-backup-<date>`.
5. Start Cinema 4D.

Manual install instead of step 4: Cinema 4D → Settings → *Open Preferences Folder…*, copy the `Cyclex`
folder into `plugins` (create `plugins` if missing), then run step 3 for the copied folder:
`xattr -dr com.apple.quarantine <preferences folder>/plugins/Cyclex`.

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
