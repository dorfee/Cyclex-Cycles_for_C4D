# Native Cycles worker: первый кадр через IPC

> 2026-10-25: PLAN-15 foundation restores the preserved .13 worker/client source.
> No new worker build or installation has happened. Installed .14 binaries remain
> unchanged and were rejected by host testing. Camera/delta IPC and SceneAppliedACK
> are pending; see docs/PLAN-15.md and docs/PLAN-15-CHECKPOINT-1.md.

Собственный `cinecycles_worker.exe` линкуется с закреплённым Cycles, создаёт
`Session` и получает Combined через `OutputDriver`. Это не оболочка над
`cycles.exe`. Сборка не изменяет upstream: внешний CMake hook добавляет target
в существующую конфигурацию `build/cycles-optix`.

## Сборка и проверка

После подготовленной GPU-сборки (`tools/build_cycles.ps1`):

```powershell
./tools/build_worker.ps1
py -3 tools/test_worker.py --output-dir build/logs/worker-ipc/<new-run-name>
```

Папка проверки должна быть новой. Исполняемый файл устанавливается рядом с
библиотеками и kernels в `build/cycles-install`. Скрипт теста использует
`third_party/cycles/examples/scene_monkey.xml` и связанные ресурсы только для
чтения. Вручную worker запускается доверенным клиентом с аргументами
`--pipe <unique-name> --resources <cycles-install> --scene <test-scene.xml>`.

Контракты: `docs/adr/0001-worker-ipc-contract.md`,
`docs/adr/0002-worker-first-frame.md` и `docs/adr/0003-minimal-scene-snapshot.md`.
Поддерживается сериализованный снимок: perspective camera, mesh с transform,
Diffuse BSDF и point light. Тестовый XML-путь сохранён для проверки совместимости.
Начальная реализация допускает один рендер
на соединение. Клиент получает immutable mapping RGBA32F и завершает чтение
перед STOP. Для следующего рендера запускается новый worker.

Тесты выполняют CPU/OptiX-рендер, чтение полного кадра и проверку неизменности,
освобождение mapping, отмену/STOP/разрыв соединения во время рендера, повторный
запуск, проверку ревизии и отказ на неправильные размеры/устройство/handshake.
Логи, сырые линейные `.rgba32f`, обзорные PNG и `result.json` сохраняются в
папке запуска. PNG использует тестовый exposure/tone mapping, не OCIO документа.

Адаптер сцены C4D и вывод VPBuffer уже скомпилированы, но не проверены в host. Ещё не реализованы независимые mesh/material, расширенные теги, UV/текстуры,
дельты, progress events, pause/resume,
прогрессивная публикация кадров, Qt-IPR и Picture Viewer. `pass_buffer.*` пока
остаётся отдельно проверяемым компонентом; новый full-frame OutputDriver не
выдавать за интеграцию этого аккумулятора. Доступность GPU не подменяется CPU.

До поставки нужны явная проверка ACL/идентичности клиента и ограничение времени
зависшего драйвера со стороны родительского процесса. Тестовый клиент имеет
deadline и при провале убивает только запущенный им worker.

## Progressive extension

ADR0005 adds negotiated progressive frames through the existing Cycles OutputDriver and linked CCSycles PassBuffer. Build side by side: `tools/build_worker.ps1 -ExecutableName cinecycles_worker_progressive.exe`. Old clients retain final-only output. Standalone tests: `tests/worker/test_progressive.py --output-dir <new-folder>` and native client with fourth argument `cinecycles_worker_progressive.exe`. Active cinecycles_worker.exe is not automatically replaced by the side-by-side command. Host UI streaming remains unverified.
