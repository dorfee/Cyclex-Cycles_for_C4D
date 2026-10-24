# Cinecycles: самостоятельная сборка на этом компьютере

Подготовлено 24 октября 2026 года для проекта `E:\VIBECODE\Cinecycles`.
Используются уже настроенные сборки: Cinema 4D SDK 2026.3 и Cycles с CPU/OptiX.
Это инструкция для существующего рабочего окружения, а не установка зависимостей на чистом ПК.

## Быстрый запуск

1. Открой в Проводнике `E:\VIBECODE\Cinecycles`.
2. При первом запуске дважды нажми `CHECK_BUILD_SETUP.bat`. Должно появиться `SETUP OK` и `Exit code: 0`. Этот файл только проверяет пути.
3. Дважды нажми **`BUILD_ALL.bat`**. Он последовательно соберёт плагин и worker в конфигурации Release, используя четыре параллельные задачи.
4. Дождись **`BUILD OK (All)`** и **`Exit code: 0`**. Окно останется открытым. Если написано `FAILED`, сборка не готова.
5. Скопируй из строки **`RESULT:`** путь к готовой папке и открой его в Проводнике. Дальнейшая замена описана ниже.

Запуск от администратора не требуется, если у твоей учётной записи есть обычный доступ на запись в проект. Папку с BAT-файлами и исходниками между запусками не перемещай: текущие CMake-кэши содержат абсолютные пути.

## Какие файлы запускать

| Файл в корне проекта | Действие |
| --- | --- |
| `BUILD_ALL.bat` | Плагин и worker. Рекомендуемый запуск для текущих изменений IPR. |
| `BUILD_PLUGIN.bat` | Только плагин и его ресурсы. |
| `BUILD_WORKER.bat` | Только `cinecycles_worker.exe`. |
| `CHECK_BUILD_SETUP.bat` | Проверка путей, CMake, MSBuild и настроенных сборок. Компиляцию не запускает. |

BAT-файлы вызывают общий сценарий `E:\VIBECODE\Cinecycles\tools\manual_build.ps1` через штатный Windows PowerShell. `ExecutionPolicy Bypass` применяется только к этому запуску, постоянная настройка Windows не меняется.

## Где результат и логи

Каждый успешный запуск создаёт отдельную папку:

```text
E:\VIBECODE\Cinecycles\build\manual\<дата-время>-all\
    build-info.json
    plugin\Cinecycles\Cinecycles.xdl64
    plugin\Cinecycles\res\...
    worker\cinecycles_worker.exe
```

Для отдельных запусков окончание имени будет `-plugin` или `-worker`; в них будет только выбранная часть.

Полные логи:

```text
E:\VIBECODE\Cinecycles\build\logs\manual\<дата-время>-all\plugin.log
E:\VIBECODE\Cinecycles\build\logs\manual\<дата-время>-all\worker.log
```

`build-info.json` содержит `complete: true`, состав пакета, SHA256 файлов и номер сборки плагина. `E:\VIBECODE\Cinecycles\build\manual\latest.json` указывает на последний **успешный** запуск. После неудачной сборки он продолжает указывать на предыдущий успешный результат — ориентируйся на итог текущего окна и его `RESULT:`.

При сборке плагина сценарий записывает в `plugin\source\build_version.h` уникальную метку вида **`local-20261024-153012-123`**. После установки она видна в заголовке Cinecycles Preview. Предыдущий заголовок сохраняется рядом с логом как `build_version.before.h`. Сборка только worker не меняет номер в заголовке окна плагина.

## Как поставить собранное для своей проверки

Сами BAT-файлы **только собирают и упаковывают**. Они не заменяют установленный плагин/worker, не запускают Cinema и не запускают рендер-тесты. Во время компиляции Cinema можно оставить открытой; перед заменой её нужно закрыть.

1. Убедись, что текущий запуск завершился `BUILD OK`, а в его `build-info.json` есть `complete: true`.
2. Закрой Cinema 4D обычным способом. В Диспетчере задач также не должно остаться `cinecycles_worker.exe`. Если он ещё завершается, дождись завершения.
3. Сохрани резервную копию текущей папки плагина и текущего worker **вне папки plugins**, например в новой папке `E:\VIBECODE\Cinecycles\build\backups\manual-<дата-время>`. Копии плагина внутри `plugins` могут загружаться вместе с основной версией.
4. Из успешного пакета скопируй содержимое `plugin\Cinecycles` в пользовательскую папку плагина:

   ```text
   C:\Users\Feodor\AppData\Roaming\Maxon\Maxon Cinema 4D 2027_C7F976AA\plugins\Cinecycles
   ```

   В ней должны оказаться `Cinecycles.xdl64` и папка `res`. При обновлении ресурсов используй целиком новую `res` из пакета вместо старой, предварительно сохранив резервную копию. Исходное имя файла компилятора `plugin.xdl64` сценарий уже преобразовал в нужное для установки имя `Cinecycles.xdl64`.

5. Из того же успешного пакета скопируй `worker\cinecycles_worker.exe` с заменой в:

   ```text
   E:\VIBECODE\Cinecycles\build\cycles-install\cinecycles_worker.exe
   ```

   Заменяется только EXE. Остальные DLL, ядра и ресурсы в `cycles-install` нужны для работы Cycles и остаются на месте. Вся папка `worker` из пакета сама по себе не является полным runtime Cycles.

6. Запусти Cinema 4D. Открой Cinecycles Preview и сверь метку `Build local-...` с `plugin_build_id` в `build-info.json`. Папка worker в IPR должна быть:

   ```text
   E:\VIBECODE\Cinecycles\build\cycles-install
   ```

Для текущих изменений общего клиента, трассировки плагина и worker используй `BUILD_ALL.bat` и обновляй обе части из одного пакета. При сборке одной части копируй только её. Папка `C:\Program Files\Maxon Cinema 4D 2027` в этой процедуре не используется.

## Точные команды, которые выполняют BAT-файлы

Общий сценарий вызывает следующие команды после проверки настроек:

```powershell
& 'C:\Program Files\CMake\bin\cmake.exe' --build 'E:\VIBECODE\Cinecycles\build\c4d2026' --config Release --target plugin --parallel 4
& 'C:\Program Files\CMake\bin\cmake.exe' --build 'E:\VIBECODE\Cinecycles\build\cycles-optix' --config Release --target cinecycles_worker --parallel 4
```

Если `cmake.exe` доступен в PATH, сценарий использует его и показывает фактический путь. Команды выше сами по себе не меняют номер сборки и не создают пакет с логами: для этого используй BAT-файлы или общий сценарий.

При нехватке памяти можно запустить сборку с двумя задачами в PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'E:\VIBECODE\Cinecycles\tools\manual_build.ps1' -Target All -Jobs 2
```

Проверка настройки без сборки:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'E:\VIBECODE\Cinecycles\tools\manual_build.ps1' -Target All -CheckOnly
```

## Проверенные пути окружения

| Что | Путь / значение |
| --- | --- |
| CMake | `C:\Program Files\CMake\bin\cmake.exe` |
| Компилятор | Visual Studio 2022 Build Tools, генератор `Visual Studio 17 2022`, x64 / v143 |
| MSBuild | `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe` |
| SDK | `E:\VIBECODE\Cinema_4D_CPP_SDK_2026_3_0` |
| SDK module list | `E:\VIBECODE\Cinecycles\CMakeUserPaths.txt` |
| Настроенная сборка плагина | `E:\VIBECODE\Cinecycles\build\c4d2026` |
| Исходники Cycles для сборки | `E:\VIBECODE\Cinecycles\build\deps\cycles-source` |
| Подключение worker к Cycles | `E:\VIBECODE\Cinecycles\worker\cmake-hook.cmake` |
| Настроенная сборка Cycles/worker | `E:\VIBECODE\Cinecycles\build\cycles-optix` |

Сырые результаты компилятора до упаковки:

```text
E:\VIBECODE\Cinecycles\build\c4d2026\bin\Release\plugins\plugin\plugin.xdl64
E:\VIBECODE\Cinecycles\build\cycles-optix\cinecycles-worker\Release\cinecycles_worker.exe
```

Новые BAT-файлы не запускают `tools\build_cycles.ps1` или `tools\build_worker.ps1`: старые сценарии могут сразу устанавливать runtime/worker. Для обычной повторной компиляции текущего проекта это не требуется.

## Если появилась ошибка

- `Required file not found` / отсутствует `CMakeCache.txt`: сборочная папка или зависимости перемещены/удалены. Этот комплект не восстанавливает окружение автоматически; сначала нужно вернуть настроенные пути или заново настроить соответствующую CMake-сборку.
- `Another Cinecycles manual build is running`: дождись завершения другого BAT. Общий сценарий предотвращает одновременную запись в один build-кэш. Не запускай параллельно и отдельные ручные команды CMake.
- `Build failed`: открой указанный `plugin.log` или `worker.log` и найди первую ошибку компилятора. Пакет без `build-info.json` с `complete: true` не готов к установке. Уже установленная версия не меняется.
- Старый номер в заголовке после установки: убедись, что заменён файл в пользовательской папке плагина, затем полностью перезапусти Cinema. Сборка в `build\c4d2026` сама по себе не заменяет загруженный плагин.
- Новая сборка ещё не означает ускорение IPR: на момент подготовки комплекта в исходниках находятся дополнительные диагностические метки; прямой mailbox/camera-only путь ещё не реализован.

Синтаксис сценария и доступность путей проверяются отдельно от компиляции. Успешная компиляция подтверждает сборку файлов, а поведение окна и рендера проверяется уже в Cinema.
