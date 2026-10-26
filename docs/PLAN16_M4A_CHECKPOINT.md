# PLAN-16 M4a — Material Tag / Selection / UVW bindings

Дата: 2026-10-25. Исходный Build ID: `2026.10.25.22-bindings-m4a`.
План: `E:\VIBECODE\plans\PLAN-16-materials-tags.md`.

Это подготовленные исходники, не BUILD/TEST/HOST PASS. M1/M2a/M3/M4a не собирались
и не устанавливались; установленная r7 `2026.10.25.18-selection-r7` не менялась.
Креш r7 22:39 зафиксирован отдельно в docs/CRASH_LOG.md, причина здесь не исправляется.
Перед конкретными сборкой и тестами требуется отдельное разрешение пользователя.
Визуальные проверки автоматом не выполнять: их проводит пользователь.

## Что сделано

1. Прежние приоритеты FaceMaterials (предки → местные теги слева направо,
   restriction по Selection, те же BaseSelect ranges и cache/source fallback)
   выделены в общий FaceAssignments. Он возвращает материал, победивший TextureTag
   и владельца. Старый offline FaceMaterials использует этот же resolver, не второй
   независимый алгоритм. Триангуляция, Phong/corner normals и winding не менялись.
2. У каждого назначения свой ID в рамках Surface. Нативный тег отслеживается
   BaseLink, его перестановка сохраняет ID. Generated cache — ключ по стабильному
   surface path, глубине владельца и ordinal TextureTag, без долгоживущих сырых
   указателей. При каждом чтении cached tag заново находится в свежем дереве.
   Это идентичность cache-слота; перестановки внутри кэша могут менять его смысл.
3. Отдельные Mesh field 4/5: карта назначений треугольников и метаданные UV/оси.
   Изменение Selection/материала может заменить field 4 без вершин; ось/проекция
   заменяет только field 5 без field 4, UV-массивов и позиций.
   Геометрическая метка больше не включает TextureTag/Selection dirty.
4. UVW выбирается как первая UVW справа от Material Tag, иначе первая в списке.
   Это [правило Maxon](https://help.maxon.net/c4d/en-us/Content/html/5748.html).
   Для назначения без собственного UVW используется первая карта evaluated mesh.
   Если выбранный UVW владельца не принадлежит самому evaluated mesh, ставится
   UnresolvedUv: сопоставление по похожим именам/количеству полигонов не угадывается.
   Невалидная карта из M1 тоже помечается MissingUv. V не переворачивается.
5. Матрица оси берётся через штатный TextureTag::GetMl, размер — GetScale. Отдельно
   хранится owner-to-mesh matrix: ось унаследованного тега не сводится к оси меша.
   Своё обычное перемещение объекта с собственным тегом не меняет эту относительную
   матрицу. Для непроверенного cache owner применяется UnresolvedAxis, не фиктивная
   готовая проекция. SDK [описывает ось отдельно от UVW](https://developers.maxon.net/docs/cpp/2025_3_0/page_manual_texturetag.html).
6. Worker использует отдельный shader slot для binding ID, даже если material ID
   совпадает. Сейчас такие слоты ссылаются на тот же uniform Shader. В M5/M6 они
   станут точками выбора вариантов графа по эффективному UV Context/назначению.
   Замена назначений меняет get_shader/set_used_shaders и tag_update(false),
   но не записывает позиции, индексы геометрии или normals.
7. При наличии field 4 он авторитетен: старые material IDs в shading Mesh field 1
   остаются legacy-данными и не требуют обновления вершин при смене материала.
   Проверка модели и native shader-slot validation учитывают это правило.
8. Independent reference сохраняет только идентичности назначений, заново вычисляя
   Selection, UV, оси и значения. ID не создаются заново только ради проверки.
   Metadata сравнивается с принятой копией worker, shader slots — с реальным Mesh.
   Применение координат к render-узлам ещё не сравнивается: его пока нет.
9. Decoder проверяет capability, размеры, topology, уникальность ID, triangle slots,
   материалы, UV ordinal и статусы. Для неизменного COW UV blob не сканируются все
   Float2 повторно на каждой camera revision; topology/domain всё равно проверяется.
   Текущие epoch/revision/ACK/mailbox/shared memory сохранены.

## Wire v1, little endian

Capability `delta::binding::kFeature = 1 << 16` (65536). Новый incremental клиент
требует её до старта; новый worker сохраняет старый маршрут без binding fields.

**Mesh field 4**: header 24 bytes — version u32=1, triangle_count u32,
topology_hash u64, slot_count u32 (1–4096), reserved u32=0. Затем slot_count
records `(binding ID u64, material ID u64)` и triangle_count индексов слота u32.
Это абсолютная карта, ещё не диапазоны изменённых назначений.

**Mesh field 5**: header `(version u32=1, slot_count u32)`, затем records по 136 bytes.
Порядок и binding ID должны совпадать с field 4.

| Offset record | Значение |
| --- | --- |
| 0 | binding ID u64 |
| 8 | UVW ordinal u32 или 0xffffffff |
| 12 | исходный native C4D projection enum u32 |
| 16 | status bits u32 |
| 20 | reserved u32=0 |
| 24 | TextureTag local axis: 12 Float32, row 3×4 |
| 72 | owner-to-mesh transform: 12 Float32, row 3×4 |
| 120 | TextureTag GetScale: 3 Float32, verbatim |
| 132 | native length → Cycles length factor Float32, текущий kScale |

Матрицы и GetScale записаны в нативных единицах C4D. GetMl и GetScale записаны
отдельно для аудита: нельзя вслепую умножать их дважды в будущем адаптере.
M4b должен сверить роль размера и ориентацию с GenerateUVW; здесь матрицы не
подаются в Mapping как якобы уже проверенное преобразование.
Status: MissingUv=1, ProjectionPending=2, ParametersPending=4,
UnresolvedUv=8, UnresolvedAxis=16. Сейчас все projection != UVW (native enum 6)
имеют ProjectionPending, включая Flat/Cubic/Spherical/Cylindrical.

## Границы и оставшаяся работа

- Это инфраструктура назначения и координат, не готовый Image Texture/UV Context.
  UV ordinal и ось ещё не управляют sampling: M5/M6 должны потреблять field 5.
  Uniform материалы и Clay продолжают работать без UV. Флаг MissingUv сам по себе
  не превращает uniform материал в ошибку; проверка нужна у потребляющей UV ветки.
- Offset/Length, Tile Off, Seamless, Mix и Side остаются неподдержанными. Нестандартные
  значения дают ParametersPending и предупреждение [X]. Нативные теги/названия
  параметров C4D не модифицировались. Другие параметры native Material Tag пока не
  считаются реализованными. Проекции M4b и GenerateUVW не запускались.
- На сложном cache/source переносе UV может получиться UnresolvedUv; нужно
  подтверждённое соответствие evaluated UV. Не подменять это молча картой ordinal 0.
- Cache key основан на пути/ordinal, а не GUID. Нативные изменения структуры кэша
  всё ещё проверяются старым PLAN-15 guard. Удалённые ID не переиспользуются в сеансе.
- Selection refresh пока O(полигонов) с целой картой назначений; не обещать быстрый
  частичный патч на огромных мешах. Native DATA/cache regeneration может создать
  кандидата Geometry даже при правке тега; отсутствие CPU-экспорта в каждом таком
  случае не доказано. Неизменные blobs не передаются worker повторно.
- Offline snapshot формат не расширен новыми bindings; использует общий resolver
  как раньше. Никаких обещаний текстур/проекций offline этот этап не добавляет.
- Именованные UV Context, варианты графа/изображения/цветовые пространства,
  placeholder для недоступных координат и реальный тест F ещё впереди.

## Проверка и продолжение

Выполнены чтение SDK/локального Cycles и ручной просмотр diff. Подготовлены исходники
BindingContract: malformed/truncated metadata, duplicate IDs, capability, metadata-only
и selection-only packets, COW geometry/UV, stale topology и смена материала с удалением
старого без изменения Mesh field 1. Они не компилировались и не запускались.
После разрешения нужны общая сборка plugin+worker и согласованный запуск unit,
затем host-проверка Selection/нескольких Material/UVW Tag пользователем.

Следующий исходный срез: M5 + базовый M6 — Image Texture и типизированный глобальный/
локальный UV Context. Расширить MaterialDesc/обход C4D-графа; использовать binding ID
и named `cinecycles_uv_<ordinal>` для вариантов, а не одну UV-карту на весь материал.
Не вводить второй IPR transport и не копировать материал на каждый объект в C4D.

Backup: `E:\Documents\ChatGPT\EXE\work\plan16-m4a-bindings\original`, SHA256 —
`original-hashes.json`; подготовленные файлы — соседняя `prepared`.
Официальные файлы Cinema, SDK и upstream не менялись; установленные бинарники прежние.
