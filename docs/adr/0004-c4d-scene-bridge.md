# ADR 0004: адаптация LuxC4D и SDK к bridge VideoPost → worker

Дата: 2026-10-22. Статус: собран SDK 2026.3; общий C++ IPC-клиент проверен вне C4D. Старый мост вызван в C4D 2027, но изображение не прошло проверку и произошёл GUI crash. Новая последовательность callbacks не установлена и не проверена в host.

## Повторное использование

- LuxC4D SHA `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`: `luxapiconverter.cpp` callbacks Alloc/Free/CopyTo/Do, `Hierarchy::Run`, наследование render visibility и material, выбор stage/render/editor camera, разворот winding; `luxc4dcameratag.cpp` коррекция FOV по меньшей стороне; `utilities.cpp` отдельный запуск внешнего renderer с аргументами.
- Реальное построение вычисленной иерархии выполняет существующий Maxon `Hierarchy` с `BUILDFLAGS::EXTERNALRENDERER`. Свой обход кэшей/генераторов не создаётся.
- Официальный SDK 2026.3 `plugins/example.image/source/examples_ocio.cpp`, OcioAwareRenderer::Execute: получение VPBUFFER_RGBA, SetLine и OcioConverter. `c4d_videopostdata.h` задаёт последовательность callbacks. Срез после host FAIL адаптирует [официальный custom-renderer пример Maxon](https://developers.maxon.net/forum/topic/11774/renderengine-showing-rendering-process/4): RENDER/open вызывает SkipRenderProcess, INNER/open запускает worker. Точка запуска не считается установленной причиной GUI crash; требуется host-проверка.
- Cycles scene builder и сессионный путь предыдущего среза сохраняются; Blender sync не заменяет C4D-часть и не переносится целиком. Новый Windows transport нужен для принятой границы IPC: готового совместимого C4D↔Cycles IPC в LuxC4D/CCSycles нет. Он один и тот же в плагине и отдельном native-тесте.

## Начальное подмножество сцены

Камера: stage camera, затем render BaseDraw, затем editor camera; perspective без film offset. FOV пересчитывается как в LuxC4D, в радианах Cycles. Матрица нормализована GetMgn.

Геометрия: вычисленные polygon objects из Hierarchy, input/control objects исключаются. Наследуется render visibility; учитывается layer render flag. Mesh объединяются в один снимок с baked world positions; локальная геометрия C4D не меняется. Координаты масштабируются 0.01, winding адаптирован из LuxC4D с поправкой на знак determinant при baking зеркальных трансформаций. Параметр единиц документа пока не преобразуется в физические единицы света.

Материалы: наследование TextureTag и один общий uniform diffuse RGB. Разные цвета, shader/node materials и ограничения по полигональным выделениям отклоняются. Standard/Physical lobes, Phong normals и UV ещё не переводятся; об этом выводится сообщение. Это сознательное ограничение schema 1, не конвертация материалов 1:1.

Свет: один штатный Omni либо временный auto light у камеры по аналогии с LuxC4D. Интенсивность — явно приблизительный множитель 100 × brightness × color, не фотометрическое соответствие. Несколько источников, другие типы света, Sky/Environment/infinite Floor отклоняются. Polygon Floor допустим. Дальнейшая поддержка должна расширить схему, а не терять объекты молча.

Цвета в OCIO-документе переводятся SDK из rendering в linear для snapshot, обратно linear→rendering при заполнении VPBuffer. Display/view transform остаётся C4D. Визуальная правильность/alpha требуют host-теста; сборка не является этим доказательством.

## Процесс и доставка кадра

Перед запуском C4D задаётся `CINECYCLES_WORKER_DIR` — каталог с `cinecycles_worker.exe`, DLL и kernels. Плагин запускает именно этот executable через CreateProcessW без окна. Процесс принадлежит Windows Job Object с KILL_ON_JOB_CLOSE; pipe локальный с уникальным именем, клиент проверяет session/request/revision/размер/формат кадра.

Shared mapping открыт read-only, callback пишет кадр построчно до STOP. В конце вызова не удерживаются SDK-указатели, mapping или процесс. Overlapped I/O имеет deadline и проверку TestBreak; при отказе сначала CANCEL/закрытие pipe, затем при необходимости завершается только принадлежащий job worker. Native test проверяет этот же transport header на реальном worker.

Device сохраняется в VideoPost: CPU=0, OptiX=1 (default). Max bounces пока скрыт в UI, поскольку schema 1 не передаёт этот параметр. Установленная DLL не заменяется автоматически.

## Проверка

```powershell
./tools/build_worker.ps1
./tools/check.ps1 -Target all -Suite unit
./build/shared/Release/worker_client_tests.exe ./build/cycles-install ./build/logs/native-client/<new-run>
```

Host probe `tests/host/verify_worker_bridge.py` подготовлен для отдельного разрешённого запуска. Он должен проверить именно новую DLL; до этого подтверждены только сборка и транспорт. Qt-IPR, прогрессивные кадры и поддержка общего документа остаются следующими этапами.
