# PLAN-16 .32 — UV Context M6a и Normal/Bump M7

2026-10-27. Source ID `2026.10.27.32-context-normal`.
**Собраны plugin и worker Release и установлены по разрешению пользователя.**
Оба target exit 0 с первой попытки; 22 установленных файла сверены по SHA256.
Тесты, Cinema и worker агентом не запускались. [Отчёт .32](BUILD_2026_10_27_32.md).
.32 включает подготовленные исправления .31; crash .30 ещё не объявляется устранённым.

## Что подключено в исходниках

- Обоим существующим семействам, Cycles B и Cycles C, добавлены входы Normal и
  типизированный Context. Asset/command IDs, прежние сокеты и сохранённые графы не переименованы.
- Новые материалы создаются с UV Context → Surface.Context, Passthrough и единичным
  преобразованием. Старые материалы без Context сохраняют неявный Passthrough.
- UV Context M6a: Passthrough либо UV Map по имени UVW-тега; Scale, Offset,
  Rotation (градусы), Tiling. Локальный Image.Context заменяет общий Surface.Context.
  Scale × Tiling применяется один раз; отрицательный масштаб допустим, нулевой — адресная ошибка.
- Passthrough использует выбранный UVW и прежний native Offset/Tiles назначения;
  затем применяется Context Mapping. Явный UV Map использует названный UVW без
  повторного преобразования Material Tag. Неподдержанные параметры покрытия тега
  по-прежнему диагностируются. Tile Off не превращён в Clamp.
- Normal Map: Tangent/Object/World, Strength, UV Map (optional), OpenGL/DirectX.
  Пустой UV Map в Tangent наследует UV карты Color (её local/global Context),
  либо общий Context. Неизвестное/неоднозначное имя не угадывается.
- Bump: Height, Strength, Distance (cm), Invert, Filter Width, Base Normal → Normal.
  Height допускает отрицательные значения, Distance переводится в метры.
- Image Auto для Normal/Bump выбирает Data/Non-Color; Alpha сама по себе не
  меняет цветовую роль RGB той же карты. Если RGB одной Auto-карты одновременно
  используется как цвет и данные, нужен явный Color Space либо отдельные Image nodes.
- Ноды Image → Normal Map → Bump → Normal переводятся рекурсивно с проверкой типов
  и циклов. Пустой File оставляет значение входа; асинхронное разрешение пути не
  публикует частичный материал. Сохраняется прежняя атомарная magenta-заглушка.
- Значения Mapping/Normal/Bump идут отдельными абсолютными socket-дельтами.
  Binding-кэш использует стабильные Surface/Binding ID; UV/SRT/флаги — версия слота,
  а не новый ключ при каждой правке. ImageManager и готовые ImageHandle общие.
- Validate Native расширен значениями новых узлов и реестром UV-имён; это код
  существующей команды проверки, **команда в этом срезе не запускалась**.

## Готовые решения, которые использованы

Backend: закреплённый Cycles `a456b761034dda42c32eef9f4aae0fa5a5c9f604`:
MappingNode (POINT), AttributeNode, NormalMapNode, BumpNode, ShaderGraph::connect/clone,
ImageTextureNode/ImageManager; Mesh::update_tangents использует готовый MikkTSpace.
Новых sampling, normal, tangent или mapping kernels нет. Сверены адаптеры Blender
`intern/cycles/blender/shader.cpp` и CCSycles `csycles/ShaderNodes`.
LuxC4D GetParameter Offset/Tiles остаётся источником семантики native назначения.
Maxon SDK datatype/DescribeIO, node descriptions, GraphNode и транзакции дают
типизированный порт Context и штатный UI без сторонней GUI-системы.

Новый связующий код необходим для чтения C4D-графа, выбора эффективного контекста
и передачи portable allowlist по IPC: готовые Blender BL/depsgraph и C# CCSycles
не являются адаптером NodeMaterial Cinema 4D. См. [PROVENANCE](../licenses/PROVENANCE.md).

## Контракт и границы

MaterialDesc **v3**, capability `1 << 19`; plugin и worker требуется собирать и
поставлять вместе. Несовместимая пара отклоняется после Hello до отправки сцены.
Существующие entity ID/epoch/revision/ACK, mailbox и формат mesh/нормалей сохранены.

Типизированный авторский UV Context опускается адаптером в portable UvMap + Mapping
до отправки. Worker разрешает UvMap на фактический UVW назначения/объекта и строит
нативный граф. Это уточнение внутренней реализации §5 PLAN-16: отдельного
виртуального Context-шейдера и второго набора вычислительных узлов в worker нет.
Семантика общего/локального контекста и точка применения native tag transform сохранены.

Срез не закрывает весь M6: Flat/Cubic/Spherical/Cylindrical, Object, Tri-Planar/Box,
Generated/Camera/Window, Hex остаются следующими адаптерами. M4b, M8-декали,
C4D Layers/Tile Off/Front/Back/Seamless, Mix, чужие материалы и offline shader-графы
не реализованы этим изменением. Legacy offline явно отказывает графам, которые
не может передать, вместо молчаливой потери Normal/Bump.

## Приёмка и продолжение

Подготовлены, **не запускались**: wire-сценарии в
`tests/shared/scene_delta_tests.cpp` и [ручная матрица](../tests/manual/uv-context-normal32.md).
Чтением проверены pinned API, схема ресурсов и diff; plugin и worker Release
скомпилированы с первой попытки, оба exit 0. Это не unit/host PASS.
Пара .32 установлена по разрешению пользователя; теперь ручная проверка
(особенно startup .31/.30, сохранение графов, зеркальный объект, UV и дельты).
Автоматические unit-проверки требуют отдельного разрешения и не запускались.
До результатов ручной приёмки не объявлять срез принятым.
Далее — оставшиеся проекции M4b/M6 и декали M8 поверх общей системы B/C.

Резерв исходников до среза:
[before](E:/Documents/ChatGPT/EXE/work/plan16-context32/before).
