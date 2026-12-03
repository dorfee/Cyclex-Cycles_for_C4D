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
</p>

# Cyclex

适用于 Maxon Cinema 4D 2026.3 / 2027 的 Blender Cycles 渲染器（Windows；macOS arm64 位于 `macos` 分支）。
插件读取 Cinema 4D 场景，并将其发送给独立的工作进程（worker），该进程使用未经修改的 Cycles 引擎进行渲染
（Windows 上为 CUDA / OptiX，macOS 上为 CPU / Metal）。

## 目录结构

```
Cyclex/
├─ BUILD_ALL.bat          完整构建：依赖 -> worker -> 插件 -> dist\ 打包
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
│  └─ macos/              build.sh、install.sh、preflight.sh、common.sh
├─ licenses/              我们的许可证 + 第三方声明 + PROVENANCE.md
├─ docs/                  TODO.md（状态 + 工作队列）、ROADMAP.md、KNOWN_ISSUES.md、user/（英文和俄文用户指南）
├─ assets/branding/       Cyclex 标志（源文件）
└─ AGENTS.md, CLAUDE.md   AI 编码代理的规则
```

由构建生成，并被 git 忽略：`deps/`（第三方下载内容）、`build/`、`dist/`。

## 要求

- Windows 10/11 x64，NVIDIA GPU（CUDA 内核针对 `CUDA_ARCH` 预编译，默认 `sm_89`）
- Visual Studio 2022 或 Build Tools 2022，并安装“Desktop development with C++”（工具集 v143）
- CMake 3.30+、带 Git LFS 的 Git、Python 3.11+
- Maxon Cinema 4D C++ SDK 2026.3（从 Maxon 开发者网站下载）
- 用于依赖和 Cycles 构建的约 30 GB 可用磁盘空间

## 构建

1. 将 `.env.example` 复制为 `.env`，并设置 `C4D_SDK_DIR`（以及适合您显卡的 `CUDA_ARCH`）。
2. 运行 `BUILD_ALL.bat`。

首次运行会将固定版本的依赖下载到 `deps\`：

| 依赖 | 来源 | 固定版本 |
|---|---|---|
| Cycles | github.com/blender/cycles | `a456b761034dda42c32eef9f4aae0fa5a5c9f604` |
| Blender Windows 库 | projects.blender.org/blender/lib-windows_x64 | `60d6e96b917568278d400a4024c98da0fb777338` |
| OptiX 头文件 | github.com/NVIDIA/optix-dev | `fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd` |
| CUDA 12.8 再发行组件 | developer.download.nvidia.com | `scripts/prepare_cuda.py` 中的 SHA-256 |

之后会构建 Cycles 和 worker，再构建插件，并创建 `dist\Cyclex-<date>\`，其中包含
`Cyclex.xdl64`、`res\`、`worker\`、`licenses\`。
首次构建 Cycles 时需要编译 GPU 内核，耗时较长。

部分构建：`powershell -File scripts\build.ps1 -Target Deps|Worker|Plugin`。

## 安装

关闭 Cinema 4D，将 `dist\Cyclex-<date>\` 复制到 Cinema 4D 的 `plugins` 文件夹中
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
   构建 worker（CPU + Metal，OpenImageDenoise）和插件，并创建 `dist/Cyclex-macos-<date>/`。
4. 关闭 Cinema 4D，然后运行 `bash scripts/macos/install.sh 2026`（或 `2027`）。已有的
   `plugins/Cyclex` 会被移动到 `build/backups/`。

macOS 暂不支持：OpenVDB 体积、OpenSubdiv、CUDA/OptiX。

## 单元测试

```
cmake -S tests -B build/tests
cmake --build build/tests --config Release
ctest --test-dir build/tests -C Release
```

## 许可证

GPL-3.0-or-later，参见 `LICENSE` 和 `licenses/README.md`。
