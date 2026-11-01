# PLAN-16 .34 — M8a: нодовые слои для Cycles B и Cycles C

2026-10-28. Source ID `2026.10.28.34-node-decals`.
**Только подготовленные исходники. Сборка, тесты, Cinema и worker не запускались;
установленная .33 не заменена.**
Исходники проверены чтением и `git diff --check` (exit 0); это не сборка и не тест. Hydra закрыта на дешёвом H0; direct сохранён.

## Что реализовано

- Общие для B/C нативные assets: **Mix Color**, **Mask Multiply**, **Mix Shader**,
  **Transparent Shader**, **Material Output** с суффиксом `[Cinecycles]`.
- Выход Shader у обоих прежних Surface assets. Старые IDs, входы, команды,
  назначения, имена и сохранённые графы не мигрируют. Старый Surface без Output
  остаётся допустимым корнем. Native Add не вставляет Surface в готовый Output-граф.
- Явный Material Output имеет приоритет по публичному SDK; одновременно несколько
  Output — адресная ошибка материала. В нём должен быть ровно один Surface-вход.
  B и C можно смешивать в одном графе. Циклы/неверные типы/незаполненные ветви Mix
  дают заглушку данного материала; ошибки SDK/памяти остаются блокирующими.
- Material Output.Context задаёт запасной общий контекст. Подключённый Context
  конкретного Surface имеет приоритет для его ветви; Image.Context заменяет его.
  Прежнее правило Passthrough/named UV и однократное преобразование тега сохранено.
- Каждая B/C ветвь имеет свой portable node ID и собственные значения. Цвет и
  Emission проходят прежний document→linear путь один раз; значения слоя из
  цветовых полей Mix Color/Transparent проходят этот же путь. Alpha не вставляется
  скрыто на связях. Native Mix Color не ограничивает HDR результата.
- Значения маски/цвета/параметров Surface идут существующими абсолютными дельтами;
  изменение связей меняет только граф материала. Геометрия/нормали не участвуют.
- Выход **Coverage (ignores file alpha)** у Image Texture — готовый Alpha sampler
  с ImageAlpha IGNORE, общей картинкой, координатами, фильтром и Extension.
  Внутри области альфа файла заменена единицей, за пределами Clip — ноль с
  фильтрацией Cycles. Для Repeat/Extend/Mirror покрытие не ограничивается квадратом.
  Отдельный native image handle нужен только при использовании Coverage; возможна
  дополнительная загрузка буфера, поскольку alpha mode — часть ключа ImageManager.
  Неиспользованный RGB sampler исключается из отправляемого графа.
- **Alpha уже включает Extension/Clip и альфа-канал файла.** Подавать его прямо
  в Factor/Mask. `Coverage × Alpha` этого же Image повторяет граничную фильтрацию
  и не является рекомендуемой схемой. Coverage нужен отдельно от прозрачности,
  либо для маски из другого источника.
- Mask Multiply управляет Strength Normal Map/Bump без изменения исходной карты.
  Это явная связь в графе, автоматического скрытого обнуления нормали нет.
  Normal Map через Mix Color наследует UV карты; разные UV двух normal-карт
  требуют явного UV Map вместо угадывания tangent basis.
- MaterialDesc **v5**, capability **bit21**. Старая пара отклоняется handshake;
  будущая сборка и поставка plugin/worker должны быть совместными. Binding v2,
  mesh format, нормали/зеркальность, camera-only и IPC epoch/ACK не меняются.
- Подготовлены portable contract cases: корень Mix Shader с Principled не №1,
  отсутствующая closure-ветвь, предыдущая версия, HDR, scalar delta без геометрии
  и равенство независимой полной модели. **Не запускались.**

## Что взято готовым

`Cycles 5.3.0 / a456b761034dda42c32eef9f4aae0fa5a5c9f604`:
MixNode BLEND, MathNode MULTIPLY, MixClosureNode, TransparentBsdfNode,
ImageTextureNode/ImageManager, ImageAlpha IGNORE, штатная фильтрация Clip.
Сверены Blender `intern/cycles/blender/shader.cpp` и CCSycles
`csycles/ShaderNodes/{MixNode,MixClosureNode,MathNode}.cs`.
Реализация арифметики/семплирования/BSDF не копируется и не переписывается.
Maxon SDK 2026.3: MATERIALENDNODEIDS (первый ID имеет приоритет), GraphModelHelper,
NodesLib, типизированные connection-only порты и прежний ресурсный процессор.
Своя часть — переносимое описание, allowlist и ограниченный обход графа.

## Следующее и ограничения

M8 целиком **не закрыт**: текущий срез — композиция по существующим UV.
Object/Flat-проекторы, дополнительные источники Context/проекции M4b, Backfacing
и готовый шаблон декали остаются следующими частями. Три-планарное и C4D Layers
также не объявляются готовыми. Native Tile Off/Side/Seamless/Repetitions/Mix не
подменяются этими узлами. Legacy offline snapshot не несёт новый шейдерный граф.
Конвертер .33 не начинает автоматически переводить чужие многослойные графы.
P0 crash .33 остаётся открытым; этот срез не заявляется его исправлением.

[Ручная приёмка](../tests/manual/node-decals34.md). Перед выпуском нужны отдельные
разрешения на сборку и каждый автоматический запуск. Визуально проверяет пользователь.
