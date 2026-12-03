<p align="center">
  <img src="assets/branding/cyclex-v7-hd.jpg" alt="Cyclex" width="100%">
</p>

<p align="center">
  <b>English</b> · <a href="README.ru.md">Русский</a> · <a href="README.zh-CN.md">简体中文</a>
</p>

<p align="center">
  <a href="https://github.com/dorfee/Cyclex-Cycles_for_C4D/releases"><b>⬇ Download Cyclex (Releases)</b></a>
  ·
  <a href="https://boosty.to/dorfee"><b>♥ Support the project (Boosty)</b></a>
</p>

# Cyclex

Blender Cycles renderer for Maxon Cinema 4D 2026.3 / 2027 (Windows; macOS arm64 on branch `macos`).
The plugin reads the Cinema 4D scene and sends it to a separate worker process that renders
with the unmodified Cycles engine (CUDA / OptiX on Windows, CPU / Metal on macOS).

## Folder layout

```
Cyclex/
├─ BUILD_ALL.bat          full build: dependencies -> worker -> plugin -> dist\ package
├─ BUILD_ALL_macOS.command  same on macOS (Finder double-click)
├─ .env.example           build settings (copy to .env)
├─ LICENSE                license in effect (GPL-3.0-or-later)
├─ src/
│  ├─ plugin/             Cinema 4D module (C++20, Maxon SDK): source/, res/, project/
│  ├─ worker/             cyclex_worker.exe — native Cycles session, IPC server
│  ├─ core/               process/IPC transport, mailbox, platform layer (Windows/macOS)
│  └─ shared/             wire protocol and data contracts used by plugin and worker
├─ tests/                 standalone C++ unit tests (no Cinema 4D, no Cycles)
├─ scripts/               build.ps1, fetch_deps.ps1, prepare_cuda.py
│  └─ macos/              build.sh, install.sh, preflight.sh, common.sh
├─ licenses/              our licenses + third-party notices + PROVENANCE.md
├─ docs/                  TODO.md (state + work queue), ROADMAP.md, KNOWN_ISSUES.md, user/ (EN + RU user guide)
├─ assets/branding/       Cyclex logos (sources)
└─ AGENTS.md, CLAUDE.md   rules for AI coding agents
```

Created by the build, ignored by git: `deps/` (third-party downloads), `build/`, `dist/`.

## Requirements

- Windows 10/11 x64, NVIDIA GPU (CUDA kernels are precompiled for `CUDA_ARCH`, default `sm_89`)
- Visual Studio 2022 or Build Tools 2022 with "Desktop development with C++" (toolset v143)
- CMake 3.30+, Git with Git LFS, Python 3.11+
- Maxon Cinema 4D C++ SDK 2026.3 (download from Maxon developers site)
- ~30 GB free disk space for dependencies and the Cycles build

## Build

1. Copy `.env.example` to `.env` and set `C4D_SDK_DIR` (and `CUDA_ARCH` for your GPU).
2. Run `BUILD_ALL.bat`.

The first run downloads pinned dependencies into `deps\`:

| Dependency | Source | Pin |
|---|---|---|
| Cycles | github.com/blender/cycles | `a456b761034dda42c32eef9f4aae0fa5a5c9f604` |
| Blender Windows libraries | projects.blender.org/blender/lib-windows_x64 | `60d6e96b917568278d400a4024c98da0fb777338` |
| OptiX headers | github.com/NVIDIA/optix-dev | `fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd` |
| CUDA 12.8 redistributables | developer.download.nvidia.com | SHA-256 in `scripts/prepare_cuda.py` |

Then it builds Cycles and the worker, then the plugin, and creates
`dist\Cyclex-<date>\` containing `Cyclex.xdl64`, `res\`, `worker\`, `licenses\`.
The first Cycles build compiles GPU kernels and takes a long time.

Partial runs: `powershell -File scripts\build.ps1 -Target Deps|Worker|Plugin`.

## Install

Close Cinema 4D, copy `dist\Cyclex-<date>\` into the Cinema 4D `plugins` folder
(replace an older Cyclex folder), start Cinema 4D. The plugin finds the worker in its own
`worker\` subfolder.

End-user guide (English / Russian): [docs/user/README.en.md](docs/user/README.en.md),
[docs/user/README.ru.md](docs/user/README.ru.md). It is copied into every package as
`README.en.md` / `README.ru.md`.

## macOS (Apple Silicon)

Requirements: macOS with Xcode (`xcode-select -s /Applications/Xcode.app`), CMake 3.30+,
Git + Git LFS, rsync, Maxon Cinema 4D C++ SDK 2026.3. Keep the repository outside iCloud/Dropbox.

1. `bash scripts/macos/preflight.sh` — read-only report of the machine/toolchain into `build/preflight/`.
2. Copy `.env.example` to `.env`, set `C4D_SDK_DIR` to the absolute SDK path.
3. Double-click `BUILD_ALL_macOS.command` (or `bash scripts/macos/build.sh all`).
   Downloads pinned Cycles and Blender `lib/macos_arm64` (`5a140a8ccc8c070221b1b06e2c6f89f136c5758d`),
   builds the worker (CPU + Metal, OpenImageDenoise) and the plugin, creates `dist/Cyclex-macos-<date>/`.
4. Close Cinema 4D, then `bash scripts/macos/install.sh 2026` (or `2027`). An existing
   `plugins/Cyclex` is moved to `build/backups/`.

Not on macOS yet: OpenVDB volumes, OpenSubdiv, CUDA/OptiX.

## Unit tests

```
cmake -S tests -B build/tests
cmake --build build/tests --config Release
ctest --test-dir build/tests -C Release
```

## License

GPL-3.0-or-later, see `LICENSE` and `licenses/README.md`.
