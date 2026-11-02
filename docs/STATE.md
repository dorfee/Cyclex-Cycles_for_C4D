## 2026-11-02 — Cyclex authoring: source-only

Prepared native Image Texture drop registration, Cyclex built-in category and
visible interface rename (Cyclex / Cycles (Blender)). Existing IDs/paths/wire
and .47 fixes retained. No build/install/Cinema/worker/tests were run.
[Checkpoint and acceptance](CYCLEX_AUTHORING_CHECKPOINT.md).

## 2026-11-01 — .47 собрана и установлена

Plugin `2026.11.01.47-particles-fix` и worker `2026.11.01.worker-particles-v1`
собраны Release exit0 с первой попытки. Сверены 22 runtime-файла, заменены 5;
предыдущая .46.1/worker .46 сохранены для отката. Тесты и приложения не запускались.
[Отчёт, хэши и откат](BUILD_2026_11_01_47.md).

## 2026-11-01 — PLAN-17: исправления ревью, только исходники

Исправлены PointCloud buffer/type ошибки, Normal Map, particle capture/дельты,
назначение/visibility, tombstone/ACK и согласование capability bit31.
Незавершённые режимы и User Data явно отклоняются; NodeSpace Particle Material
остаётся открытым. Сборка/тесты/запуски не выполнялись, установка .46.1 сохранена.
[Объём, контракт, ограничения](PARTICLES_REVIEW_FIXES_2026_11_01.md).

## 2026-10-31 — .46.1 собрана и установлена

По команде пользователя установлен `2026.10.31.46.1-capture-cubic`: Final resource
retry/classification/paths и SDK Cubic UV adapter. Release exit0, 2
попытки; заменена одна DLL, сверены 22 runtime-файла.
Worker .46 не менялся. Резервная .46: `E:\VIBECODE\Cinecycles\build\backups\20261031-222821-before461-capture-cubic`.
Тесты/Cinema/worker/render не запускались. [Отчёт/хэши](BUILD_2026_10_31_46_1.md).

## 2026-10-31 — .46.1 capture/Cubic prepared, not built

Typed read-only MCP confirmed Funny Face cy.c4d Arm1 -> Wood, Cubic=3, effective
ProjectionPending=2 causing worker magenta. Prepared SDK GenerateUVW private-map
adapter plus Final pending-root retry/classification and entity/path diagnostics.
The exact pending root from the earlier Final failure is unknown because .46 omitted
its identity. Installed .46 is unchanged; no build/test/render/install occurred.
[Evidence, changes and limits](FUNNY_FACE46_CAPTURE_CUBIC.md).

## 2026-10-31 — .46 собрана и установлена

По команде пользователя plugin `2026.10.31.46-render-settings-net` и worker
`2026.10.31.worker-render-settings-net` собраны Release и заменены вместе с изменёнными ресурсами.
Обе сборки exit 0; сверено 22 runtime-файлов, заменено
4. Плоский путь `plugins/Cinecycles/Cinecycles.xdl64`.
Предыдущая .45 сохранена: `E:\VIBECODE\Cinecycles\build\backups\20261031-214040-before46-render-settings`. Cinema/worker, тесты, IPR, Picture
Viewer и Team Render не запускались; runtime-поддержка не подтверждена.
[Отчёт, хэши и ограничения](BUILD_2026_10_31_46.md).

# Состояние Cinecycles

## 2026-10-31 — .45: второй hang, подтверждена host exception

Сохранены native crash dump13:34:24 и живые stack/module dumps Cinema41384/
worker59012. IsHungAppWindow подтверждает Main/Asset Browser hung, несмотря
на sandbox Responding=true. Native exception c0000005 execute@0, thread2560,
return tool_system+ce8ed, далее c4d_assetbrowser; Cinecycles в fault stack нет,
косвенная причина не исключена. UI затем завис в crashhandler/message-loop.
Worker rev177 wait вернулся/render joined: иной эпизод, не прежний wait-hang.
Trigger/asset уточняется. Код/сборки/тесты/рендер/завершение от агента не выполнялись.
[Доказательства/пределы](HANG_2026_10_31_45_HOST_CRASH.md).


## 2026-10-31 — .45: сообщение о зависании, read-only разбор

На момент проверки Cinema41384/MCP отвечают, worker отсутствует. Последний
worker59252: rev3 frames1/3/5, User Stop, Cancel → session_wait_begin без return;
host cleanup/controls ready спустя~3.06s. Рядом nvlddmkm153; TDR/root cause
не доказаны. Найден пробел: JSON dump .45 только после done/join, hang wait
его обходит. P0: cached partial snapshot до exit + явные Cleanup terminate events.
Массовый material delta102graphs/6490ops отдельно требует причины. Логи сохранены.
Код/сборки/установка/тесты/рендеры/Stop/kill от агента не выполнялись.
[Факты/пределы/TODO](HANG_2026_10_31_45.md).


## 2026-10-31 — .45 собрана и установлена: plugin + worker

По явной команде пользователя установлены `2026.10.31.45-device-diagnostics` и
`2026.10.31.worker-device-diagnostics`. Release plugin/worker exit0; попыток
1/1, итоговых C/LNK warnings
0/0. Сверены 22
runtime-файлов; заменены DLL+worker, flat one DLL. .44 сохранена для отката.
P0 диагностика/first-error и modeless converter/3Result включены. Причина CUDA
не объявляется исправленной. Тестов/Cinema/worker/IPR/render/UI/NVML sampling
не запускали; визуальная приёмка пользователя. [Хэши/логи/откат](BUILD_2026_10_31_45.md).


## 2026-10-31 — та же .45: converter modeless panel / три Result

Подготовлены штатные ASYNC GeDialog + RestoreLayout и радиогруппы Target,
Materials, Result. Graph inside source без новых карточек, Copies only без
изменения тегов, Copies+reassign только для готовых результатов. Единый Undo;
источник берётся из активного документа при нажатии; images-only source skip
вместо скрытой копии. Existing Cycles graphs не перезаписываются.
P0 .45 сохранён; всё только в исходниках, сборок/запусков/установки нет.
[Реализация/непройденная приёмка](CONVERTER45_PANEL.md).


## 2026-10-31 — .45 P0 CUDA: исходники диагностики и fail-closed

Кандидат plugin45-device-diagnostics + независимый worker-device-diagnostics:
кольцо128/last20, NVML driver/device-wide VRAM before/after, Cancel/wait/join/
delta/reset/ACK milestones, Temp JSON, первая ошибка и Reload без auto restart.
Протокол1/Error1024 сохранён; полная структура в JSON. Не собраны/не установлены/
не запущены, установленная .44 остаётся. Причина CUDA не устранена.
Старый worker56948: сбой rev265 включает mesh/2assignments/2metadata, не доказанно
light-only. Windows nvlddmkm153 два рядом, TDR/sharing не доказаны.
[Подготовка/факты](CUDA45_DIAGNOSTICS.md), [отдельные будущие запуски](CUDA45_RUN_PLAN.md).


## 2026-10-31 — смена фокуса: CC viewport сразу, CUDA44 P0

Пользователь принимает чёрный RS-only viewport при Cycles; убрать этот сценарий
из активной приёмки, V1a/V1/bridge не развивать ради него. Фокус: первая загрузка
CC текстур, цвет IPR, Corn Plant MissingUv. Новый P0: CUDA illegal address
copy_from_device/integrator_shade_surface/integrator_sorted_paths_array/prefix_sum,
Untitled3 epoch10. Info света/повторы Mat не доказывают причину. CUDA и Feedback
повторы записаны; код/сборки/запуски не менялись. [Очередь и факты](CUDA44_PRIORITIES_2026_10_31.md).

## 2026-10-31 — .44: пользовательские наблюдения, проверки отложены

RS/RS viewport10/10; Cinecycles IPR похож, но часть объектов высветлена.
Cycles/RS viewport чёрный. Cycles/CC: текстуры хорошие, но появились лишь после
добавления другой геометрии/материалов. Hydrangea по цвету выглядит нормальной.
Corn Plant magenta: журнал указывает MissingUv в Cloner leaf bindings; причина
потери UV ещё не установлена. Gamma2,2 — гипотеза по виду. Только MCP getters/
чтение лога, без изменений кода/сцены и новых запусков. [Наблюдения/TODO](OBSERVATIONS_2026_10_31_44.md).

## 2026-10-31 — .44 собрана и установлена

По прямой команде пользователя установлена DLL `2026.10.31.44-material-links-v1a`,
Release exit0, попыток 2; итоговых C/LNK warnings 0.
Сверен 21 runtime-файл, заменена1 DLL; worker/resources/ini прежние,
плоская установка. .43 сохранена для отката. Включены material wire retention,
reconvert-to-copies и не запущенная V1a boundary command. Sprite/RaySwitch
остаются приближениями. Тестов/Cinema/worker/IPR/V0/V1a/render не запускали.
Визуальное восстановление материалов/viewport ещё не подтверждено.
[Отчёт/хэши/откат](BUILD_2026_10_31_44.md).

## 2026-10-31 — .44 source: связи изображений и V1a boundary candidate

MCP после conversion: 9 Hydrangea flower/leaf CC-графов имеют6/7 images и0
шейдинговых Surface wires; 3 branch/trunk подключены, исходные RS-графы сохранены.
Подготовлены общий wrapper/one-input reader, подписанные identity пропуски,
retained цепочки неоднозначных входов и явная reconvert-to-copies опция.
Sprite opacity/front Ray Switch — маркированные приближения, не полная поддержка.
V1a command проверяет публичный RS exchange на detached material copy, без
provider execution. Не собрана/не установлена/не запущена; установленная .43
и worker прежние. [Изменения, ограничения и приёмка](MATERIAL_LINKS44_CHECKPOINT.md).

## 2026-10-31 — один разрешённый V0 запуск: нет вызовов нашего exchange

Untitled 2/Cinecycles, 12 RS-only Hydrangea материалов; Cinecycles/RS exchange
классы зарегистрированы. 60 015 мс, все callback-счётчики 0. Глобальный Node Space
в begin оставался RS, B/C-контроля нет; причина чёрного viewport не доказана.
Отдельно подтверждён пропуск Sprite -> Ray Switch -> OpenPBR общим reader IPR.
V0 полная матрица/V1/bridge и оба визуальных исправления остаются открытыми.
Сборки/установки/рендера не было; исходники без нового патча.
[Факты, сохранённый журнал и TODO](VIEWPORT_V0_RUNTIME_2026_10_31.md).

## 2026-10-31 — .43 V0 собрана и установлена

По прямой команде пользователя собрана DLL `2026.10.31.43-viewport-v0`, Release
exit0 после4 попыток/исправлений SDK типов. Установлена одна DLL, сверены21
runtime-файлов; worker/ресурсы/ini не менялись. Резерв .42 сохранён, layout плоский.
Transform43 source guard сохранён. Нет тестов, запуска Cinema/worker/IPR/V0.
V0 готова к пользовательскому наблюдению; V1/bridge ждут его результатов.
[Отчёт, хэши и откат](BUILD_2026_10_31_43.md).

## 2026-10-31 — viewport V0 source instrumentation; V1/bridge gated

User-approved revision replaces premature auto-bridge. MCP confirms twelve
Hydrangea materials lack CC graph (HasSpace=false/GetGraph Invalid Space); RS end
paths exist, default black color still unproven. Prepared optional read-only V0
command/60s bounded passive hooks via existing deferred Feedback. Candidate
`2026.10.31.43-viewport-v0` retains transform43; worker/protocol/assets unchanged.
No new build/install/test/host/preview launch or scene mutation. V0 runtime evidence
required before V1 delegation and conditional bridge. Last confirmed install .42.
[Implementation and limits](VIEWPORT_V0_CHECKPOINT.md).

## 2026-10-30 — .42 reaches worker; invalid Object matrix, .43 source guard

Social_v7cy epoch9: asset fallback works at reader boundary; worker identity/
handshake succeeds, then Object359 field1 is rejected (printed zero basis).
MCP frame89 read198 source/cache nodes; none singular, exact offender not found.
Source candidate .43 reuses shared Float32 validation before Surface export,
retires only invalid surface and logs path/entity/frame/matrix; valid reappearance
recaptures full state. Resource wait completion no longer says image ready.
Installed .42 unchanged; no build/test/render or time/cache evaluation performed.
[Evidence, limits and acceptance](TRANSFORM43_CHECKPOINT.md).


## 2026-10-30 — .42 собрана и установлена, пользовательская приёмка впереди

Прямая команда пользователя разрешила сборку/замену, 2027 выключена; работающая
2024 оставлена в покое. Release DLL exit0 (2 попытки, исправлены два SDK DescID),
worker exit0 (1). Обновлена пара: plugin `2026.10.30.42-materials-assets-l0`, worker
`2026.10.30.worker-materials-flat-l0`. Сверены 22 runtime-файла, заменены2;
плоская установка без вложенной папки, .41 сохранена для отката. Тестов/host/IPR/
render не запускали. Проверка Social_v7, Office и новых возможностей — пользователю.
[Отчёт/хэши/откат](BUILD_2026_10_30_42.md).


## 2026-10-30 — missing LENS_IMG asset no longer blocks capture (source)

MCP подтвердил отсутствие file_3bb2f80ecccebc51 в доступном asset repository;
нормализация PSD URL воспроизводит epoch6 No asset found. У LENS_IMG есть RS/CC
spaces. Подготовлен SDK preflight lookup и per-input fallback собственных CC
Image Texture: warning/URL/node, остальные входы сохраняются, восстановление
предусмотрено существующим retry. Ошибки памяти/состояния/протокола не скрываются.
Candidate plugin `2026.10.30.42-materials-assets-l0`; worker source прежний .42.
Установлена .41; сборки/установки/автотестов/render не было. Графовые связи через
Python wrapper прочитать не удалось; отсутствие asset проверено отдельно.
[Факты, изменения и приёмка](ASSET_IMAGE42_FIX.md).


## 2026-10-30 — Cycles 4D manual archived and reviewed

По просьбе пользователя скачано 795 файлов / 170 HTML (~71,9 МиБ) в
E:/VIBECODE/cycles4d-manual. Три image URL возвращают 404, зафиксированы в manifest;
HTML обход завершён. Составлен подробный конспект: Texture Tag/UV Context,
Normal/UV IPR passes, существующий SDK viewport adapter, Alpha/Clip decals,
Light Tag/IES/World/units, lifecycle и partial converter. Старые ограничения
manual проверяем по pinned SDK/Cycles; новых функций этот обзор не реализует.
Нет сборок, тестов или новых render/host запусков.
[Архив, конспект и решения](CYCLES4D_MANUAL_REVIEW.md).


## 2026-10-30 — .42 Office material fixes, source only

По команде «так поправь» подготовлены Flat (матрица тега/наследование, signed Tiles,
один V flip, metadata-hash invalidation), единая обработка finite scene-linear RGB
без blanket clamp, общий RS Color Layer Normal/Add/Multiply + masks и bounded
expression sharing. Конвертер явно разрешает применение guessed PBR, журналирует
опции/исходы; pure images-only не назначает. Предыдущая L0 диагностика сохранена.
Plugin candidate `2026.10.30.42-materials-flat-l0`, worker
`2026.10.30.worker-materials-flat-l0`, paired capability bit26.
Установлена .41; сборки/установки/tests/render не было. Точная причина растений
и Printer всё ещё требует нового runtime evidence. Projected tangent Normal,
C4D Layers/Tile Off/прочие проекции и полный RS compositing остаются открыты.
[Правки, источники и приёмка](OFFICE_MATERIALS42_FIXES.md).


## 2026-10-30 — merged PLAN-17; L0 source candidate .42

Световая часть PLAN-16 объединена с пользовательской инструкцией PLAN-17:
L0a/L0b -> отчёт/разрешённая проверка -> L1–L4. Untitled 2 прочитан по MCP,
найдены все 8 RS типов (Orslight, не Olight). Сохранены 198 runtime-description
строк и 495 SDK символов, unknown defaults/custom values не подменены.
Подготовлены source-only .42: negotiated diagnostic packet19/capability bit25,
worker binding flags/UV/recovery, наблюдение Cycles OIIO metadata/pixels/tiles,
очередь/main-thread path registry, source GeData и actual native light values,
отклонённые числовые параметры материала. Модель света не расширена этим срезом.
Новые типы/группы тега — L1–L4; прежние Multiplier/Radius/Spread сохранены.
Установлена .41; .42 не собрана/не установлена. Новых tests/render/IPR не было,
сцены не менялись, визуальная и compile-приёмка впереди.
[Отчёт/файлы/пределы](LIGHTS_L0_CHECKPOINT.md),
[таблица](LIGHT_PARAMETERS.md),
[единый план](E:/VIBECODE/plans/PLAN-17-lights.md).


## 2026-10-29 — Office .41: повторная read-only диагностика

Оба IPR используют .41. В текущей копии 478 материалов, 215 CC (96 назначены,
119 без назначений). Converter сообщил 215 / 0 reassigned tags; AddSpace и
images-only fallback имеют разные исходы. Monstera/Ficus/Cactus/Monitor fallback
копии не назначены; пять исходных RS-графов совпадают, 17 файлов доступны.
Строгий fallback/filename matching не меняет эти назначения. Flat и RS composition
не реализованы .41. Printer имеет явный Invalid Base Color при допустимых исходных
константах: нужны значения после перевода. Причина magenta растений не доказана:
нет actual worker binding flags / image-load evidence. Нельзя объявлять исправленным.
Сцены и C++ не менялись, новых сборок/тестов/render не было.
[Факты, готовые решения и TODO](OFFICE_MATERIALS41_DIAGNOSIS.md).


## 2026-10-29 — .41 RS reader fixes, установлена; host pending

После read-only аудита .40 подготовлены Int64 enums, правильный Base Weight RS
Standard и canonical comparison connected/loose image URLs. Один reader применяется
к native IPR и новым conversion B/C. Существующие CC-графы не переписываются.
**.41 собрана и установлена: Release exit0, попыток 1.**
Сверены 22 runtime-файла, заменена одна DLL в плоском plugins/Cinecycles.
Worker прежний; .40 сохранена для отката. [Отчёт/пути/SHA](BUILD_2026_10_29_41.md).
Worker/IPC/asset IDs/геометрия прежние, Flat/RS composition остаются TODO.
Тесты/host/render не запускались. [Срез и ручная приёмка](MATERIAL_READER41_CHECKPOINT.md).

## 2026-10-29 — уточнение диагноза стены .40: проверены22 прямые ссылки

GetMaterial/UniqueID подтверждены в обоих документах; wall и Steps ссылаются на
один SDK-объект материала внутри каждого документа. CC-графы: 13 назначений без
координатной зависимости, 9 с ней; !hasBindings обходит проверку flags, поэтому
не все22 обязаны стать magenta. У стены Bump Int64=0, этот enum читается как0
и не подтверждает вторую причину. Flat остаётся сильной гипотезой; принятых
per-binding flags/итогового shader нет в старых логах. Прежний категоричный вывод
исправлен. Скрипты читают все22, записи заглушек теперь группируются по(entity,path)
и сохраняют все сообщения; epoch2 больше не теряет одну из двух записей.
Сцены/C++/DLL не менялись; новых сборок/render/тестов не было.
[Таблица/границы](OFFICE_MATERIALS40_BINDING_AUDIT.md), [уточнённый диагноз](OFFICE_MATERIALS40_DIAGNOSIS.md).

## 2026-10-29 — офис native/converted: MCP-диагностика .40, код не менялся

Два открытых документа: по 919 объектов, 1027 Material Tag, 263 материала.
Иерархия/матрицы/назначения/параметры тегов и mesh counts совпали; buffers всех
вершин/UV/нормалей не сравнивались. Обе сессии используют фактическую .40.
Найдены конкретные reader bugs: Int64 enum Normal/Bump читается как fallback0,
RS Standard Base Weight ищется под неверным port ID. CC Monstera подтверждает
normal-image-as-height и потерю настоящей height-ветви. Справа Decoration Wall:
Flat2, а binding export помечает любую не-UVW проекцию pending -> worker magenta.
22 не-UVW и 10 Side/Seamless/Tile Off авторских тегов сохраняются после conversion.
RS Color Layer/Noise/другие неподдержанные операции остаются константами/loose maps;
исчезновение importer warnings у CC не означает правильную конвертацию.
Монитор: файл есть и native connected, полная причина отличия принятого shader
пока не доказана. Код/DLL/сцены не менялись, сборки/тесты/render не запускались.
[Факты, ограничения, evidence и TODO](OFFICE_MATERIALS40_DIAGNOSIS.md).

## 2026-10-29 — .40 scene tolerance, собрана и установлена; host pending

Причина no-frame .39 доказана CSV/LOG: первоначальный capture прекращался
на RS Area Light Retro03 с неподдержанной Mesh-формой до запуска worker.
Read-only MCP подтвердил TYPE3/GEOMETRY4; сцены не изменялись. Пользователь выбрал
пропуск такого источника с предупреждением. Подготовлены typed per-light skip/
restore для обычных/generated lights, fatal Feedback для return false Start
и исправление relative/absolute/asset image-status. Общий exporter/SDK и прежний
worker/IPC используются без новых renderer kernels.
[Доказательства, изменения и TODO](SCENE_TOLERANCE40_CHECKPOINT.md),
[ручные сценарии NOT RUN](../tests/manual/scene-tolerance40.md).
**.40 собрана и установлена: Release exit0, попыток 1.**
Сверены 22 runtime-файла, заменена 1 DLL в плоской папке.
Worker прежний, .39 сохранена для отката. Тесты/Cinema/worker/IPR/render агентом
не запускались; ручная приёмка .40 впереди. [Отчёт/пути/SHA](BUILD_2026_10_29_40.md).
«Всеядность» — изоляция известных неподдержанных элементов с явной диагностикой;
RS lights/material nodes и прежняя host-приёмка продолжают расширяться.

## 2026-10-29 — .39 собрана и установлена; ручная приёмка впереди

Release DLL `2026.10.29.39-viewport-normals` exit0, 2 попытки; устранены два конфликта
имён при компиляции. Worker .38 совместим, без пересборки/замены. 22 runtime-файла
сверены по SHA256, изменён один — DLL в плоском plugins/Cinecycles/.
До сборки сохранена рабочая .38.1. Тесты, Cinema/worker и render не запускались.
Включены Phong/Normal Tag, Layer Mask approximation и native viewport B/C;
загрузка и визуальное поведение ещё требуют проверки пользователем.
[Пути, логи, SHA и откат](BUILD_2026_10_29_39.md),
[ограничения/TODO](VIEWPORT_TEXTURES_CHECKPOINT.md).

## 2026-10-29 — .39 viewport / Phong / native Layer Mask, только исходники

Read-only MCP ранее показал одинаковые normals/Phong/геометрию у двух Porsche,
но разные материалы; native reader пропускал conductor Layer Mask=50%.
В исходниках: Normal Tag требует Phong, edge-break dirty участвует в observer,
общий reader учитывает Layer Mask как предупреждённое PBR-приближение.
Для B/C добавлен штатный Maxon MaterialExchange/PreviewImageProvider: изображения,
простые цепочки и tangent Normal, snapshot без graph/doc в texture job/Configure.
Максимально переиспользованы SDK examples/Image API, существующий GraphCapture,
LuxC4D и Cycles; worker/IPC/asset IDs и .38.1 startup fix сохраняются.
[Срез, доказательства, ограничения и TODO](VIEWPORT_TEXTURES_CHECKPOINT.md),
[ручные сценарии, NOT RUN](../tests/manual/viewport39.md).
**Не собрано и не установлено; стоит .38.1. Тесты/Cinema/render не запускались.**
Правки проверены только чтением SDK/кода и diff. Пиксельная причина расхождения
нормалей не доказана; прежние P0, C4D Layers/Tile Off и прочая приёмка открыты.

## 2026-10-29 — .38.1 startup fix, установлена; ручная проверка впереди

Пользователь подтвердил отказ загрузки .38: missing renderer/node assets. Убрано
глобальное создание GeDialog до API Cinema; Feedback принадлежит CommandData.
Регистрация вспомогательного Feedback не отклоняет весь PluginStart.
DLL .38.1 собрана Release exit0 с первой попытки; worker .38 совместим и не
пересобирался. 22 файла сверены, установка теперь plugins/Cinecycles/ без второго
каталога. .38 сохранена для диагностики, рабочая .36 — для отката.
Тесты/Cinema/worker не запускались; пользователь подтверждает загрузку вручную.
[Пути, причина по коду/SDK и логи](BUILD_2026_10_29_38_1.md).

## 2026-10-29 — .38 automatic PBR / Feedback / RS Camera, собрана и установлена

Продолжение поверх .37: общий non-destructive reader для classic/RS Standard/OpenPBR
и converter B/C, public shader links/Layer Shader API, дополнительные Coat/Sheen,
MaterialDesc v6 с чтением v5, полный camera-only state с DOF/shift и dockable Feedback
с JSONL. Worker сообщает независимый build ID после handshake; новые capabilities
проверяются до передачи сцены. Известный RS читает stored values/links без вызова
source exporter; Material Exchange остаётся fallback. Source/graph IDs сохранены.

**.38 собрана и установлена: Release exit 0/0, 22 файла сверены по SHA256.**
Plugin 7 попыток, worker 1; несовместимости SDK исправлены. .36 сохранена для отката.
[Пути, логи и SHA256](BUILD_2026_10_29_38.md). Unit/host/UI/render и конвертер
не запускались. Кейсы v5/v6/camera подготовлены, но не имеют PASS.
[PBR38: изменения, ограничения и TODO/bugs](NATIVE_PBR38_CHECKPOINT.md),
[ручная приёмка](../tests/manual/native-pbr38.md). P0 .30/.33, C4D Layers/Tile Off
и offline adapter остаются открытыми. Backup .36 сохранён перед установкой .38.

## 2026-10-28 — кандидат .37 расширен: UV / graph stamps / editor camera

По MCP после подтверждения сеанса прочитан `mercedes.c4d`. Скрытая редакторская
камера — Orscamera, ранее запрещённая resolver. У Monstera пять карт подключены
по ролям, но Bump выход свободен; source RS содержит дополнительные curves/correction.
В исходниках: native camera DescID fallback без неправильного downcast; одна Mapping
V-конвенции на входе изображения; GetModificationStamp и приоритет выбранного
материала; recovery-аудит назначений без принудительного экспорта вершин; kind70.
Конвертер получил выключенную по умолчанию опцию approximate filename texture set,
последовательный Normal+Bump и реальные подписи asset name. Прежняя .37 сохранена.
[Доказательства MCP, latency старых CSV, исследование пяти папок, TODO](IPR_UV_CAMERA37_CHECKPOINT.md).
**Не собрано/не установлено; .36 подтверждена хэшем. Сцена не менялась, автоматические
и визуальные тесты не запускались. Изменение responsiveness пока не измерено.**

## 2026-10-28 — .37, разбор .36 через MCP; только исходники

В текущей Porsche-сцене подтверждены native назначения без Cinecycles (magenta)
и отдельный converted кузов: PNG существует/подключён, но добавлена пустая
Normal Map с (0,0,0), тогда как у native источника Normal OFF.
Исправлен reader native Normal по enable+shader link; Add Space сохраняет полный
source backup перед преобразованием; SKIP старых графов объяснён явно.
Все найденные изображения/неподключённые ноды B/C сохранены. Сцена не изменялась.
[Доказательства, повторное исследование источников, TODO](CONVERTER37_CHECKPOINT.md).
**.37 не собрана/не установлена. Стоит .36. Тесты, render/IPR и конвертер агентом
не запускались; разрешённое чтение по MCP не считается их приёмкой.**
Существующие ошибочные графы автоматически не переписаны. Пиксельная причина
чёрного результата ещё не подтверждена отдельным сравнением.

## 2026-10-28 — .36, конвертер: собрана и установлена

По MCP прочитан native Livery.2: Color OFF, BaseColor Bitmap в Lambertian
Reflectance и отдельная Normal Bitmap. Рабочая сцена не менялась.
Добавлены SDK asset inventory/owned Bitmaps/сохранённые graph URL, перенос известных
входов и неподключённых карт для обоих B/C. При отказе шейдинга — отдельная
images-only копия без переназначения оригинала. Путь каждого файла есть в отчёте.
[Срез, источники, границы](MATERIAL_IMAGES36_CHECKPOINT.md),
[ручная матрица](../tests/manual/material-images36.md).
**.36 собрана и установлена, Release exit 0/0.** Plugin 2 попытки; worker актуален
и совпадает с .35. Исправлены обращения к SDK, первый лог сохранён. 22 runtime-файла
сверены по SHA256; .35 сохранена для отката. Тесты/конвертация/Cinema/worker агентом
не запускались; ручная приёмка впереди. [Пути, логи, откат](BUILD_2026_10_28_36.md).
Полная Reflectance эмуляция, C4D Layers и P0 стабильность не объявляются закрытыми.

## 2026-10-28 — .35, кандидат исправления Preview/crash .33

Сохранён dump .33; private PDB подтвердил одновременные viewport AV (null buffer)
и Timer→UvStamp→GetName на generated UVW в главном потоке. Причинная связь неизвестна.
Из Draw убран полный data/graph capture; оставлены камера/матрицы/известный свет.
Data observer вне Draw защищает чтение изменённых cache/mesh/UVW публичным
StopDrawViewsThread, без остановки потоков на обычном camera-only пути. Интервалы
motion/data независимы; startup StopAllThreads перенесён перед GetClone.
[Доказательства](CRASH_2026_10_28_33.md), [состав .35](STABILITY35_CHECKPOINT.md),
[ручная приёмка](../tests/manual/preview-stability35.md).
**Собрана и установлена общая пара .35, Release, exit 0/0 с первой попытки.**
22 runtime-файла сверены по SHA256, .33 сохранена для отката. Тесты, Cinema
и worker не запускались; пользователь проверяет вручную. Включена .34 (MaterialDesc v5,
оба семейства). [Пути, логи, откат](BUILD_2026_10_28_35.md).
P0 .30/.33 и смена документа остаются открыты до ручной проверки; Hydra закрыта.

## 2026-10-28 — .34 M8a, только исходники

Для обоих семейств B/C подготовлены общие Mix Color/Mask Multiply/Mix Shader,
Transparent Shader/Material Output и независимый Image Coverage. Переносится весь
поддержанный closure-граф, а не единственный Principled №1. Используются готовые
узлы/Clip/ImageManager Cycles; MaterialDesc v5, capability bit21.
[Срез и ограничения](NODE_DECALS34_CHECKPOINT.md),
[ручная приёмка](../tests/manual/node-decals34.md).
**Не собрано, не установлено, проверки не запускались.** Установлена .33.
Исходники проверены чтением и `git diff --check` (exit 0); это не сборка и не тест.
M8/M4b целиком и C4D Layers не закрыты; P0 crash .33 открыт. Hydra остаётся no-go.

## 2026-10-28 — дешёвый H0, Hydra: early no-go по объёму

Инвентаризация чтением: worker 1954 SLOC, incremental DeltaScene 1151;
491 SLOC — валовая область возможного делегирования с обязательным USD authoring,
373 SLOC — readback/validation. Чистая экономия кандидата не измерена.
По условию пользователя эксперимент миграции нынешнего worker закрыт на раннем H0:
ожидаемый выигрыш мал относительно дополнительного слоя. Direct сохранён.
Cycles 5.3.0/a456b761; локальный USD 26.03, в Blender versions.cmake — 26.08;
Hydra 1 render-delegate API со Scene Index, не pure Hydra-2 HdRenderer.
[Инвентаризация, точные версии и основания](HYDRA_H0_INVENTORY.md).
H1 не начат; source/build/config/tests/install не менялись. Полный H0 и G1–G10
не объявляются пройденными/проваленными измерением. PLAN-16 и P0 crash .33 открыты.

## 2026-10-28 — .33 собрана и установлена

По разрешению «собери замени я проверю» установлена общая Release-пара
`2026.10.27.33-material-converter`. Итоговые exit 0/0, plugin 3 попытки,
worker 1; ошибки компиляции адаптера SDK исправлены, логи сохранены.
22 runtime-файла сверены по SHA256, прежняя .32 сохранена для отката.
Материалы B/C, Analyze, Selected/All и три режима оригиналов доступны в обоих меню.
**Автоматические тесты/Cinema/worker агентом не запускались; ручная приёмка впереди.**
[Пути, логи и откат](BUILD_2026_10_28_33.md),
[срез](MATERIAL_CONVERTER33_CHECKPOINT.md).

## 2026-10-27 — .33, конвертер B/C: только исходники

Source ID `2026.10.27.33-material-converter`: одна команда в Cinecycles и
Material Manager → Create → Cinecycles. Target B/C, Selected/All, Analyze;
три выбранных пользователем варианта: копии+переназначение, новый граф внутри
оригиналов либо только копии. Источники/графы сохраняются, публикация в одном Undo.
Основа — готовый Maxon MaterialExportInterface (Standard Surface/ImageReference),
готовые SeparateColor/VectorMath узлы Cycles; совместимость конкретных foreign
exporters ещё не подтверждена. Strict skip по умолчанию, partial — явный выбор.
MaterialDesc v4/capability bit20 требует общей сборки plugin/worker.
Все 13 ссылок репозиториев скачаны в `E:/VIBECODE/MatConverters`; SHA/лицензии/ограничения
записаны в DOWNLOADS.json и AUDIT.md, сторонние модули не запускались/не вендорились.
**.33 не собрана, не установлена, тесты не запускались. Установлена .32.**
[Чекпоинт](MATERIAL_CONVERTER33_CHECKPOINT.md), [ручная приёмка](../tests/manual/material-converter33.md).
Полный PLAN-16 и прежняя ручная приёмка .31/.32 остаются открыты.

## 2026-10-27 — .32, подготовлен M6a + M7 для B/C

Source ID `2026.10.27.32-context-normal`: типизированные общий/local UV Context
(Passthrough/именованный UVW), Mapping, Normal Map и Bump на готовых узлах Cycles,
socket-дельты и стабильные Binding Shader slots. MaterialDesc v3, capability bit19,
требуется общая сборка plugin/worker. Унаследованы исходники .31; crash .30 ещё не
подтверждён устранённым. **Plugin/worker .32 собраны и установлены (оба exit 0, 22 файла сверены).**
Тесты и запуск Cinema/worker агентом не выполнялись; ручная приёмка впереди.
[Сборка, установка и откат](BUILD_2026_10_27_32.md).
[Срез и ограничения](UV_CONTEXT_NORMAL32_CHECKPOINT.md),
[ручная приёмка](../tests/manual/uv-context-normal32.md).
M4b/расширенные проекции M6, M8-декали и C4D Layers остаются впереди.

## Progressive установлена; меню/теги отложены до следующей сборки — 2026-10-22

- Пользователь подтвердил закрытие Cinema и уточнил: сейчас тестируется текущая подготовленная сборка, меню/теги относятся к следующей. Процессы Cinema/c4dpy/Commandline/worker отсутствовали перед заменой.
- Установлены только 6 файлов нашего Cinecycles и наш cinecycles_worker.exe. SHA plugin 022496545DBF8D486C4899D0E5A4D2044900A9BF84B78B7867C8CC11C63E1A41, worker A4C7BCEA3431BC100433FDB2E683B5525C1D54EBE3D9D4F92685322F93A17C8E; файлы сверены, резервные копии E:\VIBECODE\Cinecycles\build\backups\before-progressive-20261022-214235. Штатные файлы/prefs Cinema не менялись, приложение агентом не запускалось. Progressive UI в host ещё НЕ проверен.
- Согласована структура: верхнее Cinecycles → Cinecycles Preview, Tags → Camera/Light/Object; группа Cinecycles в меню тегов Object Manager. Cycles-specific свойства — в тегах поверх штатных объектов. План docs/MENU_TAGS_PLAN.md; это план, код меню/тегов не менялся и новая сборка не запускалась.


## Host-кадр подтверждён пользователем; прогрессивный режим подготовлен — 2026-10-22

- Пользователь прислал screenshot работающего Cinecycles Preview с OptiX, 640 px, 32 samples и видимой сценой (плоскость/сфера), статус Cycles frame ready. Это подтверждает финальный кадр в собственной панели C4D 2027 для этой сцены. Не является проверкой всех материалов, цвета, C4D 2026 или устранения прежнего Picture Viewer GUI crash. Скриншот codex-clipboard-7964cb01-fce7-44d8-9d0b-d7a26520b01e.png. Docking/RestoreLayout/Stop пользователь отдельно не подтверждал.
- Следующий срез: прогрессивные кадры в существующей панели. Готовые Cycles OutputDriver::update_render_tile и scheduler display update используются с background=true (завершение по target samples), headless=false (разрешение output updates), без DisplayDriver/OpenGL окна; resolution divider отключён. Подключён уже адаптированный CCSycles PassBuffer (mutex/update/snapshot), а не новый накопитель.
- Согласуемое расширение v1: feature bit3=8, FRAME_ACK=11, 12-байтовый хвост progressive FRAME_READY (final/samples/total). Только один immutable mapping в полёте. Client unmap/close → ACK → worker release → новый mapping. Пока UI занят, worker хранит только последний PassBuffer, очередь кадров не растёт. Final сохраняется до STOP. Старые клиенты получают прежний FRAME_READY без хвоста; новый клиент со старым worker переходит к одному финальному кадру.
- Панель запрашивает streaming, получает кадры в фоновом IPC-потоке, защищает private pixels SRWLOCK, публикует bitmap на главном потоке через Timer. Samples отображаются в статусе; обновление сцены остаётся ручным Render, pause/scene deltas ещё отсутствуют. Final-only VideoPost остаётся отдельным путём.
- Проверки: plugin/shared build SDK 2026.3 без предупреждений, CTest 3/3 PASS; native клиент 13/13 PASS (включая streaming CPU/OptiX, cancel-after-first-frame, fallback к прежнему worker; handles 85→85). Python streaming 5/5 PASS: CPU, длительный CPU, OptiX, неправильные ACK (sequence/revision/size), cancel-in-flight. Длительный CPU: [1, 96, 272, 512] samples, кадры различаются. Immutable-before-ACK, один кадр в полёте и уничтожение прежнего mapping после ACK проверены. Прежний Python IPC/scene набор 23/23 PASS.
- Логи: build/logs/progressive/20261022-final/, build/logs/native-client/20261022-progressive-final/, build/logs/worker-ipc/20261022-progressive-compat/. Кадры worker независимы от Cinema; новый progressive UI ещё НЕ проверен в host.
- Новая DLL 022496545DBF8D486C4899D0E5A4D2044900A9BF84B78B7867C8CC11C63E1A41; отдельный новый worker A4C7BCEA3431BC100433FDB2E683B5525C1D54EBE3D9D4F92685322F93A17C8E, имя cinecycles_worker_progressive.exe. Рабочие установленная DLL FACDF7C3907BD17404667B6F9A681305CC0DE704FE20E87DAF5B38302D75521B и исходный worker 275BD65410AFF1243B2904324680CA22EBFC333B6EF5ECFFA62BC214249415AB НЕ заменялись. Пакет build/staging/progressive-update и outputs/Cinecycles-progressive-update.zip подготовлен; для загрузки DLL потребуется закрытие Cinema пользователем. Файлы Cinema/prefs не менялись; Cinema агентом не перезапускалась.


## Собственная панель предпросмотра: собрана, не установлена — 2026-10-22

- Пользователь выбрал штатную закрепляемую панель GeDialog/GeUserArea вместо Qt: это актуальное решение UI. Пример GeDialog::Open(ASYNC)/RestoreLayout и DrawBitmap адаптирован из готовых Maxon memstat.cpp/asynctest.cpp, SHA 55bd2ff16df7e4ade24c5aed9aba8433dbfb5432; цвет — examples_ocio.cpp. Документация Maxon предупреждает, что Qt GUI не поддерживается; Redshift Qt DLL не используются.
- plugin/source/preview.cpp: существующая команда Cinecycles Status (ID сохранён) открывает Cinecycles Preview. Render/Stop, CPU/OptiX, samples, ширина с сохранением aspect, выбор папки worker. CPU по умолчанию. Это финальный кадр по кнопке, НЕ прогрессивный IPR; изменение сцены требует нового Render.
- Прямой путь: главная UI-команда клонирует документ → существующий ExportSnapshot/LuxC4D Hierarchy → существующий core/worker_client.h → отдельный Cycles-linked worker → read-only shared mapping → собственная копия RGBA32F → bitmap/GeUserArea. RenderDocument, стандартный renderer и Picture Viewer этим путём не вызываются. Ограничения schema 1 сохраняются (одно uniform diffuse material, один Omni/auto light и т.д.).
- Новый glue: панель, Maxon ThreadRef для IPC, собственное хранение кадра и синхронизация завершения через Interlocked + Timer/Wait. Фоновая задача не читает SDK-документ, не рисует и не обновляет UI. Преобразование scene-linear→rendering→view выполняется готовым OcioConverter на главном потоке; classic → BasicTransformColor LINEAR_TO_SRGB. Визуальная точность/монитор/alpha остаются непроверенными. Bitmap-preview RGB8 без отдельного alpha-view.
- Stop отменяет только принадлежащий панели сеанс через существующий CANCEL/JobObject cleanup. AskClose/destructor и PluginMessage ENDACTIVITY/SHUTDOWNTHREADS ждут завершения задачи до освобождения памяти/клона и закрывают панель. SDK-указатели и mapping не удерживаются после завершения. Поведение lifecycle в host ещё НЕ проверено.
- tools/check.ps1 -Target all -Suite unit: exit0, без предупреждений, CTest 3/3 PASS. Реальный IPC-клиент: CPU/OptiX/отказ кадра/отмена/timeout/error/restart/missing exe — 9/9 PASS; handle count стабилен 85 после warm-up. build/logs/native-client/20261022-preview-panel/result.json. Это проверка транспорта/worker, НЕ UI в Cinema.
- DLL SHA256 FACDF7C3907BD17404667B6F9A681305CC0DE704FE20E87DAF5B38302D75521B; build/staging/preview-panel/Cinecycles и outputs/Cinecycles-preview.zip. НЕ установлена, окно новой версии НЕ открывалось, кадр из текущего документа НЕ подтверждён. Установка/профиль Cinema не изменялись по запрету пользователя. Старый GUI crash Picture Viewer остаётся нерешённым; собственная панель не объявляется его исправлением. Следующий шаг — согласованное обновление только Cinecycles и минимальный host-тест открытия без Render, затем отдельный CPU-кадр/Stop/close при устойчивом host.


## Повторное использование Maxon: жизненный цикл renderer — 2026-10-22

- После переустановки пользователем подтверждены работающий C4D 2027, MCP session 14ee8f120048, регистрация Cinecycles Status/Prototype и выбранный Cinecycles renderer. В установленном профиле остаётся прежняя DLL A2C221338B25C524CEF465391EA219CCE01CDC645B68690FCC134C5FE7A438F5. Проверка подключения была только чтением; новые host render/exec_python не запускались.
- Сверены локальные SDK 2026.3 c4d_videopostdata.h/c4d_tools.h и официальный пример собственного renderer от Maxon: [RenderEngine: Showing rendering process](https://developers.maxon.net/forum/topic/11774/renderengine-showing-rendering-process/4). renderer.cpp теперь использует RENDER/open → VolumeData::SkipRenderProcess() и INNER/open → RenderWithWorker(), закрывающие callbacks не запускают worker. Это адаптация готового публичного SDK-паттерна, а не доказанное исправление GUI crash. Ранее выбранный INNER/close заменён.
- Сохранён pixel/color путь официального [GitHub-примера Maxon](https://github.com/Maxon-Computer/Cinema-4D-Cpp-API-Examples/blob/55bd2ff16df7e4ade24c5aed9aba8433dbfb5432/plugins/example.image/source/examples_ocio.cpp), локальный SHA 55bd2ff16df7e4ade24c5aed9aba8433dbfb5432. В WriteFrame добавлена проверка размеров до записи в VPBuffer. Предыдущее исправление native GetParameter из LuxC4D включено в сборку.
- tools/check.ps1 -Target all -Suite unit: plugin/shared exit0, без предупреждений; CTest 3/3 PASS. Это compile/unit-проверка; новый callback в host НЕ проверен. Сборка SHA256 960A45817B19294D219F02F1278AE4116B89CC1BCBDEE2B899A9400709AADF9C, пакет build/staging/render-lifecycle/Cinecycles; НЕ установлен.
- Пользователь запретил трогать файлы Cinema: её installation/profile/config не менялись, приложение не перезапускалось, модули не отключались. Код/документы/артефакты менялись только в Cinecycles и рабочем каталоге задачи. GUI/null crash остаётся UNRESOLVED; Qt-IPR не реализован. Следующий технический шаг — локализация сбоя с воспроизводимым минимальным выводом; новая DLL не заменяет установленную автоматически.


## Host-проверка 2027: загрузка PASS, изображение FAIL, GUI crash — 2026-10-22

- После перезапуска пользователем MCP session 5ca5672c72bb, C4D 2027000/Python 3.11.4. Cinecycles Status и Cinecycles (Prototype) реально зарегистрированы, модуль загружен из пользовательского plugins/Cinecycles. SHA установленной DLL A2C221338B25C524CEF465391EA219CCE01CDC645B68690FCC134C5FE7A438F5; settings/defaults и description (включая device=1006) проверены. Program Files/plugins не используется этой установкой.
- На отдельном сохранённом bridge-fixture.c4d выполнен готовый MCP start_render/get_render_status. Процесс worker действительно вызывается: намеренно отсутствующий worker дал ожидаемый FAILED/11 без файла. Обычный CPU-запуск дал result=0 и PNG, но PNG полностью чёрный; это НЕ PASS изображения. Исключение сторонних VideoPost только из disposable fixture не изменило чёрный результат; пользовательские документы и глобальные Redshift-настройки не менялись.
- Причина чёрного кадра локализована захватом snapshot: camera/mesh корректны, light_strength=(0,0,0). Read-only host comparison: light[LIGHT_COLOR]=(1,1,1), brightness=1, но BaseContainer.GetVector/GetFloat дают 0. Готовые LuxC4D utilities.cpp getParameterLong/Real/Vector/String используют GetParameter, а не raw container. Добавлен адаптированный lux_parameter_access.h; экспорт native light/material/camera и document color mode переведён на него. Исправление собралось SDK 2026.3, но НЕ установлено и НЕ проверено в host.
- В отдельном auto-light тесте worker получил light_strength=(100,100,100) и создал непустой линейный кадр (max RGB≈0.126645). После этого C4D создала ACCESS_VIOLATION crash report 19:32:24 Minsk; PNG не записан, MCP перестал отвечать. Faulting thread: null PC в gui.module.xdl64; render thread в client::Run/WaitForSingleObject. Это не доказывает конкретную причину GUI crash и не позволяет объявить проблему SetLine установленной. Host-прогоны остановлены; Cinema не закрывалась/не перезапускалась агентом, модуль не выгружался.
- Свидетельства: build/logs/host-bridge/20261022-first-live/ (prepare.json, fixture, чёрные PNG, worker-trace/start-*.bin и frame-*.bin, crash-193224/_BugReport.txt и minidump.dmp). WORKER_TRACE_DIR — только явно включаемая capture-опция; по умолчанию файлы не пишутся. Включалась только в процессе тестового host, не в постоянном окружении пользователя.
- Исправленная DLL находится в build/staging/parameter-fix/Cinecycles; установленная остаётся предыдущей. Оригинальный PDB занят crash handler, поэтому tools/parameter-symbols.cmake задаёт отдельное имя PDB только нашего target; SDK/референсы не менялись. Сборка plugin/shared exit0, CTest 3/3 PASS. Дальше — разбор GUI/null crash и согласованный recovery host; не запускать новые GUI-прогоны автоматически. Qt-IPR ещё не создан.


## Подключение и установка: ожидается перезапуск Cinema (2026-10-22)

- Пользователь предоставил MCP 5556 и Code Exchanger TCP 7788. Оба слушают 127.0.0.1 в Cinema 4D PID 38032. MCP HTTP endpoint /mcp подтверждён; используется локальная штатная авторизация без копирования/вывода токена. MCP 1.0.0.26, C4D 2027000/Python 3.11.4, session 0c80a2f728b6; exec_python разрешён. Порт 7788 только проверен на подключение, код через него не выполнялся.
- Read-only probe: Cinecycles не был загружен; активный Untitled 1 без изменений, CINECYCLES_WORKER_DIR отсутствует. Через сам C4D подтверждён профиль Maxon Cinema 4D 2027_C7F976AA.
- Новая DLL и 5 файлов ресурсов установлены в C:/Users/Feodor/AppData/Roaming/Maxon/Maxon Cinema 4D 2027_C7F976AA/plugins/Cinecycles/. DLL 210944 bytes, SHA256 A2C221338B25C524CEF465391EA219CCE01CDC645B68690FCC134C5FE7A438F5, совпадает со сборкой. Отчёт build/logs/host-bridge/install-*/install.json. Ни пользовательские документы, ни настройки Redshift не менялись; Cinema агентом не закрывалась и не перезапускалась.
- Нужен перезапуск пользователем для загрузки DLL. После него заново initialize MCP; подтвердить session и list_plugins/путь новой DLL. В новом host-процессе через MCP задать CINECYCLES_WORKER_DIR=E:/VIBECODE/Cinecycles/build/cycles-install, затем подготовить отдельную тестовую сцену и использовать готовый MCP start_render/get_render_status. Не запускать синхронный RenderDocument в exec_python, поскольку он блокирует MCP/UI. Кадр/ресурсы новой DLL пока НЕ проверены в host.
- Локальный MCP helper: E:/Documents/ChatGPT/EXE/work/c4d_mcp_probe.py. Session сохранена отдельно без токена. Параллельное расширение материалов/света ещё не начиналось: предыдущая разведка прервана пользователем для подключения host.


## C4D scene bridge: текущий срез 22 октября 2026

- Адаптированы готовые решения LuxC4D: Hierarchy::Run/Alloc/Free/CopyTo/Do, inherited visibility/material, stage/render/editor camera, FOV и winding. Вычисленные caches строит Maxon Hierarchy, собственного обходчика нет. Pixel buffer/OCIO/classic color handling — готовые SDK VPBuffer/OcioConverter/InitRenderStruct/BasicTransformColor; исходные версии и лицензии в PROVENANCE и ADR 0004.
- `plugin/source/scene_export.cpp` создаёт snapshot schema 1 из переданного render document: polygon geometry с baked world transform, общий uniform diffuse color, один Omni/auto light. Разные diffuse colors, shader/node materials, polygon selection restrictions, другие/несколько lights, Sky/Environment/infinite Floor отклоняются с сообщением. Phong/UV/lobes пока не переводятся; intensity приблизительная. Это не полный экспорт C4D.
- `worker_bridge.cpp` подключён к VideoPost INNER/close, пишет 32-bit RGBA в VPBuffer, переводит scene-linear обратно в rendering space. Новая DLL собрана SDK 2026.3 без предупреждений, но НЕ установлена и НЕ запускалась в host; работа Picture Viewer/геометрии/цвета/ресурсов новой версии в C4D 2026.3/2027.0 UNVERIFIED. SDK 2027 локально нет. Qt-IPR пока отсутствует.
- Native transport `core/worker_client.h` один и тот же в плагине и host-independent тесте: CreateProcessW, локальный pipe, read-only mapping, deadline, TestBreak callback, CANCEL/STOP и Job Object cleanup. Без STL в коде, подключаемом к plugin. Worker теперь допускает snapshot-only запуск без тестового XML.
- Проверки: `tools/check.ps1 -Target all -Suite unit` — plugin/shared build exit 0, CTest 3/3 PASS; `build/shared/Release/worker_client_tests.exe build/cycles-install build/logs/native-client/20261022-final-v2` — 9 native сценариев PASS (CPU, OptiX, trailing separator, refusal, cancel, timeout, error/restart, missing exe). После первой инициализации process-launch handle count стабилен между сеансами, оставшихся worker нет. Python IPC/scene regression — 23/23 PASS, `build/logs/worker-ipc/20261022-bridge-regression/result.json`.
- Для отдельного host-прогона подготовлен `tests/host/verify_worker_bridge.py` (проверен только синтаксис). C4D должен загрузить новую DLL, а до запуска host нужно задать CINECYCLES_WORKER_DIR; probe также требует CINECYCLES_EXPECTED_PLUGIN_PATH и CINECYCLES_BRIDGE_REPORT_DIR. Текущая установленная DLL и пользовательские документы не менялись, GUI/CLI не запускались. В текущем наборе инструментов C4D connector отсутствует.
- Следующее: разрешённая проверка нового bridge в host на отдельном документе, затем исправления по её результату и расширение схемы материалов/света. Прогрессивная публикация, Qt/host embedding prototype — после подтверждённого первого кадра. Redshift-пункт отменён; коммит не выполнялся.

### Предыдущий проверенный срез native worker


## Native worker и IPC: 22 октября 2026

- Реализован отдельный `cinecycles_worker.exe`, напрямую связанный с закреплённым Cycles: Session, XML fixture, собственный OutputDriver, CPU/OptiX без fallback. Upstream и подмодули не менялись. Сборка: `tools/build_worker.ps1`.
- Локальный named pipe: HELLO, START_RENDER, CANCEL, STOP, ошибки. Один рендер на соединение. Полный Combined RGBA32F передаётся через неизменяемый Windows mapping, клиент читает его до STOP. Контракт и ограничения — `docs/adr/0002-worker-first-frame.md`.
- `tools/test_worker.py --output-dir build/logs/worker-ipc/20261022-snapshot-final`: 23 сценария PASS, включая настоящие CPU/OptiX кадры 160×100/8, отмену, STOP/разрыв при активном рендере, освобождение mapping и ошибочные сообщения. Свидетельства — `result.json`, логи, линейные кадры и обзорные PNG в папке запуска. Shared unit suite: 3/3 PASS (scene_snapshot: 20441 проверка, включая 10000 случайных сообщений); worker собран без предупреждений.
- Ещё отсутствуют: данные сцены из C4D, подключение bridge к плагину, Picture Viewer, progress events/прогрессивные кадры, pause/resume и Qt-IPR. Настоящий worker не означает завершённую интеграцию C4D. Помимо XML fixture реализован независимый snapshot schema 1: perspective camera, один mesh/transform, diffuse material и point light; построение Cycles-сцены проверено на CPU/OptiX, сдвиг объекта проверен по центроиду кадра. Контракт — ADR 0003. Это ещё не общий экспорт C4D.
- Следующее: адаптер чтения C4D в проверенную схему снимка сцены, затем путь VideoPost → IPC → кадр. Для IPR потребуется публикация обновлений с подтверждением владения буфером и отдельный Qt/host-прототип. GUI/CLI Cinema в этом срезе не запускались; фазу 1 не закрывать.
- Redshift-пункт отменён пользователем. Старые записи ниже — история, а не актуальные требования.


- Этап: 1 — VideoPost собран и установлен; перенесены блоки настроек LuxC4D и пиксельного буфера CCSycles. Протокол и буфер проверены отдельно. Исполняемый Cycles worker/сеанс/IPC ещё отсутствуют. CLI-проверки остановлены по прямому указанию пользователя.

## Текущее продолжение: повторное использование и настройки (2026-10-21)

- ПОСЛЕДНЕЕ УКАЗАНИЕ: после очередного GUI-сбоя пользователь потребовал сначала прочесть и разобрать CCSycles/LuxC4D. GUI/CLI-тесты и автоперезапуски прекращены. Полный разбор — `docs/review/20261021-native-integration.md`. Сбойный menu-эксперимент исключён из основной сборки и установленной DLL; оставлены native status/settings. Не утверждать наличие нового рабочего меню.

- Пользователь: не продолжать расследование CLI-падений/лицензирования; Maxon App сервера нет. Приоритет — готовые блоки `E:/VIBECODE/CCSycles`, `E:/VIBECODE/LuxC4D`, интеграция в обычный GUI-host через MCP и отключение Redshift-действий при выборе Cinecycles.
- Заимствовано с уведомлениями и записью в PROVENANCE: LuxC4D Init/GetDDescription/ресурсная sampling-группа (SHA `7d0cc1fe...`), CCSycles mutex/float-пиксели и tiled-copy branch OutputDriver (вложенный checkout `492e2814...`, не SHA корневого репозитория). Код референсов и third_party не изменялся.
- Native UI-код: сохраняемые Final samples=256, Preview samples=64, Preview scale=50%, Maximum bounces=12. Detached Init не разыменовывает несуществующий документ; clone-init не сбрасывает параметры. Панель явно сообщает об отсутствии подключённого worker. RenderEngineCheck отключает неподдерживаемые штатные вкладки AA/Options/Multipass/Stereo/NET/Material Override. Сборка не доказывает визуальное отключение вкладок.
- ВАЖНО: все кнопки Redshift НЕ отключены. Поддерживаемого SDK setter для состояния чужих CommandData не найдено; собственный GetState и RenderEngineCheck не дают этой возможности. Не менять приватные структуры/таблицы Redshift. Это остаётся невыполненной частью запроса.
- Worker component: `worker/pass_buffer.*`, собственное владение float-кадром, построчное копирование тайлов с offset/stride из CCSycles, проверки размерности/переполнения/границ/длины, лимит 256 MiB, RAII mutex, атомарный Reset и независимый Snapshot. Собирается как статическая библиотека; не является настоящим Cycles сеансом/OutputDriver/IPC и пока не вызывается плагином.
- Проверки: `tools/check.ps1 -Target all -Suite unit` — сборка plugin/shared без предупреждений, CTest 2/2 PASS: protocol_v1 139 проверок; pass_buffer 2024 проверки (включая конкурентное чтение полного кадра, RGBA/построчные смещения и неизменность при отказе). Повторная plugin-сборка после исправления ресурсов exit 0. CLI/рендер-тесты не запускались.
- Установка с backup `build/backups/before-lux-settings`: DLL 178176 байт, установленный SHA256 `B759A42D8A1DFD79CCAA3B78C4E52290DD4BD124F46F59B7B8319557A72E7C71`; ресурсы обновлены. Обычный host PID 76468 запущен без g_moduleNegatives; модуль Cinecycles.xdl64 загружен (Modules). Рабочий MCP после включения пользователем: session `49556f26fc57`, C4D 2027000.
- MCP: свежая detached аллокация подтвердила все 4 defaults; независимая проверка клона и SaveDocument/LoadDocument с изменёнными значениями прошла. Активный пользовательский документ не менялся. Доказательства `build/logs/host-settings/20261021/container-result.json`, `container-roundtrip.c4d`.
- Полный `tests/host/verify_settings.py` первоначально обнаружил отсутствие параметров в description (видна только Basic Properties). Исправлены согласованность имени container/registration/stringtable, родитель ID_VIDEOPOSTPROPERTIES, добавлены обязательные общие `res/c4d_symbols.h` и `strings_en-US/c4d_strings.str`. После подтверждённого пользователем перезапуска MCP session `44d9751d01b4` полный probe PASSED: defaults, все поля native description, clone, save/load, активный документ не изменён. Доказательство: `build/logs/host-settings/20261021-restart/settings-result.json`. Ранее экспериментальная Python RegisterDescription вне pyp-контекста отказала; регистрация не выполнена, чужие команды не менялись.
- Qwen через локальный Ollama реально вызван для перечня тестовых случаев буфера. В ответе были неверные ожидания для выхода за границы и расчёта 256 MiB; они отвергнуты ведущей моделью, не перенесены в тесты. Контракты SDK/потоков/размеров проверены ведущей моделью.
- Предшествующий GUI Dome-сбой: команда 1038673 принадлежит Redshift4c4d.xdl64. Сохранены исходная recovery-сцена и отчёты в `build/logs/host-crashes/20261021-223550-dome/`, включая `attempt-unguarded` и `A-Standard-crash`. Один сравнительный запуск недействителен: команда была отправлена после отказа guard; это не доказательство A/B. В отдельном сохранённом Standard-контроле также возник GUI/null ACCESS_VIOLATION при загруженном Cinecycles; причина не установлена. Контроль без Cinecycles не подтверждён через MCP. Больше Dome-команд не выполнять в этом срезе.
- Пользователь разрешил свободные проверки/перезапуски пустых документов Untitled 1/2/3 и попросил видимое меню. В CCSycles найдено только меню `scenes` из `scene*.xml` в `csycles_tester/CSyclesForm.cs`, рендер-команда — `RenderModalCommand.cs` (Eto.Forms/C#, не C4D). Для C4D перенесена схема регистрации CommandData из LuxC4D, происхождение сохранено.
- ИСТОРИЯ НЕУДАЧНОГО ЭКСПЕРИМЕНТА: под ID 1987654321 собиралось динамическое меню, подкоманды Use renderer/Settings/Create scene/disabled CPU/Status. DLL 183296 байт, SHA256 `9C05CCD516434647A3760BEF79C7213DD497C6394F2E30889360938CD6F3BC8D` была установлена. В session `b2155b504a67` выбор Cinecycles и Undo фактически сработали, хотя Python CallCommand вернул False. Повторный probe с созданием нового документа дал ReferenceError (старый пустой doc уничтожен InsertBaseDocument); следующий запрос завис, GUI/null ACCESS_VIOLATION report обновился 23:17:16. Сохранён в `build/logs/host-menu/20261021/nested-create-crash/`. Полный menu probe НЕ ПРОШЁЛ; видимость меню, создание сцены и открытие окна не подтверждены.
- Отложенная версия MessageData/SpecialEventAdd собрана без предупреждений, но не запускалась. Сохранена вместе с неуспешным test script в `.backup/menu-attempt-20261021/`; в plugin/source/main.cpp возвращён предыдущий status entry point, тест меню убран из активного tests/host. Причина GUI AV не считается установленной по одному ReferenceError.
- ТЕКУЩАЯ УСТАНОВКА после принудительной перекомпиляции восстановленного main.cpp: 178176 байт, SHA256 `0F3DEA9BC5A179C1650F96B56DCEB1F9884EA9978190057A1F538ABA990D3CB7`. Есть прежние status command 1987654321 и renderer/settings 1987654322; экспериментального меню и MessageData в регистрации нет. Ресурсы с подтверждёнными параметрами сохранены. Сборка без предупреждений; после установки GUI/CLI не запускались. Возврат старого mtime исходника требует touch/перекомпиляции: первоначальный incremental link не означал пересборку восстановленного main.
- Разбор CCSycles: GUI tester вызывает устаревший двухаргументный Session ctor, текущий csycles/Session.cs содержит одноаргументный; нельзя выдавать tester за совместимый GUI этой копии. Native ccycles target собирается отдельным CMake, полный session/output lifecycle есть. Готовые DLL/EXE и OpenImageIO/TBB/Embree LIB в E:/VIBECODE поиском не найдены. LuxC4D берёт текущий документ, экспортирует и запускает внешний renderer; не создаёт/заменяет editor document в этой цепочке.
- Следующее: переносить целостный путь export → внешний CPU session → pass output → cleanup на согласованных версиях и зависимостях. Обычные отдельные CommandData из LuxC4D предпочтительнее не проверенной динамической оболочки. Выпуск изображения и глобальная блокировка Redshift не реализованы. Не возобновлять GUI-прогоны в рамках текущего разбора.

## Предыдущие результаты и история
- Сделано: создан самостоятельный Git-репозиторий; официальный Cycles подключён как подмодуль на SHA `a456b761`; `cgltf.h` и MIT `LICENSE` скопированы из локального cgltf на SHA `85cd6238`; сформирована карта источников и происхождения.
- SDK: официальный расширенный C++ SDK Cinema 4D 2026.3 скачан с `https://developers.maxon.net/downloads/Cinema_4D_CPP_SDK_2026_3_0.zip` в `E:\VIBECODE\Cinema_4D_CPP_SDK_2026_3_0.zip` (84,885,349 байт) и распакован в `E:\VIBECODE\Cinema_4D_CPP_SDK_2026_3_0`.
- Плагин: `plugin/source/main.cpp`, `renderer.cpp`, `plugin_ids.h`; ресурсы `plugin/res/description/vpcinecycles.*`. Регистрирует команду статуса и VideoPost `Cinecycles (Prototype)` с временными dev ID 1987654321 и 1987654322. Заменить оба на Maxon-issued IDs до распространения.
- Сборка/установка: SDK 2026.3, VS 2022 v143 x64, Release. После исправления отступов SDK source processor сборка без предупреждений; журналы `build/logs/plugin-configure.log` и `plugin-build.log`. DLL (177,664 байт) и `res/` установлены в `C:\Program Files\Maxon Cinema 4D 2027\plugins\Cinecycles`. SHA256 сборки и установленной DLL совпал: `db27424900b04021a0b72756e408c8fedc067ef8769c8a9b399d274113189b1a`. Это не подтверждение успешной загрузки новой версии хостом.
- IPC: добавлены ADR 0001 и описание wire protocol v1. Зафиксированы заголовок, 10 типов сообщений, 16 MiB лимит control payload, handshake, error payload, ревизии, отмена и правила разделяемого кадра. Транспорт обозначен как Windows named pipe плюс отдельная разделяемая память; Win32 API, ACL и handoff-правила требуют отдельного решения/проверки.
- Код shared: header-only `shared/protocol_v1.h` кодирует/декодирует заголовок, handshake и префикс ERROR; проверяет типы, версии, размеры, флаги и UTF-8; не аллоцирует память.
- Поведение каркаса по коду: статус пишет в Console без модального окна; VideoPost возвращает FAILED на открывающих вызовах, пока worker отсутствует, и ничего не рендерит. Закрывающие вызовы безопасны; указатели документа/буфера не сохраняются. Решение — ADR 0002. Функциональное выполнение новой версии ещё не подтверждено.
- Историческая MCP-проверка предыдущей DLL: Cinema 4D 2027 `2027000`, сессия `1ea78449e5bb`, команда статуса найдена с ожидаемым ID. Перед последующей установкой открыт один пустой документ без изменений. Хост завершился до выполнения агентом перезапуска. После уточнения пользователя GUI-проверки не продолжаются; ранние проверки переведены на CLI.
- Shared: корневой CMake и `tests/shared/protocol_v1_tests.cpp`, `/W4 /WX`. Через `tools/check.ps1 -Target all` собраны plugin/shared; CTest: 1 тест, 139 проверок, 0 ошибок (`build/shared/Testing/Temporary/LastTest.log`). Проверены golden bytes, короткие/повреждённые заголовки, размеры, handshake, ERROR и UTF-8. Header пока использует `std`, поэтому не подключён к SDK-плагину; перед интеграцией IPC согласовать границу с Maxon-ограничениями.
- Headless-инфраструктура: `tests/headless/test_plugin.py` (реальный c4dpy/unittest, изолированные документы, регистрация/путь DLL, VideoPost save/load), `tools/run_tests.bat` → `run_tests.ps1` → `run_headless_tests.py`. Аргументы путей CLI, пользовательские сцены, создаваемые Standard/Cinecycles fixtures, таймаут, закрытый stdin, stdout/stderr, g_logfile, JSON, коды 0/1/2. Инструкция и примеры CI/pre-commit: `docs/HEADLESS_TESTING.md`; hooks автоматически не установлены. `tools/check.ps1 -Suite host|all` вызывает CLI-набор, не требует GUI/MCP и не считает недоступный хост успешной проверкой.
- Проверки инфраструктуры: 12 unittest-проверок `tests/runner/test_headless_runner.py` прошли; проверены реальные дочерние процессы, таймаут, передача аргументов/окружения, обязательный completion report, запрет ложного expected-failure, исключения модулей и быстрое завершение при запросе лицензии. Python/PowerShell синтаксис проверен. Реальный batch-wrapper сохранил код 2 при ошибке пути с пробелом; `check.ps1 -Suite host` действительно вызвал CLI-набор и вернул ненулевой код на той же ошибке конфигурации. Это тесты раннера, не функциональная проверка C4D или Cycles.
- Native CLI на 2027.0: найдены c4dpy.exe и Commandline.exe. Реальный `run_tests.bat --suite all` завершился ERROR: c4dpy exit `3221225477` (`0xC0000005`), Python completion report не появился; render jobs не запускались. Доказательства: `build/logs/headless/20261021T190625Z-d7df9432/{summary.json,c4dpy-native.log,python/stdout.log,python/stderr.log}`. Отдельный `Commandline.exe -nogui -help` напечатал справку и также завершился `0xC0000005`; это не render-тест.
- Диагностика native-сбоя: отдельный процесс c4dpy с g_modulePath только на штатные corelibs без Cinecycles выполнил минимальный `import c4d; GetC4DVersion()` (маркер виден), но затем тоже завершился `0xC0000005`. Более полный Python-файл с unittest не дошёл до completion report даже в этом режиме. Причина не установлена; нельзя утверждать, что виноваты плагин, лицензия или сам тест. Диагностические логи: `build/logs/headless-diagnostics/20261021/`; не выдавать эти попытки за успешные native-проверки.
- Локальные модели/переиспользование: Ollama и qwen2.5-coder:7b проверены и реально вызваны для идей негативных проверок и заготовки batch-wrapper; результат проверен ведущей моделью, исправлен путь к соседнему PS1. Повторно просмотрены карта источников и локальные LuxC4D, Cinema-4D-Cpp-API-Examples, cycles-C4D, CCSycles, RhinoCycles: подходящий готовый Python/CLI-раннер по c4dpy/unittest/g_logfile не найден. Код из них в этом срезе не переносился. Для будущих заимствований обязательны SHA/лицензия/PROVENANCE.
- Продолжение сборки 2026-10-21: `tools/check.ps1 -Target plugin` повторно собрал Release SDK 2026.3 без предупреждений (exit 0); DLL совпадает с установленной по SHA256, повторная замена одинакового файла не нужна.
- Уточнение native-сбоя: Windows Application Error 1000 для c4dpy/Commandline указывает на `resource/modules/io_usd.module/libs/win64/xzlib0.dll`, `c0000005`, offset `0x2f5c`. В диагностическом процессе исключены только `io_usd;io_usd.module`; c4dpy дошёл до `Enter the license method:`. Это локализация области сбоя, не доказательство исправления причины. Исключение — только явная опция `--exclude-module`, никогда не значение по умолчанию; итоговый список/ограниченный scope записываются в JSON. Установка и её config.txt не менялись.
- Реальная проверка нового раннера: `build/logs/headless/20261021T192240Z-5d00da19/summary.json` — ERROR, exit 2, `license_required: true`, `timeout: false`, `scope: restricted_modules`; тесты Python и сцен не выполнены. Диагностический `Commandline -nogui -help` без USD также не дал успешного завершения и был остановлен по таймауту. Логи этого среза — `build/logs/headless-diagnostics/20261021-recovery/`.
- Пользователь подтвердил: CLI-лицензии пока нет. Не повторять попытки её обхода/автоввода учётных данных. Native CLI-набор остаётся непроверенным; ожидание лицензии не блокирует C++-сборку, shared-тесты и самостоятельный worker. В этой сессии GUI не запускался.
- Следующий независимый срез: первый standalone worker Cycles CPU по закреплённому upstream, начиная с проверки уже имеющихся локальных зависимостей/готовой сборочной системы. Возобновить native Python/CLI-проверки после легальной настройки лицензии и устранения/подтверждения ограничений native-среды. Минимальный ручной GUI smoke — после устойчивой загрузки VideoPost; Picture Viewer/отмена/Start-Stop — после настоящего CPU-кадра и IPC. Фаза 1 не закрыта.
- Проверка по прямому запросу пользователя через GUI-host MCP: Cinema 4D 2027, сессия `37143c5f7e2f`; `list_plugins` вернул `Cinecycles Status` (1987654321) и `Cinecycles (Prototype)` (1987654322). `FindPlugin().GetFilename()` для обоих указывает на установленный `C:\Program Files\Maxon Cinema 4D 2027\plugins\Cinecycles\Cinecycles.xdl64`. В активном документе уже выбран renderer 1987654322 и есть соответствующий VideoPost. Независимая аллокация VideoPost и загрузка его description прошли. Пользовательский документ не изменялся агентом; он уже имел несохранённые изменения, перезапуск не выполнялся. Это подтверждение загрузки/регистрации новой DLL, но не изображения или собственной панели настроек: resource пока включает только VPbase, своих параметров нет. Python-компонента для установки нет; Python-файлы в репозитории служат тестам.
- UNVERIFIED: выполнение новой команды статуса, рендер-вызов VideoPost и визуальная проверка собственных настроек; headless-инициализация полного unittest-набора на этой установке; сцены fixtures и render-тесты; C4D 2026.3 host и SDK 2027; worker CPU/OptiX; ABI за пределами выполненных проверок; пригодность закреплённого Cycles SHA для worker; официальные ID и лицензии будущих заимствований.

## 2026-10-22 — candidate: native menus/tags, multi-light, Live IPR

Latest user instruction explicitly authorizes implementing next menus/tags build, superseding earlier wait-for-next-stage note. Actual source: tags.cpp + all resources, top Cinecycles/Preview/Tags and Object Manager Tags/Cinecycles (runtime identifiers checked read-only in C4D2027). Camera panorama, Omni multiplier/radius and inherited object exclusion have actual exporter/worker paths. Temporary tag IDs1987654330..32 and command IDs1987654340..42; preview ID unchanged. Schema2/3 and features16/32, see ADR0006. Source also contains full-snapshot Live IPR with main-thread dirty tracking/debounce; Stop active while monitoring.

Candidate built SDK2026.3 warning-free; unit3/3, native16/16, legacy IPC23/23, progressive5/5, render-settings14/14 PASS. Native handles stable95 after initialization. Evidence: build/logs/native-client/20261022-tags, ipc/20261022-tags, progressive/20261022-tags, render-tags/20261022-final and shared-unit.log. Initial radius energy assertion with distant receiver failed because normalized flux nearly matched (ratio0.99995); fixture corrected to enclosing radius8m, final ratio0.361824. No implementation shortcut or upstream modification. Candidate worker is cycles-install/cinecycles_worker_tags.exe; active worker remains unchanged.

NOT INSTALLED: staged build/staging/menu-tags-20261022 and workspace outputs/Cinecycles-menu-tags-update.zip. Cinema remains running (last PID57476); do not replace loaded DLL. Installed plugin SHA022496545DBF8D486C4899D0E5A4D2044900A9BF84B78B7867C8CC11C63E1A41 and worker SHAA4C7BCEA3431BC100433FDB2E683B5525C1D54EBE3D9D4F92685322F93A17C8E. Installation/prefs/settings untouched. User must close Cinema before scoped backup/update; do not auto-restart.

Prior installed progressive panel was tested via visible UI on a detached saved test copy cinecycles-progressive-test.c4d: at4096samples/2048px Stop enabled, intermediate image visible, Stop transitioned to Cycles stopped, worker exited and Cinema responded. Those high settings remain in old panel after user Escape; tell user before another old render. Original bridge-fixture.c4d not overwritten; saved test clone remains active. Source GetHDirty matrix stamp was checked with undoable1cm test movement (766→767). This is not new LiveIPR/menu/tag host verification. New UI/resource parsing, undo/redo/save-load/clone, tag export on evaluated C4D objects, switching doc/Stop/close, C4D2026 host all pending.

## Menu/tags candidate installed — 20261022-193013Z

User confirmed Cinema closed. Process check found no Cinema/worker. Backed up only Cinecycles and own worker to `E:\VIBECODE\Cinecycles\build\backups\before-menu-tags-20261022-193013Z`. Installed 17 files from verified manifest, including all native tag resources. Plugin SHA `0030ba41ca7ab39f76fc13f45730f3bb41785e9566d4c3e9e824bc31bd535875`; worker SHA `f0e6005ac3307bd06e81dc09cd7b7b21ff95be765bf8e9c5757d2254985b36a6`. All installed hashes verified. No Cinema installation/prefs/other plugins changed. No automatic launch/restart. New-build host verification remains pending user restart.

## Источники для следующих этапов — 2026-10-22

Пользователь поручил запомнить DunHouGo/renderEngine для этапа материалов/текстур. В docs/REUSE_MAP.md сохранены ревизия64e28354ab6324d4832317968c2a4484dc49e800, конкретные модули, MIT-декларация и ограничения. Также просмотрен hayhamLT/PrevizRender ревизии8774fd38218861addac52fef6d293c40e590dd2f: debounce/coalescing/signature, scale/zoom, throttled progress, метрики и cancel tests. Исходники не перенесены; собственная разрешительная лицензия PrevizRender не найдена, THIRD_PARTY_LICENSES.md отдельно относит собственный код к Toy Robot Media. Пока это референс идей, не разрешённый к прямому включению компонент. DLL/worker/настройки Cinema не изменялись.

## 2026-10-22 — Preview responsiveness candidate and shading design

User requested acceleration and shader/Phong planning under GPLv3. preview.cpp now uses Maxon bulk OCIO/classic conversions per scanline, per-snapshot owned converter, private-copy then short locked pixel ownership exchange, two reusable bitmaps swapped through SDK ownership methods, no duplicate final conversion, Full/half/quarter/eighth preview scale and stage timings. Clean SDK2026.3 build; shared3/3 PASS. Worker/schema unchanged, no repeated unrelated GPU suite. Candidate SHA a83d58cc918b5878a2c8876c3b153f73f3ec0ef053a128540608bbeeb72653e2; staged build/staging/preview-speed-20261022. NOT INSTALLED, no measured speedup or new UI/color/cancel host PASS. Current loaded menu/tag version remains unchanged (Cinema running PID93204 at last check). Need user close for scoped own-plugin backup/update, then user restart and comparative host timings. No Cinema files/settings changed. Phong + material implementation decision recorded in docs/PREVIEW_SPEED_AND_SHADING.md: ready Lux CreatePhongNormals, Cycles corner normals (no vertex splitting), multiple material slots first, then limited Principled. These shading capabilities are planned, not implemented.

## Preview speed installed — 20261022-201441Z

User confirmed Cinema closed and requested rebuild/install, with host testing by user. Process guard found no Cinema/worker. Clean SDK2026.3 rebuild passed and matched staged DLL. Backed up own plugin to `E:\VIBECODE\Cinecycles\build\backups\before-preview-speed-20261022-201441Z`; installed and verified 16 files. Plugin SHA `a83d58cc918b5878a2c8876c3b153f73f3ec0ef053a128540608bbeeb72653e2`. Worker unchanged, no Cinema installation/settings/other plugin changes. No auto-start or host scene testing. User should test Preview scale, color, Stop and Live IPR. Phong/new shader implementation remains planned, not included.

## Live preview scale fix candidate — 2026-10-22

User screenshot confirmed Preview scale visible but incorrectly disabled after Start in installed speed build. Controls now permits scale while active; scale Command schedules coalesced restart after Cancel/Wait with no mutation of in-flight dimensions. Restart independent of live supports finite renders too; Stop and doc switch cancel queued restart. Clean SDK2026.3 build. Candidate build/staging/preview-live-scale-20261022, SHA bc9ef7b7cfc658ba4225bfd3b9739f82bdff6927aa88ea184af6e4425cd53606. Not installed (Cinema PID83888 still running); host test pending user. Worker/schema unchanged. No running Cinema/files/settings modified.

## Live scale fix installed — 20261022-202443Z

User requested focused scale/Stop check, then faster implementation using ready source references. Cinema/worker process check confirmed closed; no repeated rebuild or unrelated test suite. Process guard found no Cinema/worker. Clean SDK2026.3 rebuild passed and matched staged DLL. Backed up own plugin to `E:\VIBECODE\Cinecycles\build\backups\before-live-scale-20261022-202443Z`; installed and verified 16 files. Plugin SHA `bc9ef7b7cfc658ba4225bfd3b9739f82bdff6927aa88ea184af6e4425cd53606`. Worker unchanged, no Cinema installation/settings/other plugin changes. No auto-start or host scene testing. User should test Start then change scale and Stop. Keep subsequent verification focused on changed behavior; advance to native Phong/corner normals and material slots using ready LuxC4D/Cycles/Maxon references. Phong/new shader implementation remains planned, not included.

## 2026-10-22 — build2026.10.22.05 source-only; NO REBUILD

User reports installed live-scale build still sluggish/hangs and explicitly requests source fixes then Phong/shaders without rebuilding. Honor this: NO CMake/check.ps1/worker builds, no installation or host tests. Installed DLL remains bc9ef7b7cfc658ba4225bfd3b9739f82bdff6927aa88ea184af6e4425cd53606. No new binary package. Preview title now includes build ID2026.10.22.05 from build_version.h. Preview source converts in ~4ms row slices/16ms tick, polls scene100ms, preserves clone until final UI drain, joins once, and supports Stop/cancel while draining. Export debounce350ms; progressive CPU reserves2hardware threads. Main-thread clone/export and worker/session restart remain potential stalls: not claim hang fixed.

Source implementation adds explicit NormalTag/Phong corner normals with inverse transpose/winding/quad handling; existing native tags retained. Shader foundation: material slots per triangle, native texture tag order/polygon selections, uniform diffuse+luminance, ready Cycles Diffuse+Emission+AddClosure. Not Principled/reflection/textures/UV/node support. Schema4/feature64 extends snapshot and has size/range/index/normal validation plus atomic decode, legacy schemas preserved. Added source cases to existing scene_snapshot_tests but NOT EXECUTED. API/source inspection, clang-format(plugin/core) and diff-check only; compilation and actual images are unverified. Details docs/BUILD_2026_10_22_05_SOURCE.md. Next build must update both plugin and worker together; old worker refuses feature64. Keep verification short and targeted per user's preference.

## 2026-10-23 — Cycles roadmap and disabled [X] UI prototypes, source-only

User requested capability planning against official latest Cycles Manual and UI placeholders marked [X] for unimplemented parameters. Official HTML reviewed directly; latest title5.2LTS. docs/CYCLES_FEATURE_CATALOG.json records113 fields/17 groups plus3 Preview prototypes, scope/source/phase/status; docs/CYCLES_ROADMAP.md and workspace outputs/Cinecycles-development-plan.md are current action plan. renderer future controls go in collapsed Render Settings groups; camera/light/object controls in native tags. Material/shader support is a capability list, not fake global roughness controls. No duplicate native C4D parameter systems. All future IDs30000..32999 disabled centrally; group IDs34000+ remain expandable. Renderer Preview samples/scale1002/1003 and Max bounces1004 were unconnected: marked [X]/disabled with stable IDs. Preview own working settings unaffected, new placeholders never serialized/read by worker.

Next source build ID2026.10.23.01 (supersedes unbuilt .05/.06). Installed DLL unchanged bc9ef7b7cfc658ba4225bfd3b9739f82bdff6927aa88ea184af6e4425cd53606. NO BUILD, INSTALL, GUI or render tests. Continue honoring user's no-rebuild request. Static resource/catalog/label/disabled/read-path checks only. Shader4/time-sliced UI implementation from previous source-only work remains uncompiled/unverified. Priorities: P0responsiveness/session reuse, P1Phong/material slots/Principled, P2textures/lights/world, P3sampling/denoise/paths, P4camera/rays/film, P5geometry, P6AOV/devices, P7bake/delivery. Full latest Blender parity not promised; audit pinned Cycles APIs before each hook-up. [X] means not connected in UI, even if the engine has a default internally.

## Build2026.10.23.01 built at user request

User now explicitly requested build and will test host themselves, superseding prior no-rebuild instruction. Plugin/worker built successfully, plugin warning-free SDK2026.3; shared unit3/3 including new schema4 cases PASS. Fixed Maxon iferr blocks/style and const BaseSelect SDK API exposed by first compile. No broad GPU/host suite rerun. Packaged build/staging/build-2026.10.23.01 with complete res + matching worker; manifest checked. Plugin SHA ef19fbecdc90a38dce9284fcb03bfd7a55366540a5aa150cd63dba975b37a402, worker SHA 1aa37dd578e35f77cdd9b726bdb688d4307753d00edf002621c26c559bf0d4c6. NOT INSTALLED: Cinema running PID97968. Installed files unchanged. Need user close Cinema before scoped backup/update of both plugin+worker. No automatic launch/kill or scene testing.

## Build2026.10.23.01 installed — 20261022-211419Z

User confirmed Cinema closed. Process check found no Cinema/worker. Backed up only Cinecycles and own worker to `E:\VIBECODE\Cinecycles\build\backups\before-build-2026.10.23.01-20261022-211419Z`. Installed 18 files from verified manifest, including all native tag resources. Plugin SHA `ef19fbecdc90a38dce9284fcb03bfd7a55366540a5aa150cd63dba975b37a402`; worker SHA `1aa37dd578e35f77cdd9b726bdb688d4307753d00edf002621c26c559bf0d4c6`. All installed hashes verified. No Cinema installation/prefs/other plugins changed. No automatic launch/restart. New-build host verification remains pending user restart.

## Build2026.10.23.02 — Phong/Clay candidate, not installed

User confirmed Phong-related darkening. Fixed two source paths: SDK face-normal
reference now aligns transformed Phong/NormalTag normals with emitted winding,
including mirrors; worker fills flat corners with geometric normals when a mixed
mesh has ATTR_STD_CORNER_NORMAL. Priorities and authored corner differences retained.

Added Clay render ON/OFF button, default OFF. ExportOptions.clay overrides all
geometry assignments with linear0.8 diffuse / zero emission before material and
selection validation. No document/prefs/material edits. Existing light/camera/
normal behavior preserved. Reuses Scale's cancel/join/coalesced restart; Stop clears
restart and disables the button until completion. VideoPost defaults remain non-Clay.
No IPC/schema change. Header build ID2026.10.23.02.

SDK2026.3 plugin build PASS, no project warnings in output. Matching native worker
build PASS, candidate cinecycles_worker_phong-clay.exe. Focused black-box mixed-normal
fixture: prior installed worker FAIL relative L1=0.5000110498893544; candidate CPU
PASS L1=0, OptiX PASS L1=1.0003473519231812e-7. Two frames per backend, existing
test_worker IPC client reused. Initial sandbox run could not connect to the named
pipe; actual scoped native checks ran successfully outside that restriction.
No full suite, no live Cinema requests, no host/UI/exporter runtime PASS claimed.

Cinema was running PID102440 during preparation: installed plugin and default
worker hashes remain the build2026.10.23.01 values. Only build outputs and sources
changed. Staged matching plugin/resources/worker plus manifest, rollback originals
in build/backups/source-before-phong-clay-2026.10.23.02. Update both after Cinema
is closed; never modify installation/prefs/other plugins or auto-launch Cinema.

Manual next check: one scene with the same objects with/without Phong, explicit
NormalTag/hard edge, negative and nonuniform scale; Clay on/off while active and
Stop during pending restart. Export orientation, UI responsiveness and C4D2026/2027
host behavior remain unverified. Then shared PBR -> Cycles Principled, bounded
Redshift StandardMaterial adapter, UV/image textures and separate OpenPBR reader.

## Build2026.10.23.02 installed — 20261023-070500Z

User confirmed Cinema closed. Process check found no Cinema/worker. Backed up only Cinecycles and own worker to `E:\VIBECODE\Cinecycles\build\backups\before-build-2026.10.23.02-20261023-070500Z`. Installed 18 files from verified manifest, including all native tag resources. Plugin SHA `d11ccd935287a415771ee9284b7955cc1c9600de72310ff78b92ce78991717fe`; worker SHA `3fece66c641fa09417637fb631ca4d6dc6c94f6ca16afbdca4630c9239b58951`. All installed hashes verified. No Cinema installation/prefs/other plugins changed. No automatic launch/restart. New-build host verification remains pending user restart.

## Build2026.10.23.03 — own Principled material candidate, not installed

User confirmed installed .02 Phong and Clay working in C4D; this overrides the
earlier pending-host note for those reported behaviors (not a complete SDK matrix).
User clarified that authoring must not require buying or installing Redshift.
Own native Cinecycles Node Space now takes priority; RS/OpenPBR conversion optional
later. See ADR0007 for exact scope/contract.

Implemented Cinecycles > Materials > Cinecycles Principled, ordinary C4D node
material, own registered JSON descriptions, native Node Editor/AM data and Undo.
Nine real inputs; native viewport approximation and fast color swatches (sphere
previews not implemented). Uniform parameter export to ready Cycles Principled
node through schema5/feature128. Preserves native uniform Standard/Clay/material
slots/Phong. Rejects unsupported linked inputs and other node spaces explicitly.
No RS API/asset/license/render calls; no conversion or edits of existing materials.

SDK2026.3 plugin built warning-free after correcting version/API differences from
the public Maxon example; matching worker built. Shared unit3/3 PASS. Small real
worker checks6 PASS (CPU dielectric/metal/roughness/emission, OptiX, feature refusal).
Exact C++ client progressive schema5 PASS; old .02 worker refusal PASS. No full
legacy suite or live Cinema requests. Node Space/UI/Save/Undo and host2026/2027
behavior remain UNVERIFIED. Installed .02 binaries unchanged, hashes checked.

Candidate .03 staged with matching worker, full res/nodes, original Apache notices,
manifest and package. Cinema was running PID101460; no install, launch, kill or
prefs/installation changes. User must close Cinema before scoped update. Temporary
development plugin command IDs still require official allocation before publishing.

Next: short user check of menu/material creation, Node Editor/AM, assignment and
live scalar changes, save/reopen/Undo and Clay; then UV/image texture graph using
ready Cycles nodes and Maxon examples. Add optional RS/OpenPBR converter after own
authoring works independently. P0 persistent session/geometry deltas still pending.

## Build2026.10.23.03 installed — 20261023-075644Z

User confirmed Cinema closed. Process check found no Cinema/worker. Backed up only Cinecycles and own worker to `E:\VIBECODE\Cinecycles\build\backups\before-build-2026.10.23.03-20261023-075644Z`. Installed 21 files from verified manifest, including all native tag resources. Plugin SHA `2cc0c97d25f3b985f4e972b3605ba97133b3ecd54f83c755a317ba290f49d407`; worker SHA `4125352cd2c8b11a925bb01ade7f103ae82e400e644d5199b448f783bf819355`. All installed hashes verified. No Cinema installation/prefs/other plugins changed. No automatic launch/restart. New-build host verification remains pending user restart.

## Build 2026.10.23.04 — Material Manager creation and degenerate Phong geometry

User reported Invalid evaluated surface normal and requested material creation in
Material Manager > Create. Read-only live C4D 2027 inspection found Monstera
Deliciosa: 11656 triangles, 2201 with zero world-space area. All 28365 corners
of its surviving 9455 triangles had valid Phong normals. Four other evaluated
meshes (13199 triangles) had valid areas/normals. Scene was not modified.

Exporter now computes geometric Ng from the actual emitted winding before corner
normal access, skips zero-area triangles (even with distinct point indices), and
falls back to normalized Ng only for invalid corners on a valid surface. Existing
SDK Phong/NormalTag values, winding/mirror correction, material indices and all
other valid corners are retained. Non-finite area still fails with object/face
context. No worker/schema/BSDF change. Cycles Triangle::compute_normal is the
existing reference; normal evaluation remains SDK CreatePhongNormals/NormalTag.

Reused existing Maxon menu registration and material command. Live resource IDs
M_MATERIAL_MANAGER / IDS_MATERIAL_MANAGER_FILE identify Materials > Create;
Cinecycles submenu inserts once, containing Cinecycles Principled. Top Cinecycles
menu remains available. No menu layout/prefs files edited.

SDK2026.3 Release build PASS, no warnings. Focused live geometry diagnosis and
diff whitespace check PASS. No broad repeated worker tests (worker unchanged).
New DLL staged, NOT INSTALLED; Cinema is running. User must close it before
replacement. Host new-menu/render verification and C4D2026 check remain pending.

## Build 2026.10.23.05 — large scene transport; .04 normals/menu retained

Installed binary at diagnosis was still .03 (SHA 2cc0c97d25f3b985f4e972b3605ba97133b3ecd54f83c755a317ba290f49d407).
Thus repeated Invalid evaluated surface normal was from the old exporter; .04 was
staged only. No active document was available for a new scene census this turn.
.05 retains .04's zero-area rejection, Ng fallback for invalid surviving corners,
and Material Manager > Create > Cinecycles > Cinecycles Principled.

Removed prototype 1,000,000 point/triangle cap and faces*2 pre-estimate. Exporter
counts actual emitted triangles and bounds serialized data with a shared 256 MiB
snapshot budget. Decoder validates 64-bit byte extents before allocation. New
optional feature 1<<8 carries large scene snapshots through an immutable Windows
mapping. Control packets remain limited to 16 MiB. Client first negotiates support;
old worker returns UnsupportedFeature before mapping/send. Small snapshots retain
the prior inline path. Mapping lifetime/cleanup reuse existing Win32 frame transport
patterns. Rendering, mesh build, BSDF and core Cycles sources remain unchanged.

Ready references inspected: SDK2026.3 CreatePhongNormals/CalcFaceNormal and Blender
intern/cycles/blender/mesh.cpp corner-normal/native-triangle mapping. Existing Lux
Hierarchy stays. c4d_shader_introspect remains a material/port data reference, not a
geometry transport implementation. New scene envelope glue is own GPL3+ code.
See ADR0008 for negotiated descriptor/ownership/bounds.

Verification: plugin SDK2026.3 and worker builds PASS without warnings; shared unit
3/3 PASS including >1M vertices/triangles and truncation. Exact C++ client rendered
1,065,800 triangles / 534,361 points (66,097,380 snapshot bytes) on CPU, PASS. Large
progressive cancellation PASS, old .03 worker refusal PASS, small inline schema5
progressive render PASS. Seven malformed/unnegotiated/unavailable mapping cases
PASS. First test attempt in restricted environment could not launch worker;
approved standalone retry passed. No GUI/CLI Cinema launch, scene mutation, or
full repeated renderer suite. Host scene/menu verification remains pending.

Candidate staged, not yet installed at this entry. Next: scoped plugin+worker
replacement with previous hashes guarded and backups, user manual check in C4D.
Persistent Cycles session, geometry deltas/instancing and faster main-thread export
remain future work; 256 MiB is a bounded snapshot budget, not unlimited geometry.

## Build 2026.10.23.05 installed — 20261023-090409Z

Process guard found no Cinema/worker. Installed and reverified 21 plugin/resource/worker files from manifest. Backup `E:\VIBECODE\Cinecycles\build\backups\before-build-2026.10.23.05-20261023-090409Z`. Plugin SHA `07e812551ad4a18407c99ba1f0bf865539dda5315b5fb8c51a8daab3730a5778`; worker SHA `4c60fd29cfd9962c66af853cd5608fa01661644fefb2ddf02bee46fa4917da4e`. Only user Cinecycles directory and own worker replaced. No installation/prefs/other-plugin changes, no Cinema launch. Installer guide update had a Python default-encoding error after successful installation; guide fixed with explicit UTF-8 and all installed hashes reverified. User scene/menu check remains pending.

## Build 2026.10.23.06 — connected constants and viewport error isolation

User confirmed progress with .05, but connecting Color to Base Color triggered the
blanket connected-input rejection and reported a frozen/empty native viewport,
including after closing/reopening the document. Read-only inspection of the live
user graph confirmed SDK effective Base Color correctly resolved the connection:
(0.04490261524915695, 0.005140915047377348, 0.0015098644653335214). The Color node
output is ColorA; SDK propagated/converts to Color at the Principled input.

Removed the blanket wire rejection. Reuse GraphNode::GetEffectivePortValue<T>()
for direct values and SDK-resolvable constant node connections, per SDK graph.h
1820-1850 and official Maxon viewport example. Missing/nonconstant values still
produce an explicit render-export error; no fake texture evaluation or manual
shader implementation. Worker/schema/BSDF unchanged.

MaterialViewport::GetMaterialParameters previously propagated the same ReadNode
error to Cinema's viewport exchange. Adapted the official Maxon
NodeSpaceViewportMaterialExample::GetMaterialParameters iferr handler to return
MaterialExchangeInterface::LoadMaterialDefaults(_type) on failure (without demo
DbgStop). This isolates transient/unsupported graph errors from viewport material
queries. MaterialSwatch initialization also returns a safe bounded neutral swatch
on graph errors. Export stays strict. This is a concrete fault in the viewport
error path; it is not yet proof that it is the sole cause of the reported persistent
viewport freeze. User must check close/reopen and redraw after loading .06.

SDK2026.3 Release build PASS without warnings; diff check PASS. Live graph read
verified connected effective value, not new-DLL rendering. No repeated worker
suite: transport/shading unchanged. No edits to working scene/materials, no Cinema
launch or restart. Candidate staged; installation deferred while Cinema runs.
Retains .05 large-scene transport, .04 normal fix and material-creation menu.

## Build 2026.10.23.06 installed — 20261023-092203Z

User confirmed Cinema closed; process guard passed. Installed 20 verified plugin/resource files, backup `E:\VIBECODE\Cinecycles\build\backups\before-build-2026.10.23.06-20261023-092203Z`. Plugin SHA `4e20d8140e9793443c46ae35313b92b2d8991d3c318c2e58ef93b06b716ffc46`. Worker unchanged. No rebuild, test run, Cinema launch, preferences or application installation changes. Host verification pending user.

New user rule: ask permission each time before a new build for replacement/testing. This installation used the already-built .06 and user confirmation that Cinema was closed.

## 2026.10.23.07 SOURCE ONLY — native Area, Render Settings dimensions, IPR scheduling

User requested Area Light using native C4D controls, removal of Preview Width,
Blender-based responsiveness improvements, and reported material color range error.
Source changes prepared; NOT built, NOT tested, NOT installed. Explicit user
permission is required before any new build/testing; installed .06 remains intact.

Native Olight Area Rectangle/Disc maps to existing Cycles AreaLight, using C4D
color/brightness, native dimensions, transform and Show in Render. Disc uses native
Size X as diameter (LuxC4D reference); object X/Y scale can make an ellipse. Existing
Cycles multiplier applies; new native tag angle CC_LIGHT_SPREAD is area-only,
default pi. Omni radius is Omni-only. Other volumetric/object/line area shapes,
Spot/Sun and full native lighting equivalence remain unsupported. Photometric
energy calibration and direction must be checked in host; current numeric energy
convention follows existing Omni bridge. No custom light object or emitter mesh.

Schema6 extends light stride 28->84 bytes: legacy pos/strength/radius at 0..27,
type u32 at28, unit basis u/v/normal float3 at32/44/56, sizeU/V/spread float at68/72/76,
visible u32 at80. Schema5 material stride52 and corner normals retained. HELLO flag
1<<9 required in addition to Principled support, old worker refused before send.
Mapped scenes from .05 remain supported. Decoder checks lengths/types/finite unit
basis/sizes/spread/visibility; reference-based area adapter uses ready Cycles class.

Width widget removed. Preview reads both RDATA_XRES/YRES divided by Preview scale;
shared 16-megapixel frame bound retained with actionable message. Native non-square
pixel aspect remains unsupported by scene bridge.

IPR Publish uses TryAcquireSRWLockExclusive, deferring a busy frame (Blender draw
try_lock principle). Replaced indefinitely renewed 350ms quiet debounce with 80ms
quiet interval or 150ms since first pending edit, after current worker joins.
This cannot prove live updates inside a C4D modal mouse drag: native dialog timers
may be delayed. Full clone/export and worker startup remain and can dominate.
Blender's decisive path uses persistent Session, sync_recalc, ready_to_reset,
scene mutex try_lock, Session::reset/start and set_navigating. Persistent worker,
transform/camera delta messages and a safe host update hook remain next work.
No viewport/document API calls are moved into a worker thread.

Material export now validates finite bounded values before limiting linear
reflectance to [0,1] and negative emission channels to zero; HDR emission retained.
This handles out-of-gamut OCIO channels/overbright reflectance without aborting,
but the screenshot's exact source material was not inspected and cause is not
confirmed. Clipping alters out-of-range colors; NaN/Inf still fail with material name.

References read locally: SDK olight.h, LuxC4D area shape export, pinned Blender
intern/cycles/blender/light.cpp and session.cpp, pinned Cycles scene/light.h/.cpp.
Prepared focused schema6 unit cases and worker Rectangle/Disc/refusal harness; none
executed. Build number in source .07 is a candidate, not an installed binary.

## Build 2026.10.23.07 installed

{"version": "2026.10.23.07", "status": "installed_verified", "backup": "E:\\VIBECODE\\Cinecycles\\build\\backups\\before-build-2026.10.23.07-20261023-095506Z", "plugin_sha256": "d502c508de284e873353d261e76e5f2adca06ea0980467ea5536366df286c31c", "worker_sha256": "a341b8959bf3bc0aecee5f7f7dcfd8033cace29c3484b3ab1fe44aa6535c0337", "old_worker_sha256": "4c60fd29cfd9962c66af853cd5608fa01661644fefb2ddf02bee46fa4917da4e", "verified_files": 21, "host_verified": false}
User permission received before build and tests. Only Cinecycles plugin/resources and own worker replaced; Cinema installation and prefs untouched. Host check pending.

## 2026-10-23 — .07 user confirmation; .08 persistent IPR SOURCE ONLY

User now reports .07 works and requests responsiveness like Blender. This is
general host confirmation from the user, not an instrumented performance result.

Prepared .08: persistent worker/Session, stock Cycles interactive scheduler,
revision mailbox and stale-frame filtering, native editor-move CoreMessage path,
first-frame backpressure, reusable camera/lights/shaders/mesh and topology-aware
BVH update. Layout changes conservatively recreate Session. Details and remaining
clone/export/modal-drag limitations: adr/0009-persistent-ipr.md.

Source build title incremented to 2026.10.23.08. Focused worker/native-client
regressions prepared but NOT executed. No build, test, installation, Cinema launch,
live scene change or dependency modification was performed for .08. User requires
permission before each build/testing candidate; request it after source review.
Installed plugin/worker remain the confirmed .07 pair. Untracked test-2.c4d and
test-scene.c4d are user files and were not modified.

## 2026-10-23 — .08 installed for user visual review

User authorized build/tests, then explicitly requested installation despite the
unresolved visual comparison and asked to always display future visual results.
Plugin and worker compiled; shared tests 3/3 passed. Persistent CPU harness kept
one Session across three revisions, but edited vs fresh offline frame differed
by max 0.011775221675634384 (threshold .001): FAIL, not resolved. No further tests
run after user chose manual review. Earlier harness did not save its images;
future visual tests must save and show images, including failures.

Cinema/worker processes absent at replacement. Installed plugin SHA256
2e3e4b709c6710046fe530b820e8b162b90e57f794ec353857ac1bacbbfb9626;
worker SHA256 c5ceaa11cb6bebf680c282a3ff312df98d24c379eb9e225c31d6d80b1724b349.
Build ID 2026.10.23.08 verified inside compiled plugin. Both installed hashes
match candidates. At replacement worker already matched .08; origin of that
earlier replacement unconfirmed. Verified .07 worker recovered from area-ipr
candidate for complete backup pair. Backup:
build/backups/before-build-2026.10.23.08-20261023-185719Z.
Only own plugin binary and worker replaced. Resources, Cinema installation and
preferences unchanged. Host responsiveness and visual correctness await user.

## 2026-10-23 — .09 host capture cache, source only

Prepared cached updates for camera, native lights, supported object transforms
and existing shader parameters. Reuses LuxC4D/export evaluators and the existing
Cycles Session sync. Stable material slots prevent equal-valued sources from
sharing an editable identity. Cached transforms preserve inverse-transpose Phong
normals, with full export on singular/parity changes. Conservative admission and
invalidation keep unknown dependencies on full capture. Details/acceptance cases:
adr/0010-preview-capture-cache.md.

Important: full snapshot copying/IPC/worker decoding remains. This is not compact
delta synchronization and is not measured Blender responsiveness. Per-capture
console timings now distinguish cached and full exports. OCIO export converters
now have scoped cleanup. Source title bumped to 2026.10.23.09; installed .08 pair
unchanged. Prepared visual harness saves comparison images before failure; prior
.08 pixel mismatch remains unresolved, threshold unchanged.

Only source/docs inspection and formatting/whitespace review performed. No new
build, render, tests, installation or Cinema launch. Ask user before .09 build
and testing as requested; show every visual result. Existing user artwork/icons
and test scenes were not modified.

## 2026-10-23 — .09 built and installed for user review

User explicitly requested applying the FunRay findings, building, and notification
when to launch Cinema. Reviewed original FunRay source; see FUNRAY_REFERENCE.md.
Source processor initially rejected one unbraced iferr_return and flagged nested
loop indentation; fixed these. Release plugin build then succeeded without project
warnings. Installed candidate SHA256
f339b2ffcc7f9f34ffc0c54aa2575f24e2cd6af8d580a51400d64c9a6052b21a
matches built plugin. Worker remains .08 SHA256
c5ceaa11cb6bebf680c282a3ff312df98d24c379eb9e225c31d6d80b1724b349.
Cinema/worker processes were absent at replacement. Backed up installed .08
plugin and worker at build/backups/before-build-2026.10.23.09-20261023.
Only own user-plugin DLL changed; Cinema installation and preferences untouched.
No host or visual test has run on .09 yet. .08 standalone pixel mismatch remains
unresolved. User should launch C4D 2027 and test cache controls/appearance; show
all obtained visual results in chat.

## 2026-10-23 — .10 source response to viewport drag stalls

User reports Cinema viewport freezing while mouse is held and a delayed IPR
update on release. Inspected RhinoCycles' queued change and render-loop sync,
and CyclesForMaya's batch XML export. Found Cinecycles CoreMessage invokes the
entire Timer synchronously in native move notifications. Prepared .10 source:
CoreMessage only records move time; Timer defers capture/bitmap conversion until
180 ms after the last move, and progressive worker launches below normal process
priority. See adr/0011-viewport-interaction.md for evidence and tradeoff.
Not built, tested or installed; .09 remains installed. Ask before build as
requested. Host responsiveness during C4D modal dragging is unverified.

## 2026-10-23 — .10 built and installed for user drag test

User confirmed Cinema closed and authorized build. SDK2026.3 Release plugin
compiled without project warnings. Shared native tests passed 3/3. No Cinema
host or visual test was run by the agent. Installed own user-plugin DLL SHA256
3b18a9cc5c98a66ef57ec5cdac698017590820b2d5541f97652731b39e9998b3,
matching candidate; embedded build ID 2026.10.23.10 verified. Worker remains
unchanged (.08 SHA256 c5ceaa11cb6bebf680c282a3ff312df98d24c379eb9e225c31d6d80b1724b349).
Cinema/worker were absent at replacement. Saved .09 plugin and worker at
build/backups/before-build-2026.10.23.10-20261023. Only own DLL was replaced.
User can launch C4D 2027. Compare drag responsiveness with IPR on/off and
capture/log any visual test result for in-chat display. The earlier .08 worker
image difference remains unresolved; host speed and output correctness unknown.

## 2026-10-24 — .11 drag-response source candidate

User confirmed .10 still waits for mouse release and identified modal event and
display-path risks. Removed the held-button/180 ms capture and publish gates;
added hidden C4D Draw hook camera observation, 80 ms coalescing, phase timestamps
and cached-scene updates during drag. Full clone/export is still deferred for
dirty geometry/materials during a held drag. This source has not been built,
installed or host-tested. Modal timer delivery and GeUserArea publication remain
empirical limitations; do not claim Blender-like live dragging yet. Ask before
building/testing, and show every visual result to the user.
Subsequent pre-build review confirmed the .11 Draw hook only feeds the dialog
timer, and object moves still rewrite one combined world-space mesh. Do not
build .11 as a responsiveness fix. Corrective design and acceptance gates are
recorded in adr/0012-direct-ipr-updates.md.

## 2026-10-24 — .12 diagnostic IPR build

User requested a minimal behavior-neutral timing build. Reinstated .10's
held-button/180 ms capture and publication gates in the source; removed the
unshipped .11 camera-probe restart path. Added a hidden SceneHook Draw logger,
Timer and actual GeUserArea DrawMsg records, plus native editor-move records.
Each row uses GetTickCount64 milliseconds, thread ID, BaseDraw identity,
selected Render View flag and Win32 mouse-button mask. Draw calls on C4D's main
thread also query GetInputState with BFM_INPUT_DONTDEQUEUE; other threads use
sdk_buttons=-1. A bounded 32768-row ring is saved as CSV in the OS temp folder
at Stop/close. No redraw or worker-synchronization behavior is added.

SDK2026.3 Release plugin compiled successfully after fixing the local
SceneHook disk-level constant and Maxon source processor's enum requirement.
No C4D host or visual test was run by the agent. Candidate SHA256
380196294ce43295a7782e13f767294593adff798e9e0e2957ae74e7cf06d018
was installed to the existing user Cinecycles plugin folder after confirming
Cinema and worker processes were absent; installed hash matches. Previous .10
DLL was saved at build/backups/before-build-2026.10.24.12-diag-20261024.
Worker, Cinema installation and preferences were untouched. User can launch
C4D 2027, start Live IPR, hold a viewport drag for several seconds, then press
Stop; the console prints the temp CSV path. No visual result exists yet.

## 2026-10-24 — .12 host trace reviewed; .13 redraw probe staged

Read the user's 100.047-second .12 CSV. Kind 4 is EVMSG_ASYNCEDITORMOVE. There
were 2095 Draw calls (555 off-main), 2713 Timer callbacks, 40 actual panel
DrawMsg calls and 334 editor-move notifications. A button-transition parser
found 14 held segments (9.56 s total), with zero panel DrawMsg and only 12
Timer calls inside them. This directly confirms the panel paint bottleneck;
see adr/0012-direct-ipr-updates.md for the interpretation and caveat on segment
grouping.

Built diagnostic .13 plugin and worker, staged under
build/staging/2026.10.24.13-redraw-probe. Main-thread Draw now requests
GeUserArea::Redraw(false) at most every 100 ms during a held drag, and the CSV
records request versus actual DrawMsg. Full-scene queue/transport/progress
milestones are logged; the worker logs its actual session.reset in a separate
temp CSV. No lightweight mailbox exists yet. Candidate SHA256 plugin
388b79f38f11adc1a2f454d4e399b4000ede7dff121710fcfff209f874029d9f,
worker ee24e8366a5c108b8cda9dc9b2cde58cbdd87a23a5834f2dbc6f6de00ee4f56b.
Cinema was running during preparation, so .13 has not been installed or host
tested; installed .12 and .08 worker remain untouched. Before replacement,
confirm Cinema/worker are closed, back up both installed components and verify
hashes. No new visual result exists to display.

## 2026-10-24 — .13 installed for the user's drag trace

After the user closed Cinema, verified no Cinema 4D or cinecycles_worker
processes were running. Backed up the installed .12 plugin and .08 worker to
build/backups/before-build-2026.10.24.13-redraw-probe-20261024, then replaced
only the Cinecycles plugin DLL in the user plugin folder and the worker EXE in
build/cycles-install. Installed SHA256 hashes match the staged .13 values
above. Cinema installation and preferences were untouched. No C4D host or
visual test has been run on .13 yet; the user can launch Cinema for that test.

## 2026-10-24 — .13 user trace analyzed; additional trace source prepared

Read the user's Cinecycles-IPR-123064-355025312.csv and matching worker trace
Cinecycles-worker-106228.csv directly. 68/102 panel DrawMsg callbacks occurred
with a mouse button held after the new main-thread Redraw requests. However,
Publish is still gated by !editorMoving, so these callbacks do not prove fresh
pixels. All 16 complete-scene queue events occurred with no button held.
Revisions 2-16: queue-to-first-host-frame 531-859 ms (median 594); actual
worker reset marker to first publication 46-141 ms (median 47). Kind 10/11
are host send boundaries, not reset. Full findings/legend/next functional
slice are in adr/0012-direct-ipr-updates.md.

The ~1 s after-release delay is not a fixed one-second constant: mouse/180 ms
editor-move exclusion, 80/150 ms coalescing, displayed-first-frame gate and
main-thread clone/export precede kind 6. The supplied last-capture timing is
clone=16/export=640 ms; it cannot establish every drag's capture duration.

Prepared source-only observability: camera_generation/fingerprint from the
same camera selection/wire conversion as full export, CSV kind names,
capture boundaries, bitmap commit and actual displayed revision/sequence,
publish slice boundaries, actual revision in progress callbacks, and worker
receive/decode/reset/mesh-reuse milestones. No scheduling/capture policy was
changed. No build, new render or visual test was run. Installed .13 plugin
and worker remain the user's current pair. Ask before the next build/tests;
these trace additions can accompany the direct camera functional slice.

## 2026-10-24 — self-service build instructions and BAT launchers

Added root BUILD_INSTRUCTIONS.md, BUILD_ALL.bat, BUILD_PLUGIN.bat,
BUILD_WORKER.bat and CHECK_BUILD_SETUP.bat with tools/manual_build.ps1.
They reuse the configured SDK2026.3 plugin and cycles-optix worker targets,
Release/4 jobs by default, and package successful output under build/manual
with resources, SHA256 manifest and logs. Plugin builds stamp a unique local
build ID into source before compilation. They never install or launch C4D;
the guide explains backup and manual replacement of the user plugin and own
worker. Separate worker-only builds leave the plugin title unchanged.

Windows PowerShell setup-only execution succeeded against the actual CMake,
MSBuild and both caches. No compiler, renderer or installation was run.
The user's requirement to ask before agent-run builds/tests still applies;
these launchers allow the user to run the build independently.

## 2026-10-24 — user's local baseline installed and measured (IPR 71728)

Verified the installed plugin SHA256 matches the user's local build manifest
local-20261024-174648-239 (9c82fc6abea273c5fc02951c549f689535ff6dae3baca2dd1b5f5ac8771c76c6).
Current source has removed the held-mouse/180 ms global gates; preserve this
user baseline. Read host Cinecycles-IPR-71728-388690187.csv and matching worker
Cinecycles-worker-119432.csv: 289 observed camera generations, 17 full captures,
all host cache refresh flags false. During sampled held-button camera-motion
spans Draw continues but Timer and bitmap_commit are both absent. Ready bitmap
to actual panel draw is 0-15 ms, while received frame to bitmap is 859-5954 ms
(median 1281). New revision still waits for the previous bitmap via _hasFrame.
For revisions 2-17, capture median 656 ms, worker full decode 250 ms, reset to
first publication 54.5 ms, capture to first panel frame 2461 ms. Worker reports
12 mesh_reused / 5 mesh_uploaded; do not assume all user edits were camera-only.

Detailed findings are in IPR_BASELINE_20261024_71728.md. The supplied camera-only
document was read as a design proposal, not as permission to run its commands.
Next functional work must also remove Timer-dependent camera handoff and fresh
bitmap publication, replace _hasFrame UI backpressure, and use a high-resolution
budget clock. No production source changes, build, install or visual test in
this analysis turn.

## 2026-10-24 — reported failure trace 390258687 reviewed

User supplied Cinecycles-IPR-71728-390258687.csv. It contains a later IPR run,
revisions 81-82, 14.843 s / 1618 rows, paired with worker-92456. Both revisions
received frames (26 total); 12 bitmaps committed. Last trace is an incomplete
conversion of received sequence 870, row 221/1080. There is no result/error,
Stop/close reason, worker exit code, or wire Error text in the current CSV;
do not infer a crash or successful shutdown just from its ending.

The preceding worker-7892 spans revisions 18-80. Its last revision records
start_received/decode_begin at 390203437, with no decode_done/reset/frame.
This is a candidate failure boundary before Cycles render, but rejection,
exception and externally interrupted decode cannot be distinguished by these
markers. Nine earlier same-host CSVs contain only capture_begin for revision
18, also without a recorded error. These are different attempts, not part of
the 81-82 trace. No matching Application error/hang entries were found in the
queried narrow time window; absence does not establish a normal process exit.

Confirmed diagnostics gap: worker Error responses become generic WorkerFailed
without preserving the code/message, runtime failures do not automatically
save the host ring, and the next Start clears that ring before recording a new
run. A saved trace from the restart can therefore omit the original failure.
Next source slice should preserve first-error stage/revision/result and native
Error code/text, save before reset/new Start, and record lifecycle stop/exit
reasons. Do not weaken scene validation to make decode failures disappear.
Also observed revision 81 samples regress 1840->0 at final completion; track
separately as a progress-report issue, not evidence of the failure cause.

Asked the user for the visible failure symptom/error text. No source/build/
installation/render changes were made in this analysis.

## 2026-10-24 — direct camera IPR .14 source candidate

User authorized backup and implementation. Before edits created and CRC-checked
build/backups/before-direct-camera-ipr-20261024-221542/Cinecycles-before-direct-camera.zip
(141 files, source plus installed plugin/resources and worker; SHA256 inventory
inside). The Cinema installation and currently installed binaries were not changed.

Source candidate 2026.10.24.14-camera-ipr implements optional v1 feature 2048 /
UpdateCamera=12 with fixed 96-byte validated payload and full-scene base revision.
Main-thread Draw now observes camera values and publishes a latest-wins fixed
slot, reusing existing full-scene queue arbitration. Transport wakes independently
and coalesces updates (160 ms); after 300 ms quiet it sends full resolution again.
Interaction buffers cap the longest edge at 192 pixels / 4 samples. Geometry,
light/material/settings/time/view changes and unknown dependencies retain full
capture, deferred during held mouse interaction. Known native primitives,
polygons, Figure and control objects have a bounded camera-independent dirty
guard; expressions/unknown generators fall back conservatively.

Worker reuses the existing cancel/drain/ACK/join barrier. UpdateCamera applies
SyncCamera in the render thread, under scene mutex, to the retained Session;
no complete snapshot decode, geometry comparison, mesh or shader rebuild. A
synthetic headlight follows the camera only when exported as that fallback.
Legacy persistent workers receive full snapshots when feature 2048 is absent.

Removed _hasFrame from restart admission. Revision activation is transport-owned;
bitmap commits recheck that revision under the pixel lock and cannot finish
after a newer activation. Actual frame dimensions follow pixel ownership.
Main-thread Draw and Timer both pump reentrancy-protected presentation slices
using QueryPerformanceCounter (2 ms while held / 8 ms idle). Bitmap drawing and
ownership exchange also have a separate reader/writer lock. C4D SDK objects stay
on the main thread. See adr/0013-camera-command-and-presentation.md.

Prepared codec/invalid-value tests, native camera and legacy fallback modes,
and a worker camera/settle/full-update image regression saving both images.
At this checkpoint no build or test has run: source diff whitespace and Python
syntax only have been checked. Requested the user's required permission for
building and short CPU/OptiX checks. All visual test results must be displayed
if those checks are authorized and run; no host acceptance is claimed yet.

## 2026-10-25 — .14 built, verified and installed for user testing

User explicitly authorized build, replacement and testing ("собери, замени,
потестим"). Built cached SDK 2026.3 Release plugin, Cycles/OptiX worker and
shared/native tests. Fixed SDK source-processor rejection of a combined array
declaration and its new one-line-if style warnings; final builds exited 0
with no new project warnings. No SDK/upstream files were changed.

Checks, all exit 0:
- Shared CTest protocol_v1/pass_buffer/scene_snapshot: 3/3 PASS.
- Native --camera: full -> camera -> full, cancel/Stop PASS.
- Native --camera-fallback against backed-up pre-camera worker: PASS.
- Existing native --persistent update/resize/Stop: PASS.
- Python test_camera_ipr.py CPU and OptiX: invalid camera rejection, retained
  mesh/no snapshot decode on camera revisions, reduced interactive buffer,
  full-resolution settle, subsequent geometry update, old-feature handshake,
  idle Stop and same-worker lifetime PASS. Interactive test render completion
  took 49 ms CPU / 46 ms OptiX on its small fixture; these are not host timings.
  Updated full scene vs fresh offline reference maximum pixel difference:
  CPU 0, OptiX 5.960464477539063e-08. Both outputs and difference images were
  saved and displayed inline, as were camera-settled frames for both devices.

Evidence: build/logs/camera-ipr-14/{cpu,optix,native-camera,native-fallback,
native-persistent}; source backup remains the pre-edit zip noted above.
Before replacement created and hash-verified a fresh installed-plugin ZIP and
worker copy in build/backups/before-install-camera14-20261025-000418.
Cinema and worker were absent both before backup and immediately before copy.
Replaced only the own user-plugin Cinecycles.xdl64 and cycles-install worker
EXE; the 19 resource files matched and were not changed. Cinema installation,
preferences and runtime dependencies were not modified or launched.

Installed build: 2026.10.24.14-camera-ipr.
Plugin SHA256: 086C67CD881D973169AEDE4DF7A79760DA0D6820AA7188C18C3BF2F09FC40E0D.
Worker SHA256: EEBD8C092B7C4F7850ACA7DE4F369765FA9F973D4EC83472F7518B3338344B55.
Both installed hashes match staged binaries; DLL contains the .14 build ID.
Receipt: build/staging/2026.10.24.14-camera-ipr/install.json.

Host acceptance is still pending: user must launch Cinema, verify title,
hold camera navigation and confirm new panel frames before mouse release,
then full-resolution settle. Trace queued/consumed/sent camera revisions and
bitmap commits during held interaction. Unknown generators/expressions and
non-camera changes retain the conservative full-scene path; this release does
not claim matrix-only movement of objects/lights or full Blender parity.

## 2026-10-25 — PLAN-15 revised after external motion analysis

User rejected .14 as a baseline; do not create another .14 backup. Existing
pre-.14 source/installed baseline remains preserved in the previously verified
before-direct-camera-ipr archive (local-20261024-174648-239). Installed files
were not changed during this documentation update.

Created docs/PLAN-15.md from the latest agreed incremental-scene plan, compared
with E:/VIBECODE/C4D Cycles IPR Motion Debugging.md and checked against SDK
2026.3, pinned Cycles and the official Maxon renderer/IPR discussion.
Confirmed kind 4 = EVMSG_ASYNCEDITORMOVE in CoreMessage; kind 5 = explicit
main-thread Redraw(false) request with own 100 ms throttle. Panel paint and
fresh bitmap commit remain separate acceptance events.

Plan retains minimal ID/epoch/scene_revision/render_revision/ACK/Reload and
presentation foundation before camera; main-only SDK access, Draw plus Timer
and editor-move fallback, independent trailing/settle, bounded first-sample
protection, per-object local geometry and absolute parameter/range patches.
It rejects forced lock-free implementation, blind priority changes, removal
of first-sample protection and reliance on SpecialEventAdd to bypass modal
input. Matrix is explicit: 5 normal sources x 3 transform cases x 2 scale
cases = 30. Independent state comparison precedes image-only conclusions.

No production source edit, build, render, host test or installation occurred.
Next work: implement the agreed foundation/presentation and camera slice on
the preserved baseline, then request permission before any new build/test.
## 2026-10-25 — PLAN-15 presentation budget and camera-source corrections

User requested six documentation corrections; updated docs/PLAN-15.md and its
published Markdown copy. Clarified that .13/.14 DrawMsg during drag followed
our explicit kind-5 redraw requests and does not by itself prove fresh frames.
Maxon's custom-pipeline/EVMSG_CHANGE guidance is distinguished from our own
modal-drag observations. EVMSG_CHANGE is now an explicit ordinary-edit trigger;
CoreMessage handlers mark work, Draw/Timer service it safely. Editor-move is
supplementary and is known to be absent in some drag periods.

UI conversion budget is aggregate per shared 100 ms window (2 ms interaction,
8 ms idle), not multiplied per Draw; actual consumption/overruns are logged.
Added warm lightweight camera-observation -> SceneAppliedAck target P95 <=150 ms,
separate display latency and non-blocking FPS reporting target >=5 new frames/s.
ACK still means actual application; first-sample protection is retained.
Interactive long edge/samples are live-configurable (defaults 192/4), with
requested/effective settings in logs and actual quality visible in the panel.

User explicitly chose Render View as default camera source; Stage is only used
in the explicitly selected Final Camera mode. Plan includes source identity,
multiple-view/Stage verification and hidden-view fallback as host acceptance.
No host scenario was run in this documentation change. No production source,
binaries, installed files, builds or render tests changed; no .14 backup made.
## 2026-10-25 — PLAN-15 slice 1a source checkpoint (NOT built/installed)

User authorized a bounded first slice before continuing the larger plan. Source
baseline is the verified pre-.14 archive (local-20261024-174648-239). No new .14
backup was made. Restored the .13 native client/protocol/worker and associated
protocol/native fixtures; .14 optional feature 2048 is not active. Its unused
camera codec/Python fixture and ADR remain historical, not current acceptance.

Source candidate ID: 2026.10.25.15-foundation. Preview now has native Reload with
an explicit local epoch and ReloadRequired state, asynchronous cancellation and
zero-time completion polling before a manually requested new full load. Removed
the timer-driven full-snapshot replacement path and its _hasFrame/coalescing
gate. Until the next slices connect deltas, monitored edits conservatively mark
ReloadRequired and stop the old render instead of exporting automatically.
DisplayingSnapshot means an actual bitmap commit, never SceneAppliedACK.

Draw (main only) and Timer share an 80 ms observation throttle and aggregate
presentation allowance: 2 ms/100 ms while interacting, 8 ms/100 ms idle. Full
SDK-call overruns are charged and logged. Off-main Draw is trace only. Front
bitmap ownership exchange uses try-lock against DrawMsg readers. EVMSG_CHANGE
and editor-move handlers only flag/trace notifications. Render View is the
default preview camera mode; Stage requires explicit Final Camera mode, while
offline rendering keeps Stage priority. Geometry/Phong remains the .13 baked
path; no local-geometry rewrite or normal-matrix acceptance has happened.

Static source/diff review only. Unit fixtures for local lifecycle/budget were
written and registered but NOT run. No compilation, worker run, render, host
test, install, Cinema launch or commit. Installed .14 DLL/worker are unchanged.
Next: ask permission for source compilation/unit checks, then implement the
entity registry + negotiated wire epoch/revisions/SceneAppliedACK and camera
mailbox/transport/settle before claiming interactive delta IPR. Exact remaining
work and known limitations are in docs/PLAN-15-CHECKPOINT-1.md.

## 2026-10-25 — .15-foundation built, unit-checked and installed

User explicitly authorized plugin build, installation and unit checks; user will
perform the Cinema host interaction. Ran tools/check.ps1 -Target all -Suite unit
with official SDK2026.3 Release. Initial compile identified mixed cinema/maxon
String addition and two missing else blocks; fixed only Preview string/block
syntax. Final plugin/configure/shared build exit 0 with no new build warnings.
CTest protocol_v1, pass_buffer, scene_snapshot, preview_foundation: 4/4 PASS,
0 failures, 0.87 s. Native IPC/render/GPU/host suites were not run.

Verified expected 2026.10.25.15-foundation ID in both header and built DLL.
Reused the preserved .13 worker EXE; verified its bytes/SHA against the existing
backup-manifest plus nine unchanged .13 source files. No Cycles rebuild and no
new .14 backup. Staged 19 resources; all matched the installed resources.

Cinema/worker were absent at preflight and immediately before replacement.
Installed only the own user-plugin Cinecycles.xdl64 and cycles-install worker.
Resource replacements: 0. Cinema installation, preferences, SDK/upstream and
runtime dependencies were not modified. No Cinema launch or commit.

Installed DLL SHA256: ABDB421D119E4B38245392A79F09ABE48FE0BB16CB7FD2E89B0AC873F65E6481.
Installed worker SHA256: A37C8D13D6D63403AEA66DE70809DB936195C87FC2E722AFA97B70A656CA8E37.
Both installed hashes match the staged package. Evidence:
build/logs/plan15-foundation; build/staging/2026.10.25.15-foundation/install.json.

Host acceptance is pending: title, Start/frame, conservative ReloadRequired on
camera/scene edits, explicit Reload/new epoch/new frame and Stop. This slice
intentionally does not apply camera/parameter deltas. Next development remains
registry + negotiated epoch/revisions/real ACK, then camera mailbox/trailing/
settle and in-drag fresh-frame acceptance. Ask again before the next new build.


## 2026-10-31: .46 Render Settings / native PV / NET — source only

 2026-10-31. **Исходники подготовлены; сборка, автоматические проверки,
Cinema/worker, сеть и установка НЕ запускались. Установленная .45 не заменялась.**
Ни один новый путь не имеет статуса host PASS.


Details: RENDER_SETTINGS46_CHECKPOINT.md; RENDER46_COMPATIBILITY.json. No build/test/host/install was run.
