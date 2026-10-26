# .29 — Cycles B / Cycles C и координаты Material Tag

2026-10-26. Source ID: `2026.10.26.29-families-tag-uv`.
По конкретному разрешению собраны plugin и worker .29 Release, обе сборки exit 0
с первой попытки. По отдельному разрешению plugin и worker .29 установлены вместе,
пока Cinema закрыта; SHA256 всех 22 runtime-файлов совпали с пакетом.
Предыдущие plugin .28 и worker .24 сохранены: `E:\VIBECODE\Cinecycles\build\backups\20261026-235817-before-install29`.
Автоматические, unit, host, render/UI-тесты НЕ запускались; ручная приёмка впереди.
Отчёт: [BUILD_2026_10_26_29.md](BUILD_2026_10_26_29.md).

## Семейства и совместимость

- Cinecycles Principled получает отображаемое имя **Cycles B** — направление Blender.
- CC Standard Surface получает отображаемое имя **Cycles C** — ноды в стиле RS/Cinema.
- Изменены команды создания, локализованные asset labels, начальные имена новых
  материалов и диагностика. Сохранённые material names не переименовываются.
- Asset IDs `org.cinecycles.node.principled` / `org.cinecycles.node.standard_surface`,
  space, command IDs и сокеты сохранены. Графы не мигрируют. Оба семейства продолжают
  использовать один Principled адаптер; девять поддержанных значений одинаковы.
- UV Context, Normal/Bump и нодовые декали развиваются общими срезами для B и C.
  C4D Layers — отдельный opt-in режим объекта для обоих семейств, не свойство C.

## Что найдено в готовых проектах

Локальный CCSycles — `mcneel/CCSycles`, HEAD
`b668554798df2545eae49e76a68669f015a12d5d`, с upstream jesterKing.
Это C/C# оболочка Cycles для Rhino, не адаптер C4D Material Tag.
Его cycles submodule HEAD `492e2814a96ff7fbf35db3261c71321fd4926a09`.

- `csycles/ShaderNodes/MappingNode.cs` и `cycles/src/ccycles/shader.cpp` показывают
  передачу signed Location/Rotation/Scale в готовые узлы Cycles, без своего sampler.
- Точная семантика C4D взята из LuxC4D `src/luxtexturemapping.cpp`, LuxUVMapping,
  HEAD `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`:
  GetParameter Offset/Tiles, shift = -offset * tiles.
- Исполнение — готовый MappingNode закреплённого Cinecycles Cycles
  `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, тип POINT. Его SVM:
  `vector * scale + location` при нулевом повороте.
- В CCSycles есть обёртки для дальнейших NormalMap/Bump/Mix/координат, но часть
  дополнительных Rhino/decal узлов зависит от их собственного fork/kernel.
  Они не объявлены готовыми для нашего pinned Cycles и не копируются вслепую.
  Ни CCSycles, ни LuxC4D, ни SDK/Cycles vendor source не меняются.

## Исправление UVW Offset / Length / Tiles

Раньше любое нестандартное значение ставило ParametersPending. Как только
материал содержал Image Texture, BindingShader рисовал magenta вместо текстуры.
Это ограничение нашего адаптера, не неспособность Cycles к отрицательному масштабу.

Теперь UVW назначение передаёт абсолютные Offset U/V и Tiles U/V. Worker получает:

`q = (UV - Offset) * Tiles`

Signed Tiles, включая -1 по одной или обеим осям, сохраняются. Length и Tiles
описывают один масштаб: используем вычисленные GetParameter Tiles, не умножаем
на Length повторно. Нет abs, дополнительного сдвига на 1 или переворота V.
Нулевые/нечисловые/выходящие за согласованный finite диапазон значения и
переполнение offset*tiles диагностируются локально. На провод передаётся конечная
identity-запись с ParametersPending; повреждённая геометрия/протокол не маскируются.

Поддержан **UVW-путь**. Другие проекции, отсутствие UV, Tile Off, Seamless,
Side и Mix всё ещё имеют адресную диагностику/заглушку. Валидный Tiles=-1 сам
больше не ставит ParametersPending, но не отменяет другие ограничения тега.
Изображение с собственным Extension Clip остаётся Clip; отрицательные UV за
его областью не превращаются автоматически в Repeat.

## Протокол и отзывчивость

- Binding v2: 152 байта на запись вместо 136; по смещению 136 добавлены четыре
  float32: Offset U/V, Tiles U/V. Map/Meta оба используют version 2.
- Capability перенесена с legacy bit 16 на bit 18; существующий handshake
  plugin/worker проверяет её до передачи scene data. Смешанная .28/.29 пара
  отклоняется как UnsupportedFeature, а не интерпретирует запись неверного размера.
- Правка Offset/Tiles меняет только metadata (Mesh field 5), без UV-массивов,
  вершин, треугольников и нормалей. Повторное наблюдение тех же значений не даёт дельту.
- Identity/диагностические shader variants продолжают разделяться по UV/flags.
  Трансформированное назначение использует стабильный Binding ID и заменяет граф
  существующего shader при правках Offset/Tiles. Значения не входят в cache key,
  история движений не накапливается. Переход identity↔transformed меняет вариант;
  неиспользуемый вариант удаляется существующим sweep.
- Готовые Cycles Mapping/ImageTexture и общий ImageManager сохранены. При правке
  уже трансформированного назначения shader pointer сохраняется: путь не вызывает
  Mesh::tag_update. Первый переход на отдельный shader может обновить shader slots
  существующим tag_update(false); отсутствие BVH rebuild требует ручной приёмки.
- Native validation дополнена сравнением применённых UV-параметров варианта;
  независимая model full/delta проверка включает новые байты автоматически.

## Подготовленные проверки — НЕ запускались

Существующий BindingContract fixture обновлён под v2. Добавлены случаи signed -1,
zero/NaN, старой версии, metadata-only tiling delta и отсутствия дубликата ревизии.
Компиляция этих проверок также не выполнялась.

После установки собранной пары пользователь вручную проверяет:

1. Оба меню/asset label; старые сцены и пользовательские имена материалов.
2. F-картинка UVW: Tiles (1,1), (-1,1), (1,-1), (-1,-1), дробные/положительные
   повторения, ненулевой Offset и правка Length без двойного масштабирования.
3. Один материал на двух объектах/назначениях с разными Tiles; правка одного
   не меняет другой. Возврат в identity и обратно не оставляет старый граф.
4. Повторные drag Offset/Tiles: metadata delta, без mesh/UV upload; одинаковое
   наблюдение — ноль ревизий. Сравнение с независимой полной загрузкой.
5. Invalid/zero transform восстанавливается после исправления; другие ограничения
   Side/Seamless/Projection продолжают иметь собственную причину.
6. Старый worker с новым plugin и обратно дают отказ capability до scene payload.

Зависание GUI при неподключённой Color — отдельный незакрытый инцидент. Этот срез
не объявляется его исправлением; см. E:/Documents/ChatGPT/EXE/work/material-hang28/FINDINGS.md.

Backup изменяемых исходников .28 и подготовленные файлы .29:
`E:\Documents\ChatGPT\EXE\work\families-tag-uv29`.
