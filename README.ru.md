<p align="center">
  <img src="assets/branding/cyclex-v7-hd.jpg" alt="Cyclex" width="100%">
</p>

<p align="center">
  <a href="README.md">English</a> · <b>Русский</b> · <a href="README.zh-CN.md">简体中文</a>
</p>

<p align="center">
  <a href="https://github.com/dorfee/Cyclex-Cycles_for_C4D/releases"><b>⬇ Скачать Cyclex (релизы)</b></a>
  ·
  <a href="https://boosty.to/dorfee"><b>♥ Поддержать проект (Boosty)</b></a>
  ·
  <a href="https://t.me/+qPszehV-rnNmNzZi"><b>✈ Чат в Telegram</b></a>
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=v-EJy0LoG8Q">
    <img src="assets/readme/video-preview.png" alt="Видео-превью Cyclex" width="80%">
  </a>
  <br>
  <a href="https://www.youtube.com/watch?v=v-EJy0LoG8Q">▶ Смотреть превью Cyclex на YouTube</a>
</p>

# Cyclex

Рендерер Blender Cycles для Maxon Cinema 4D 2026.3 / 2027 (Windows; macOS arm64 на ветке `macos`).
Плагин читает сцену Cinema 4D и передаёт её отдельному процессу-воркеру, который рендерит
немодифицированным движком Cycles (CUDA / OptiX на Windows, CPU / Metal на macOS).

## Структура папок

```
Cyclex/
├─ BUILD_ALL_RTX40.bat    полная сборка для RTX 40xx (CUDA sm_89): зависимости -> воркер -> плагин -> пакет dist\
├─ BUILD_ALL_RTX30.bat    полная сборка для RTX 30xx (CUDA sm_86): то же, пакет для sm_86
├─ BUILD_ALL_RTX50.bat    полная сборка для RTX 50xx (CUDA sm_120): то же, пакет для sm_120
├─ BUILD_ALL_macOS.command  то же на macOS (двойной клик в Finder)
├─ .env.example           настройки сборки (скопировать в .env)
├─ LICENSE                действующая лицензия (GPL-3.0-or-later)
├─ src/
│  ├─ plugin/             модуль Cinema 4D (C++20, Maxon SDK): source/, res/, project/
│  ├─ worker/             cyclex_worker.exe — нативная сессия Cycles, IPC-сервер
│  ├─ core/               транспорт процессов/IPC, mailbox, платформенный слой (Windows/macOS)
│  └─ shared/             протокол передачи и контракты данных для плагина и воркера
├─ tests/                 автономные C++ unit-тесты (без Cinema 4D и Cycles)
├─ scripts/               build.ps1, fetch_deps.ps1, prepare_cuda.py
│  └─ macos/              build.sh, install.sh, Install.command (для пользователей), preflight.sh, common.sh
├─ licenses/              наши лицензии + уведомления сторонних компонентов + PROVENANCE.md
├─ docs/                  TODO.md (состояние + очередь работ), ROADMAP.md, KNOWN_ISSUES.md, user/ (руководство пользователя EN + RU)
├─ assets/branding/       логотипы Cyclex (исходники)
└─ AGENTS.md, CLAUDE.md   правила для ИИ-агентов, пишущих код
```

Создаётся сборкой и игнорируется git: `deps/` (загрузки сторонних зависимостей), `build/`, `dist/`.

## Требования

- Windows 10/11 x64, видеокарта NVIDIA (ядра CUDA предкомпилируются для каждой архитектуры: `sm_89` для RTX 40xx
  через `BUILD_ALL_RTX40.bat`, `sm_86` для RTX 30xx через `BUILD_ALL_RTX30.bat`, `sm_120` для RTX 50xx через `BUILD_ALL_RTX50.bat`)
- Visual Studio 2022 или Build Tools 2022 с компонентом «Desktop development with C++» (набор инструментов v143)
- CMake 3.30+, Git с Git LFS, Python 3.11+
- Maxon Cinema 4D C++ SDK 2026.3 (скачивается с сайта разработчиков Maxon)
- ~30 ГБ свободного места на диске для зависимостей и сборки Cycles

## Сборка

1. Скопируйте `.env.example` в `.env` и укажите `C4D_SDK_DIR`.
2. Запустите `BUILD_ALL_RTX40.bat` (RTX 40xx), `BUILD_ALL_RTX30.bat` (RTX 30xx) или `BUILD_ALL_RTX50.bat` (RTX 50xx).
   Каждый собирает пакет только для своей архитектуры;
   `CUDA_ARCH` в `.env` используется только при прямом запуске `scripts\build.ps1`.

При первом запуске закреплённые зависимости скачиваются в `deps\`:

| Зависимость | Источник | Фиксация версии |
|---|---|---|
| Cycles | github.com/blender/cycles | `a456b761034dda42c32eef9f4aae0fa5a5c9f604` |
| Библиотеки Blender для Windows | projects.blender.org/blender/lib-windows_x64 | `60d6e96b917568278d400a4024c98da0fb777338` |
| Заголовки OptiX | github.com/NVIDIA/optix-dev | `fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd` |
| Распространяемые файлы CUDA 12.8 | developer.download.nvidia.com | SHA-256 в `scripts/prepare_cuda.py` |

Затем собираются Cycles и воркер, после них плагин, и создаётся
`dist\Cyclex-<date>-win-<gpu>-<arch>\` (например, `dist\Cyclex-2026.12.03-1530-win-rtx40-sm_89\`),
содержащий `Cyclex.xdl64`, `res\`, `worker\`, `licenses\`. Пакет содержит только CUDA-ядро
своей архитектуры.
Первая сборка Cycles компилирует ядра GPU и занимает много времени.

> **Примечание — `WITH_CYCLES_NATIVE_ONLY=ON`.** `scripts/build.ps1` по-прежнему настраивает Cycles с этой опцией,
> которую Cycles помечает как «только для разработки». При MSVC собирается только базовое CPU-ядро
> (без отдельных ядер SSE4.2/AVX2): пакеты работают на любом x64 CPU, но рендеринг на CPU медленнее,
> чем в релизной сборке. Решите до публичного релиза, отключать ли эту опцию
> (тогда CPU-часть Cycles пересобирается).

Частичные сборки: `powershell -File scripts\build.ps1 -Target Deps|Worker|Plugin`.

## Установка

Закройте Cinema 4D, скопируйте подходящий пакет `dist\Cyclex-<date>-win-<gpu>-<arch>\` (RTX 40 или RTX 30) в папку `plugins` Cinema 4D
(замените более старую папку Cyclex), запустите Cinema 4D. Плагин находит воркер в своей
подпапке `worker\`.

Руководство пользователя (английский / русский): [docs/user/README.en.md](docs/user/README.en.md),
[docs/user/README.ru.md](docs/user/README.ru.md). Оно копируется в каждый пакет как
`README.en.md` / `README.ru.md`.

## macOS (Apple Silicon)

Требования: macOS с Xcode (`xcode-select -s /Applications/Xcode.app`), CMake 3.30+,
Git + Git LFS, rsync, Maxon Cinema 4D C++ SDK 2026.3. Храните репозиторий вне iCloud/Dropbox.

1. `bash scripts/macos/preflight.sh` — отчёт о машине и тулчейне только для чтения, сохраняется в `build/preflight/`.
2. Скопируйте `.env.example` в `.env` и укажите в `C4D_SDK_DIR` абсолютный путь к SDK.
3. Дважды щёлкните `BUILD_ALL_macOS.command` (или выполните `bash scripts/macos/build.sh all`).
   Скачиваются закреплённые Cycles и Blender `lib/macos_arm64` (`5a140a8ccc8c070221b1b06e2c6f89f136c5758d`),
   собираются воркер (CPU + Metal, OpenImageDenoise) и плагин (минимум macOS 14), создаются
   `dist/Cyclex-macos-<date>/` и `dist/Cyclex-macos-<date>.zip` (папка плагина `Cyclex/` + `Install.command`); старые распакованные пакеты в `dist/` удаляются, все `.zip` остаются.
4. Закройте Cinema 4D, затем выполните `bash scripts/macos/install.sh 2026` (или `2027`). Существующая
   `plugins/Cyclex` перемещается в `build/backups/`.

### Установка на любой Mac (Apple Silicon, macOS 14+)

Плагин самодостаточен: воркер лежит внутри него (`Cyclex/worker/`), как на Windows, и находится
относительно `Cyclex.xlib` — без путей конкретной машины. Mac на Intel не поддерживаются.
Бинарники пока не подписаны и не нотаризованы, поэтому карантин загрузки нужно снять.

1. Закройте Cinema 4D (если на этом Mac она ещё не запускалась — запустите один раз).
2. Распакуйте `Cyclex-macos-<date>.zip`.
3. В Терминале: `xattr -dr com.apple.quarantine <путь>/Cyclex-macos-<date>` — иначе macOS заблокирует
   `Install.command` и неподписанный воркер.
4. Дважды щёлкните `Install.command`: копирует `Cyclex/` в
   `~/Library/Preferences/Maxon/Maxon Cinema 4D <версия>_<id>/plugins/Cyclex`, спрашивает, в какую
   Cinema 4D ставить, если их несколько, переносит старый `plugins/Cyclex` рядом с `plugins` как
   `Cyclex-backup-<дата>` и ещё раз снимает карантин с установленной копии.
5. Запустите Cinema 4D и выберите **Cyclex** в настройках рендера.

Вручную: скопируйте папку `Cyclex` в папку `plugins` Cinema 4D (Настройки → *Открыть папку настроек…*),
затем `xattr -dr com.apple.quarantine <папка настроек>/plugins/Cyclex`.

Пока не поддерживаются на macOS: тома OpenVDB, OpenSubdiv, CUDA/OptiX.

## Unit-тесты

```
cmake -S tests -B build/tests
cmake --build build/tests --config Release
ctest --test-dir build/tests -C Release
```

## Лицензия

GPL-3.0-or-later, см. `LICENSE` и `licenses/README.md`.
