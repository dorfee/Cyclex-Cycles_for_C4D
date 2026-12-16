<p align="center">
  <img src="assets/branding/cyclex-v7-hd.jpg" alt="Cyclex" width="100%">
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a> · <b>简体中文</b>
</p>

<p align="center">
  <a href="https://github.com/dorfee/Cyclex-Cycles_for_C4D/releases"><b>⬇ 下载 Cyclex（发布版本）</b></a>
  ·
  <a href="https://boosty.to/dorfee"><b>♥ 支持项目（Boosty）</b></a>
  ·
  <a href="https://t.me/+qPszehV-rnNmNzZi"><b>✈ Telegram 群聊</b></a>
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=v-EJy0LoG8Q">
    <img src="assets/readme/video-preview.png" alt="Cyclex 视频预览" width="80%">
  </a>
  <br>
  <a href="https://www.youtube.com/watch?v=v-EJy0LoG8Q">▶ 在 YouTube 上观看 Cyclex 预览</a>
</p>

# Cyclex

适用于 Maxon Cinema 4D 2026.3 / 2027 的 Blender Cycles 渲染器（Windows；macOS arm64 位于 `macos` 分支）。
插件读取 Cinema 4D 场景，并将其发送给独立的工作进程（worker），该进程使用未经修改的 Cycles 引擎进行渲染
（Windows 上为 CUDA / OptiX，macOS 上为 CPU / Metal）。

## 目录结构

```
Cyclex/
├─ BUILD_ALL_RTX40.bat    完整构建，适用于 RTX 40xx（CUDA sm_89）：依赖 -> worker -> 插件 -> dist\ 打包
├─ BUILD_ALL_RTX30.bat    完整构建，适用于 RTX 30xx（CUDA sm_86）：相同流程，打包为 sm_86
├─ BUILD_ALL_RTX50.bat    完整构建，适用于 RTX 50xx（CUDA sm_120）：相同流程，打包为 sm_120
├─ BUILD_ALL_macOS.command  macOS 上的相同操作（在 Finder 中双击）
├─ .env.example           构建设置（复制为 .env）
├─ LICENSE                现行许可证（GPL-3.0-or-later）
├─ src/
│  ├─ plugin/             Cinema 4D 模块（C++20，Maxon SDK）：source/、res/、project/
│  ├─ worker/             cyclex_worker.exe — 原生 Cycles 会话，IPC 服务器
│  ├─ core/               进程/IPC 传输、mailbox、平台层（Windows/macOS）
│  └─ shared/             插件与 worker 共用的传输协议和数据契约
├─ tests/                 独立的 C++ 单元测试（不依赖 Cinema 4D 和 Cycles）
├─ scripts/               build.ps1、fetch_deps.ps1、prepare_cuda.py
│  └─ macos/              build.sh、install.sh、Install.command（供用户使用）、preflight.sh、common.sh
├─ licenses/              我们的许可证 + 第三方声明 + PROVENANCE.md
├─ docs/                  TODO.md（状态 + 工作队列）、ROADMAP.md、KNOWN_ISSUES.md、user/（英文和俄文用户指南）
├─ assets/branding/       Cyclex 标志（源文件）
└─ AGENTS.md, CLAUDE.md   AI 编码代理的规则
```

由构建生成，并被 git 忽略：`deps/`（第三方下载内容）、`build/`、`dist/`。

## 要求

- Windows 10/11 x64，NVIDIA GPU（CUDA 内核按架构预编译：`sm_89` 用于 RTX 40xx，通过 `BUILD_ALL_RTX40.bat`；
  `sm_86` 用于 RTX 30xx，通过 `BUILD_ALL_RTX30.bat`；`sm_120` 用于 RTX 50xx，通过 `BUILD_ALL_RTX50.bat`）
- Visual Studio 2022 或 Build Tools 2022，并安装“Desktop development with C++”（工具集 v143）
- CMake 3.30+、带 Git LFS 的 Git、Python 3.11+
- Maxon Cinema 4D C++ SDK 2026.3（从 Maxon 开发者网站下载）
- 用于依赖和 Cycles 构建的约 30 GB 可用磁盘空间

## 构建

1. 将 `.env.example` 复制为 `.env`，并设置 `C4D_SDK_DIR`。
2. 运行 `BUILD_ALL_RTX40.bat`（RTX 40xx）、`BUILD_ALL_RTX30.bat`（RTX 30xx）或 `BUILD_ALL_RTX50.bat`（RTX 50xx）。
   每个脚本只为其对应的架构构建打包；
   `.env` 中的 `CUDA_ARCH` 仅在直接运行 `scripts\build.ps1` 时使用。

首次运行会将固定版本的依赖下载到 `deps\`：

| 依赖 | 来源 | 固定版本 |
|---|---|---|
| Cycles | github.com/blender/cycles | `a456b761034dda42c32eef9f4aae0fa5a5c9f604` |
| Blender Windows 库 | projects.blender.org/blender/lib-windows_x64 | `60d6e96b917568278d400a4024c98da0fb777338` |
| OptiX 头文件 | github.com/NVIDIA/optix-dev | `fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd` |
| CUDA 12.8 再发行组件 | developer.download.nvidia.com | `scripts/prepare_cuda.py` 中的 SHA-256 |

之后会构建 Cycles 和 worker，再构建插件，并创建
`dist\Cyclex-<date>-win-<gpu>-<arch>\`（例如 `dist\Cyclex-2026.12.03-1530-win-rtx40-sm_89\`），
其中包含 `Cyclex.xdl64`、`res\`、`worker\`、`licenses\`。该包仅包含
其架构对应的 CUDA 内核。
首次构建 Cycles 时需要编译 GPU 内核，耗时较长。

> **注意 — `WITH_CYCLES_NATIVE_ONLY=ON`。** `scripts/build.ps1` 仍使用此选项配置 Cycles，
> Cycles 将其标记为“仅供开发使用”。使用 MSVC 时只构建基线 CPU 内核（不包含单独的 SSE4.2/AVX2 内核）：
> 打包文件可在任何 x64 CPU 上运行，但 CPU 渲染比发布版本慢。
> 公开发布前请决定是否关闭此选项
> （届时需重新构建 Cycles 的 CPU 部分）。

部分构建：`powershell -File scripts\build.ps1 -Target Deps|Worker|Plugin`。

## 安装

关闭 Cinema 4D，将对应的 `dist\Cyclex-<date>-win-<gpu>-<arch>\`（RTX 40 或 RTX 30 包）复制到 Cinema 4D 的 `plugins` 文件夹中
（替换旧的 Cyclex 文件夹），然后启动 Cinema 4D。插件会在其自身的
`worker\` 子文件夹中查找 worker。

用户指南目前提供英文和俄文版本：[docs/user/README.en.md](docs/user/README.en.md)、
[docs/user/README.ru.md](docs/user/README.ru.md)。每个打包文件中都会附带该指南，文件名为
`README.en.md` / `README.ru.md`。

## macOS（Apple Silicon）

要求：安装 Xcode 的 macOS（`xcode-select -s /Applications/Xcode.app`）、CMake 3.30+、
Git + Git LFS、rsync、Maxon Cinema 4D C++ SDK 2026.3。请将仓库放在 iCloud/Dropbox 之外。

1. `bash scripts/macos/preflight.sh` — 只读检查，将机器和工具链报告写入 `build/preflight/`。
2. 将 `.env.example` 复制为 `.env`，并将 `C4D_SDK_DIR` 设置为 SDK 的绝对路径。
3. 双击 `BUILD_ALL_macOS.command`（或运行 `bash scripts/macos/build.sh all`）。
   将下载固定版本的 Cycles 和 Blender `lib/macos_arm64`（`5a140a8ccc8c070221b1b06e2c6f89f136c5758d`），
   构建 worker（CPU + Metal，OpenImageDenoise）和插件（最低 macOS 14），并创建
   `dist/Cyclex-macos-<date>/` 和 `dist/Cyclex-macos-<date>.zip`（插件文件夹 `Cyclex/` + `Install.command`）；`dist/` 中旧的解压包会被删除，所有 `.zip` 都会保留。
4. 关闭 Cinema 4D，然后运行 `bash scripts/macos/install.sh 2026`（或 `2027`）。已有的
   `plugins/Cyclex` 会被移动到 `build/backups/`。

### 在任意 Mac 上安装（Apple Silicon，macOS 14+）

插件是自包含的：worker 位于插件内部（`Cyclex/worker/`），与 Windows 相同，按 `Cyclex.xlib` 的相对位置查找，
不依赖特定机器的路径。不支持 Intel Mac。二进制文件尚未签名和公证，因此需要移除下载隔离标记。

1. 关闭 Cinema 4D（如果这台 Mac 上从未运行过，请先运行一次）。
2. 解压 `Cyclex-macos-<date>.zip`。
3. 在终端中运行：`xattr -dr com.apple.quarantine <路径>/Cyclex-macos-<date>`，否则 macOS 会阻止
   `Install.command` 和未签名的 worker。
4. 双击 `Install.command`：将 `Cyclex/` 复制到
   `~/Library/Preferences/Maxon/Maxon Cinema 4D <版本>_<id>/plugins/Cyclex`；如有多个 Cinema 4D 会询问安装到哪一个；
   旧的 `plugins/Cyclex` 会移到 `plugins` 旁边，命名为 `Cyclex-backup-<日期>`，并再次移除已安装副本的隔离标记。
5. 启动 Cinema 4D，在渲染设置中选择 **Cyclex**。

手动安装：将 `Cyclex` 文件夹复制到 Cinema 4D 的 `plugins` 文件夹（偏好设置 → *打开偏好设置文件夹…*），
然后运行 `xattr -dr com.apple.quarantine <偏好设置文件夹>/plugins/Cyclex`。

macOS 暂不支持：OpenVDB 体积、OpenSubdiv、CUDA/OptiX。

## 单元测试

```
cmake -S tests -B build/tests
cmake --build build/tests --config Release
ctest --test-dir build/tests -C Release
```

## 许可证

GPL-3.0-or-later，参见 `LICENSE` 和 `licenses/README.md`。
